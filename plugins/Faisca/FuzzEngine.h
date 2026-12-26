#pragma once

// Faísca - fuzz.
//
//   entrada -> corte de graves -> "Falha" (zona morta: sinais fracos somem,
//              dando o som engasgado de bateria fraca)
//           -> ganho alto -> 1º estágio: saturação muito assimétrica
//           -> 2º estágio: corte duro arredondado
//           -> tom: mistura entre um passa-baixa e um passa-alta (escava os médios no meio)
//           -> bloqueio de DC -> volume
//
// Processa um canal (mono). Deve rodar com sobreamostragem.

#include "../../common/dsp/Filters.h"

namespace faisca
{

// Variações: Silício (agressivo, dois estágios), Germânio (mais macio e
// arredondado, um estágio) e Rasgado (silício com oitava acima misturada).
// Só no Rig 2: Wall (três cortes macios em fila, sustenta muito e cava os médios), Gated (bateria no fim:
// a nota some de repente) e Buzz (o fuzz fino e nasal dos anos 60).
enum Mode { silicon = 0, germanium = 1, ripped = 2, wall = 3, gated = 4, buzz = 5 };

struct Params
{
    int   mode    = silicon;
    float fuzz    = 0.7f; // 0..1
    float tone    = 0.5f; // 0 = escuro (passa-baixa), 1 = brilhante (passa-alta)
    float starve  = 0.0f; // 0..1 "Falha"
    float levelDb = 0.0f; // -24..+12
};

class FuzzEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dc.prepare (fs);
        for (auto* s : { &gain, &level, &toneMix, &deadZone, &bias })
            s->prepare (fs);
        inputHp.highPass (fs, 90.0);
        toneLp.lowPass (fs, 700.0);
        toneHp.highPass (fs, 1100.0);
        appliedMode = -1;
        applyParams();
        reset();
    }

    void reset()
    {
        for (auto* f : { &inputHp, &interstage, &toneLp, &toneHp, &scoop })
            f->reset();
        dc.reset();
        for (auto* s : { &gain, &level, &toneMix, &deadZone, &bias })
            s->snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams();
    }

    float process (float input)
    {
        double x = inputHp.process (input);

        const double dz = deadZone.next() + (params.mode == gated ? 0.010 : 0.0);
        x = x > dz ? x - dz : (x < -dz ? x + dz : 0.0);

        // Oitava acima (modo Rasgado): retifica o sinal ANTES da saturação pesada,
        // enquanto ele ainda tem forma; depois de virar onda quadrada não daria oitava.
        const double octave = params.mode == ripped ? std::fabs (std::tanh (6.0 * x)) : 0.0;

        // 1º estágio: o "bias" desloca o ponto de operação -> forte assimetria.
        const double b = bias.next() + (params.mode == germanium ? 0.25 : (params.mode == buzz ? 0.7 : 0.0));
        x = std::tanh (gain.next() * x + b) - std::tanh (b);

        if (params.mode == ripped)
            x = 0.5 * x + 1.2 * (octave - 0.4);

        if (params.mode == germanium)
        {
            x = interstage.process (x); // um estágio só: mais redondo
        }
        else if (params.mode == wall)
        {
            x = std::tanh (4.0 * interstage.process (x));
            x = 1.35 * scoop.process (std::tanh (2.0 * x));
        }
        else
        {
            // 2º estágio: corte quase duro (x / (1 + |x|^4)^(1/4)).
            x = interstage.process (x * 3.0);
            const double x4 = x * x * x * x;
            x = x / std::sqrt (std::sqrt (1.0 + x4));
        }

        const double t = toneMix.next();
        x = toneLp.process (x) * (1.0 - t) + toneHp.process (x) * t;

        x = dc.process (x);
        return static_cast<float> (x * level.next());
    }

private:
    void applyParams()
    {
        if (params.mode != appliedMode)
        {
            interstage.lowPass (fs, params.mode == germanium ? 5000.0 : (params.mode == wall ? 2600.0 : 7000.0));
            inputHp.highPass (fs, params.mode == buzz ? 420.0 : 90.0);
            scoop.peak (fs, 750.0, 0.7, -5.0);
            appliedMode = params.mode;
        }
        const double starve = std::clamp (params.starve, 0.0f, 1.0f);
        const double minDb = params.mode == germanium ? 15.0 : 20.0;
        const double rangeDb = params.mode == germanium ? 30.0 : 40.0;
        gain.setTarget (dsp::dbToGain (minDb + rangeDb * std::clamp (params.fuzz, 0.0f, 1.0f)));
        toneMix.setTarget (std::clamp (params.tone, 0.0f, 1.0f));
        deadZone.setTarget (0.03 * starve * starve);
        bias.setTarget (0.2 + 0.9 * starve);
        level.setTarget (dsp::dbToGain (params.levelDb + (params.mode == germanium ? -3.0 : -6.0)));
    }

    Params params;
    double fs = 48000.0;
    dsp::Biquad inputHp, interstage, toneLp, toneHp, scoop;
    dsp::DcBlocker dc;
    dsp::Smoother gain, level, toneMix, deadZone, bias;
    int appliedMode = -1;
};

} // namespace faisca
