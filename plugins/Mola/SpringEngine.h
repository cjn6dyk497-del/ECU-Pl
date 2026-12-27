#pragma once

// Mola - reverb de mola com três variações:
//
//   2 molas : tanque curto e brilhante, o "boing" mais evidente.
//   3 molas : tanque médio, mais denso.
//   Longa   : tanque longo, cauda maior e mais escura.
//
// Cada mola é modelada assim: uma cadeia de filtros passa-tudo (dispersão: os
// graves chegam depois dos agudos, o que dá o "chirp" metálico típico) seguida
// de uma linha de atraso (o tempo de viagem na mola), com perdas e realimentação.
// "Gotejo" controla a dispersão (o som de gota/pingo das molas).
//
// Processa um canal. channel (0 ou 1) muda levemente o comprimento das molas
// para o lado esquerdo e o direito soarem diferentes. Sem sobreamostragem.

#include <array>

#include "../../common/dsp/DelayLine.h"
#include "../../common/dsp/Filters.h"

namespace mola
{

// Só no Rig 2: Surf (pingos exagerados), Dark (grave e longa) e Broken (o tanque solto, que raspa e distorce).
enum Mode { twoSprings = 0, threeSprings = 1, longTank = 2, surf = 3, dark = 4, broken = 5 };

struct Params
{
    int   mode     = threeSprings;
    float mix      = 0.3f;   // 0..1
    float decayS   = 2.4f;   // 0,5..6 s
    float tone     = 0.55f;  // 0 escuro .. 1 brilhante
    float drip     = 0.4f;   // 0..1
    float outputDb = 0.0f;
};

class SpringEngine
{
public:
    static constexpr int kMaxSprings = 3;
    static constexpr int kStages = 24;

    void prepare (double sampleRate, int channelIndex = 0)
    {
        fs = sampleRate;
        channel = channelIndex;
        stretch = std::clamp (static_cast<int> (std::lround (fs / 48000.0)), 1, kMaxStretch);
        for (auto& s : springs)
            s.line.prepare (static_cast<std::size_t> (fs * 0.12));
        inputHp.highPass (fs, 180.0);
        inputLp.lowPass (fs, 5200.0);
        for (auto* s : { &mix, &outGain, &dripCoeff })
            s->prepare (fs, 0.03);
        applyParams (true);
        reset();
    }

    void reset()
    {
        for (auto& s : springs)
        {
            s.line.reset();
            s.ap.fill ({});
            tap = 0;
            s.damp.reset();
            s.last = 0.0;
        }
        inputHp.reset();
        inputLp.reset();
        for (auto* s : { &mix, &outGain, &dripCoeff })
            s->snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams (false);
    }

    float process (float input)
    {
        const double x = inputLp.process (inputHp.process (input)) * 0.5;
        const double a = dripCoeff.next();

        double wet = 0.0;
        for (int i = 0; i < activeSprings; ++i)
        {
            auto& s = springs[static_cast<std::size_t> (i)];
            double v = x + s.last * s.feedback;

            // Passa-tudo "esticado": y[n] = a x[n] + x[n-K] - a y[n-K], com K
            // proporcional à taxa de amostragem (o som não muda com ela).
            for (auto& stage : s.ap)
            {
                const double y = a * v + stage.x[tap] - a * stage.y[tap];
                stage.x[tap] = v;
                stage.y[tap] = y;
                v = y;
            }

            s.line.push (static_cast<float> (v));
            const double out = s.damp.process (s.line.read (s.lengthSamples));
            s.last = out;
            wet += out;
        }
        tap = (tap + 1) % stretch;
        wet *= wetScale;
        if (params.mode == broken) // a mola encosta na lata
            wet = 0.20 * (std::tanh (7.0 * wet) + 0.5 * std::tanh (9.0 * std::fabs (wet)) * std::sin (40.0 * wet));

        const double m = mix.next();
        const double dryGain = std::cos (0.5 * dsp::kPi * m), wetGain = std::sin (0.5 * dsp::kPi * m);
        return static_cast<float> ((input * dryGain + wet * wetGain) * outGain.next());
    }

private:
    static constexpr int kMaxStretch = 8;
    struct Stage { std::array<double, kMaxStretch> x {}, y {}; };
    struct Spring
    {
        dsp::DelayLine line;
        std::array<Stage, kStages> ap {};
        dsp::Biquad damp;
        double lengthSamples = 1000, feedback = 0.5, last = 0;
    };

    void applyParams (bool force)
    {
        static constexpr double lengths[6][3] = {
            { 31.0, 39.0, 0.0 },   // 2 molas (ms)
            { 29.0, 37.0, 43.0 },  // 3 molas
            { 47.0, 59.0, 71.0 },  // longa
            { 34.0, 41.0, 0.0 },   // surf
            { 53.0, 64.0, 79.0 },  // escura
            { 23.0, 31.0, 0.0 },   // quebrada
        };
        const int mode = std::clamp (params.mode, 0, 5);
        activeSprings = lengths[mode][2] > 0.0 ? 3 : 2;
        wetScale = 1.0 / std::sqrt (static_cast<double> (activeSprings));

        const double decay = std::clamp (static_cast<double> (params.decayS), 0.3, 8.0) * (mode == longTank ? 1.4 : (mode == dark ? 1.6 : 1.0));
        const double spread = channel == 0 ? 1.0 : 1.037; // direita um pouco diferente
        const double tone = std::clamp (params.tone, 0.0f, 1.0f);
        const double dampHz = (mode == longTank ? 2600.0 : (mode == surf ? 4300.0 : (mode == dark ? 1300.0 : 3400.0))) * std::pow (2.2, tone);
        const bool toneChanged = force || params.tone != applied.tone || params.mode != applied.mode;

        for (int i = 0; i < 3; ++i)
        {
            auto& s = springs[static_cast<std::size_t> (i)];
            s.lengthSamples = std::max (4.0, lengths[mode][i] * spread * fs / 1000.0);
            const double loopSeconds = s.lengthSamples / fs;
            s.feedback = -std::pow (10.0, -3.0 * loopSeconds / decay); // sinal negativo: reflexão na ponta da mola
            if (toneChanged)
                s.damp.lowPass (fs, dampHz, 0.6);
        }
        applied = params;

        // Gotejo: coeficiente dos passa-tudo (mais alto = mais dispersão / mais "chirp").
        dripCoeff.setTarget (mode == surf ? 0.55 + 0.33 * std::clamp (params.drip, 0.0f, 1.0f) : 0.35 + 0.45 * std::clamp (params.drip, 0.0f, 1.0f));
        mix.setTarget (std::clamp (params.mix, 0.0f, 1.0f));
        outGain.setTarget (dsp::dbToGain (params.outputDb));
    }

    Params params, applied;
    double fs = 48000.0;
    int channel = 0, activeSprings = 3, stretch = 1, tap = 0;
    double wetScale = 1.0;
    std::array<Spring, kMaxSprings> springs;
    dsp::Biquad inputHp, inputLp;
    dsp::Smoother mix, outGain, dripCoeff;
};

} // namespace mola
