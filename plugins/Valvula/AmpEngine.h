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

struct Params
{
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
        coupling1.highPass (fs, 140.0);
        bright1.lowPass (fs, 11000.0);
        coupling2.highPass (fs, 90.0);

        cabHp.highPass (fs, 80.0, 0.9);
        cabResonance.peak (fs, 110.0, 1.4, 4.0);
        cabBoxDip.peak (fs, 420.0, 0.9, -4.0);
        cabBite.peak (fs, 2400.0, 1.6, 3.0);
        cabLp1.lowPass (fs, 5200.0, 0.8);
        cabLp2.lowPass (fs, 6500.0, 0.6);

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
        double x = inputHp.process (input);

        // Pré-amp, 1º estágio.
        x = triode (preGain.next() * x, 0.25);
        x = bright1.process (coupling1.process (x));

        // Pré-amp, 2º estágio.
        x = triode (stage2Gain.next() * x, 0.12);
        x = coupling2.process (x);

        // Equalização.
        x = trebleEq.process (midEq.process (bassEq.process (x)));

        // Amplificador de potência: saturação mais simétrica, normalizada.
        const double pd = powerDrive.next();
        x = std::tanh (pd * x) / std::tanh (pd);
        x = presenceEq.process (x);
        x = dc.process (x);

        // Caixa.
        double cabbed = cabHp.process (x);
        cabbed = cabResonance.process (cabbed);
        cabbed = cabBoxDip.process (cabbed);
        cabbed = cabBite.process (cabbed);
        cabbed = cabLp2.process (cabLp1.process (cabbed));
        const double m = cabMix.next();
        x = cabbed * m + x * (1.0 - m) * 0.5; // sem caixa soa mais alto: compensa

        return static_cast<float> (x * level.next());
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

    std::array<dsp::Biquad*, 14> allFilters()
    {
        return { &inputHp, &coupling1, &bright1, &coupling2, &bassEq, &midEq, &trebleEq, &presenceEq,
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
        applied = params;

        const double g = std::clamp (params.gain, 0.0f, 10.0f) / 10.0;
        preGain.setTarget (dsp::dbToGain (6.0 + 30.0 * g));
        stage2Gain.setTarget (dsp::dbToGain (20.0 * g));
        powerDrive.setTarget (0.5 + 3.5 * std::clamp (params.master, 0.0f, 10.0f) / 10.0);
        cabMix.setTarget (std::clamp (params.cab, 0.0f, 1.0f));
        level.setTarget (dsp::dbToGain (params.levelDb - 7.0));
    }

    Params params, applied;
    double fs = 48000.0;
    dsp::Biquad inputHp, coupling1, bright1, coupling2;
    dsp::Biquad bassEq, midEq, trebleEq, presenceEq;
    dsp::Biquad cabHp, cabResonance, cabBoxDip, cabBite, cabLp1, cabLp2;
    dsp::DcBlocker dc;
    dsp::Smoother preGain, stage2Gain, powerDrive, cabMix, level;
};

} // namespace valvula
