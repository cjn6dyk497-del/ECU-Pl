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

struct Params
{
    float fuzz    = 0.7f; // 0..1 -> +20..+60 dB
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
        interstage.lowPass (fs, 7000.0);
        toneLp.lowPass (fs, 700.0);
        toneHp.highPass (fs, 1100.0);
        applyParams();
        reset();
    }

    void reset()
    {
        for (auto* f : { &inputHp, &interstage, &toneLp, &toneHp })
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

        const double dz = deadZone.next();
        x = x > dz ? x - dz : (x < -dz ? x + dz : 0.0);

        // 1º estágio: o "bias" desloca o ponto de operação -> forte assimetria.
        const double b = bias.next();
        x = std::tanh (gain.next() * x + b) - std::tanh (b);

        // 2º estágio: corte quase duro (x / (1 + |x|^4)^(1/4)).
        x = interstage.process (x * 3.0);
        const double x4 = x * x * x * x;
        x = x / std::sqrt (std::sqrt (1.0 + x4));

        const double t = toneMix.next();
        x = toneLp.process (x) * (1.0 - t) + toneHp.process (x) * t;

        x = dc.process (x);
        return static_cast<float> (x * level.next());
    }

private:
    void applyParams()
    {
        const double starve = std::clamp (params.starve, 0.0f, 1.0f);
        gain.setTarget (dsp::dbToGain (20.0 + 40.0 * std::clamp (params.fuzz, 0.0f, 1.0f)));
        toneMix.setTarget (std::clamp (params.tone, 0.0f, 1.0f));
        deadZone.setTarget (0.03 * starve * starve);
        bias.setTarget (0.2 + 0.9 * starve);
        level.setTarget (dsp::dbToGain (params.levelDb - 6.0));
    }

    Params params;
    double fs = 48000.0;
    dsp::Biquad inputHp, interstage, toneLp, toneHp;
    dsp::DcBlocker dc;
    dsp::Smoother gain, level, toneMix, deadZone, bias;
};

} // namespace faisca
