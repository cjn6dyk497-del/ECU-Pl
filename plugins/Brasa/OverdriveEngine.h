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

// Variações: Suave (pouco ganho, quase transparente), Clássico (realce de médios,
// o overdrive de sempre) e Quente (mais ganho, mais médios, dois estágios).
enum Mode { smooth = 0, classic = 1, hot = 2 };

struct Params
{
    int   mode     = classic;
    float drive    = 0.5f;   // 0..1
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
        x = std::tanh (g * x + bias) - std::tanh (bias);
        if (params.mode == hot) // segundo estágio
            x = std::tanh (1.8 * x) / std::tanh (1.8);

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
        const int mode = std::clamp (params.mode, 0, 2);
        if (force || params.mode != appliedMode)
        {
            static constexpr double bumpHz[] = { 1000.0, 800.0, 650.0 }, bumpQ[] = { 0.7, 0.8, 0.9 },
                                    bumpDb[] = { 3.0, 6.0, 8.0 }, fizzHz[] = { 8000.0, 6500.0, 5200.0 },
                                    biases[] = { 0.05, 0.15, 0.3 };
            midBump.peak (fs, bumpHz[mode], bumpQ[mode], bumpDb[mode]);
            fizz.lowPass (fs, fizzHz[mode]);
            bias = biases[mode];
            appliedMode = params.mode;
        }
        if (force || params.tone != appliedTone)
        {
            // Inclinação em torno de ~1 kHz: escuro (+graves -agudos) a brilhante.
            const double tilt = (std::clamp (params.tone, 0.0f, 1.0f) - 0.5) * 2.0; // -1..1
            toneLow.lowShelf (fs, 400.0, -6.0 * tilt);
            toneHigh.highShelf (fs, 2000.0, 8.0 * tilt);
            appliedTone = params.tone;
        }

        static constexpr double minDb[] = { 0.0, 0.0, 6.0 }, rangeDb[] = { 26.0, 40.0, 44.0 }, trimDb[] = { -1.0, -3.0, -5.0 };
        drive.setTarget (dsp::dbToGain (minDb[mode] + rangeDb[mode] * std::clamp (params.drive, 0.0f, 1.0f)));
        // Compensa um pouco o volume: mais ganho satura e "achata", então baixa o nível.
        level.setTarget (dsp::dbToGain (params.levelDb + trimDb[mode]));
    }

    Params params;
    double fs = 48000.0;
    dsp::Biquad tight, midBump, fizz, toneLow, toneHigh;
    dsp::DcBlocker dc;
    dsp::Smoother drive, level;
    float appliedTight = -1.0f, appliedTone = -1.0f;
    int appliedMode = -1;
    double bias = 0.15;
};

} // namespace brasa
