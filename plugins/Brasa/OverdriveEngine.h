#pragma once

// Brasa - overdrive.
//
//   entrada -> corte de graves ajustável ("Firmeza", deixa a distorção mais justa)
//           -> realce de médios -> ganho -> saturação suave assimétrica
//           -> filtro de agudos fixo (tira o "chiado") -> tom (inclinação grave/agudo)
//           -> bloqueio de DC -> volume
//
// Processa um canal (mono). Deve rodar com sobreamostragem (ver o processador).

#include "../../common/dsp/Filters.h"

namespace brasa
{

struct Params
{
    float drive    = 0.5f;   // 0..1  -> 0..+40 dB
    float tone     = 0.5f;   // 0..1  -> escuro..brilhante
    float tightHz  = 120.0f; // 40..400
    float levelDb  = 0.0f;   // -24..+12
};

class OverdriveEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        dc.prepare (fs);
        for (auto* s : { &drive, &level })
            s->prepare (fs);
        applyParams (true);
        reset();
    }

    void reset()
    {
        for (auto* f : { &tight, &midBump, &fizz, &toneLow, &toneHigh })
            f->reset();
        dc.reset();
        drive.snap();
        level.snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams (false);
    }

    float process (float input)
    {
        const double g = drive.next();
        double x = tight.process (input);
        x = midBump.process (x);

        // Saturação suave com leve assimetria (gera harmônicos pares, mais "quente").
        constexpr double bias = 0.15;
        x = std::tanh (g * x + bias) - std::tanh (bias);

        x = fizz.process (x);
        x = toneHigh.process (toneLow.process (x));
        x = dc.process (x);
        return static_cast<float> (x * level.next());
    }

private:
    void applyParams (bool force)
    {
        if (force || params.tightHz != appliedTight)
        {
            tight.highPass (fs, params.tightHz);
            appliedTight = params.tightHz;
        }
        if (force)
        {
            midBump.peak (fs, 800.0, 0.8, 6.0);
            fizz.lowPass (fs, 6500.0);
        }
        if (force || params.tone != appliedTone)
        {
            // Inclinação em torno de ~1 kHz: escuro (+graves -agudos) a brilhante.
            const double tilt = (std::clamp (params.tone, 0.0f, 1.0f) - 0.5) * 2.0; // -1..1
            toneLow.lowShelf (fs, 400.0, -6.0 * tilt);
            toneHigh.highShelf (fs, 2000.0, 8.0 * tilt);
            appliedTone = params.tone;
        }

        drive.setTarget (dsp::dbToGain (40.0 * std::clamp (params.drive, 0.0f, 1.0f)));
        // Compensa um pouco o volume: mais ganho satura e "achata", então baixa o nível.
        level.setTarget (dsp::dbToGain (params.levelDb - 3.0));
    }

    Params params;
    double fs = 48000.0;
    dsp::Biquad tight, midBump, fizz, toneLow, toneHigh;
    dsp::DcBlocker dc;
    dsp::Smoother drive, level;
    float appliedTight = -1.0f, appliedTone = -1.0f;
};

} // namespace brasa
