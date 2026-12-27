#pragma once

// Válvula - simulador de amplificador com caixa.
//
//   entrada -> pré-amp: 2 estágios valvulados (saturação assimétrica, filtros entre eles)
//           -> equalização (graves / médios / agudos, 0..10 com 5 = plano)
//           -> amplificador de potência (Master empurra a saturação) + presença
//           -> caixa 4x12 simulada (filtros: corte de graves, ressonância, buraco
//              nos médios-graves, pico de presença, corte de agudos íngreme)
//           -> volume
//
// "Caixa" mistura a saída com e sem a simulação de caixa: deixe em 0% se
// for usar um carregador de IR depois.
// Processa um canal (mono). Deve rodar com sobreamostragem.

#include <array>

#include "../../common/dsp/Filters.h"

namespace valvula
{

// Canais: Limpo (muita folga, brilhante), Crunch (o padrão) e Lead (mais ganho,
// médios à frente, graves mais justos). Caixas: 4x12, 2x12 e 1x12.
enum Channel { clean = 0, crunch = 1, lead = 2 };
enum Cab { cab4x12 = 0, cab2x12 = 1, cab1x12 = 2 };

struct Params
{
    int   channel  = crunch;
    int   cabType  = cab4x12;
    float gain     = 5.0f;  // 0..10
    float bass     = 5.0f;  // 0..10
    float mid      = 5.0f;  // 0..10
    float treble   = 5.0f;  // 0..10
    float presence = 5.0f;  // 0..10
    float master   = 5.0f;  // 0..10
    float cab      = 1.0f;  // 0..1
    float levelDb  = 0.0f;  // -24..+12
};

class AmpEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dc.prepare (fs);
        for (auto* s : { &preGain, &stage2Gain, &powerDrive, &cabMix, &level })
            s->prepare (fs);

        inputHp.highPass (fs, 70.0);
        coupling2.highPass (fs, 90.0);

        applyParams (true);
        reset();
    }

    void reset()
    {
        for (auto* f : allFilters())
            f->reset();
        dc.reset();
        for (auto* s : { &preGain, &stage2Gain, &powerDrive, &cabMix, &level })
            s->snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams (false);
    }

    float process (float input)
    {
        const double x = processHead (input);
        return finish (processCabinet (x), x);
    }

    // O Rig 2 troca só o cabeçote ou só a caixa: process() é a soma das três partes abaixo.

    // Cabeçote: do pré-amp até a saída do amplificador de potência.
    double processHead (float input)
    {
        double x = inputHp.process (input);

        // Pré-amp, 1º estágio.
        x = triode (preGain.next() * x, 0.25);
        x = bright1.process (coupling1.process (x));

        // Pré-amp, 2º estágio.
        x = triode (stage2Gain.next() * x, 0.12);
        x = coupling2.process (x);

        // Equalização (o canal Lead tem um realce de médios fixo a mais).
        x = trebleEq.process (midEq.process (bassEq.process (x)));
        if (params.channel == lead)
            x = leadMid.process (x);

        // Amplificador de potência: saturação mais simétrica, normalizada.
        const double pd = powerDrive.next();
        x = std::tanh (pd * x) / std::tanh (pd);
        x = presenceEq.process (x);
        return dc.process (x);
    }

    // Caixa.
    double processCabinet (double x)
    {
        double cabbed = cabHp.process (x);
        cabbed = cabResonance.process (cabbed);
        cabbed = cabBoxDip.process (cabbed);
        cabbed = cabBite.process (cabbed);
        return cabLp2.process (cabLp1.process (cabbed));
    }

    // Mistura com e sem caixa, e volume.
    float finish (double cabbed, double x)
    {
        const double m = cabMix.next();
        x = cabbed * m + x * (1.0 - m) * 0.5; // sem caixa soa mais alto: compensa
        return static_cast<float> (x * level.next());
    }

    // Zeram uma parte que ficou parada, antes de voltar a usá-la.
    void resetHead()
    {
        for (auto* f : { &inputHp, &coupling1, &bright1, &coupling2, &bassEq, &midEq, &trebleEq, &presenceEq, &leadMid })
            f->reset();
        dc.reset();
        for (auto* s : { &preGain, &stage2Gain, &powerDrive })
            s->snap();
    }

    void resetCabinet()
    {
        for (auto* f : { &cabHp, &cabResonance, &cabBoxDip, &cabBite, &cabLp1, &cabLp2 })
            f->reset();
    }

private:
    // Estágio valvulado simplificado: satura antes no semiciclo positivo
    // (como a grade conduzindo), mais suave no negativo.
    static double triode (double x, double bias)
    {
        const double y = x + bias;
        const double shaped = y >= 0.0 ? std::tanh (y) : std::tanh (0.7 * y) / 0.7;
        return shaped - std::tanh (bias);
    }

    std::array<dsp::Biquad*, 15> allFilters()
    {
        return { &inputHp, &coupling1, &bright1, &coupling2, &bassEq, &midEq, &trebleEq, &presenceEq, &leadMid,
                 &cabHp, &cabResonance, &cabBoxDip, &cabBite, &cabLp1, &cabLp2 };
    }

    static double knobToDb (float knob, double range)
    {
        return (std::clamp (knob, 0.0f, 10.0f) - 5.0) / 5.0 * range;
    }

    void applyParams (bool force)
    {
        if (force || params.bass != applied.bass)
            bassEq.lowShelf (fs, 120.0, knobToDb (params.bass, 12.0));
        if (force || params.mid != applied.mid)
            midEq.peak (fs, 650.0, 0.7, knobToDb (params.mid, 10.0));
        if (force || params.treble != applied.treble)
            trebleEq.highShelf (fs, 3200.0, knobToDb (params.treble, 12.0));
        if (force || params.presence != applied.presence)
            presenceEq.highShelf (fs, 4500.0, knobToDb (params.presence, 6.0));
        const int ch = std::clamp (params.channel, 0, 2);
        if (force || params.channel != applied.channel)
        {
            static constexpr double couplingHz[] = { 100.0, 140.0, 200.0 }, brightHz[] = { 15000.0, 11000.0, 9000.0 };
            coupling1.highPass (fs, couplingHz[ch]);
            bright1.lowPass (fs, brightHz[ch]);
            leadMid.peak (fs, 800.0, 0.8, 4.0);
        }
        const int cab = std::clamp (params.cabType, 0, 2);
        if (force || params.cabType != applied.cabType)
        {
            //                                     4x12    2x12    1x12
            static constexpr double hpHz[]     = { 80.0,   85.0,   95.0 },
                                    resHz[]    = { 110.0,  125.0,  145.0 }, resDb[] = { 4.0, 3.0, 3.0 },
                                    dipHz[]    = { 420.0,  500.0,  600.0 }, dipDb[] = { -4.0, -3.0, -2.0 },
                                    biteHz[]   = { 2400.0, 2000.0, 1700.0 }, biteDb[] = { 3.0, 3.5, 4.0 },
                                    lp1Hz[]    = { 5200.0, 5600.0, 6200.0 }, lp2Hz[] = { 6500.0, 7000.0, 7500.0 };
            cabHp.highPass (fs, hpHz[cab], 0.9);
            cabResonance.peak (fs, resHz[cab], 1.4, resDb[cab]);
            cabBoxDip.peak (fs, dipHz[cab], 0.9, dipDb[cab]);
            cabBite.peak (fs, biteHz[cab], 1.6, biteDb[cab]);
            cabLp1.lowPass (fs, lp1Hz[cab], 0.8);
            cabLp2.lowPass (fs, lp2Hz[cab], 0.6);
        }
        applied = params;

        //                                        Limpo  Crunch  Lead
        static constexpr double preMin[]     = { 0.0,   6.0,   12.0 }, preRange[] = { 18.0, 30.0, 30.0 },
                                stage2Min[]  = { 0.0,   0.0,   6.0 },  stage2Range[] = { 0.0, 20.0, 24.0 },
                                trimDb[]     = { 2.0,   0.0,   -2.0 };
        const double g = std::clamp (params.gain, 0.0f, 10.0f) / 10.0;
        preGain.setTarget (dsp::dbToGain (preMin[ch] + preRange[ch] * g));
        stage2Gain.setTarget (dsp::dbToGain (stage2Min[ch] + stage2Range[ch] * g));
        powerDrive.setTarget ((ch == clean ? 0.3 : 0.5) + 3.5 * std::clamp (params.master, 0.0f, 10.0f) / 10.0);
        channelTrim = dsp::dbToGain (trimDb[ch]);
        cabMix.setTarget (std::clamp (params.cab, 0.0f, 1.0f));
        level.setTarget (dsp::dbToGain (params.levelDb - 7.0) * channelTrim);
    }

    Params params, applied;
    double fs = 48000.0;
    dsp::Biquad inputHp, coupling1, bright1, coupling2;
    dsp::Biquad bassEq, midEq, trebleEq, presenceEq, leadMid;
    double channelTrim = 1.0;
    dsp::Biquad cabHp, cabResonance, cabBoxDip, cabBite, cabLp1, cabLp2;
    dsp::DcBlocker dc;
    dsp::Smoother preGain, stage2Gain, powerDrive, cabMix, level;
};

} // namespace valvula
