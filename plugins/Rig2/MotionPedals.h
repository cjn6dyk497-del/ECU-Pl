#pragma once

// Onda (modulação) e Pulso (tremolo), dois pedais que só existem no Rig 2. Estéreo, sem
// dependência do JUCE. O primeiro som passa direto: sem latência.

#include <array>

#include "../../common/dsp/DelayLine.h"
#include "../../common/dsp/Filters.h"

namespace onda
{
// Chorus: duas vozes, uma em cada lado. Ensemble: três vozes por lado. Flanger: atraso curtíssimo com
// realimentação. Phaser: seis giros de fase. Vibrato: só o som que balança. Rotary: caixa giratória.
enum Mode { chorus = 0, ensemble, flanger, phaser, vibrato, rotary, numModes };

struct Params
{
    int   mode     = chorus;
    float rateHz   = 0.8f;  // 0,05..10
    float depth    = 0.5f;  // 0..1
    float feedback = 0.3f;  // 0..1
    float tone     = 0.6f;  // 0..1, só no som processado
    float mix      = 0.5f;  // 0..1
    float outputDb = 0.0f;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ms = fs / 1000.0;
        for (auto& c : channels)
        {
            c.line.prepare (static_cast<std::size_t> (45.0 * ms));
            c.cross.prepare (fs);
        }
        for (auto* s : { &depth, &feedback, &mix, &level, &rate })
            s->prepare (fs, 0.04);
        step = std::max (1, static_cast<int> (std::lround (fs / 12000.0)));
        appliedTone = -1.0f;
        apply();
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            c.line.reset();
            c.toneLp.reset();
            c.cross.reset();
            c.stages = {};
            c.fed = c.coeff = c.coeffStep = 0.0;
        }
        phase = slowPhase = drumPhase = 0.0;
        counter = 0;
        for (auto* s : { &depth, &feedback, &mix, &level, &rate })
            s->snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        apply();
    }

    void process (float* left, float* right, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double hz = rate.next(), d = depth.next(), fb = feedback.next(), m = mix.next(), out = level.next();
            advance (phase, hz);
            advance (slowPhase, 0.137 * hz + 0.05);
            advance (drumPhase, 0.82 * hz);
            if (params.mode == phaser)
            {
                if (counter == 0)
                    tunePhaser (d);
                counter = counter + 1 == step ? 0 : counter + 1;
            }
            const double dryGain = params.mode == vibrato || params.mode == rotary ? 1.0 - m : std::cos (0.5 * dsp::kPi * m),
                         wetGain = params.mode == vibrato || params.mode == rotary ? m : std::sin (0.5 * dsp::kPi * m);
            float* io[2] = { left + i, right + i };
            for (std::size_t c = 0; c < 2; ++c)
            {
                const double x = *io[c], wet = channels[c].toneLp.process (voice (c, x, hz, d, fb));
                *io[c] = static_cast<float> ((x * dryGain + wet * wetGain) * out);
            }
        }
    }

private:
    // Separa grave e agudo da caixa giratória; a soma devolve o som inteiro.
    struct Split
    {
        double low = 0, coeff = 0.1;
        void prepare (double fs) { coeff = 1.0 - std::exp (-2 * dsp::kPi * 800.0 / fs); }
        void reset() { low = 0; }
        double process (double x) { return low += coeff * (x - low); }
    };
    struct Channel
    {
        dsp::DelayLine line;
        dsp::Biquad toneLp;
        Split cross;
        std::array<double, 6> stages {};
        double fed = 0, coeff = 0, coeffStep = 0;
    };

    void advance (double& p, double hz) const
    {
        p += hz / fs;
        if (p >= 1.0)
            p -= 1.0;
    }
    static double wave (double p) { return std::sin (2 * dsp::kPi * p); }

    // Quanto o atraso anda (ms) para a afinação balançar "cents" para cada lado nesta velocidade.
    static double swing (double cents, double hz, double limitMs) { return std::min (limitMs, 1000.0 * cents * 5.776e-4 / (2 * dsp::kPi * std::max (0.05, hz))); }

    double voice (std::size_t c, double x, double hz, double d, double fb)
    {
        auto& ch = channels[c];
        const double side = c == 0 ? 0.0 : 0.25;
        switch (params.mode)
        {
            case ensemble:
            {
                ch.line.push (static_cast<float> (x));
                const double far = swing (30.0 * d, hz, 3.2);
                double y = 0;
                for (int v = 0; v < 3; ++v)
                {
                    const double p = static_cast<double> (v) / 3.0 + 0.5 * side;
                    y += ch.line.read ((8.0 + 1.7 * v + far * (1.0 + wave (phase + p)) + 0.10 * d * wave (7.0 * phase + p)) * ms);
                }
                return 0.62 * y;
            }
            case flanger:
            {
                const double at = 0.35 + 5.2 * d * std::pow (0.5 + 0.5 * wave (phase + 0.4 * side), 2.0);
                ch.line.push (static_cast<float> (x + std::tanh (0.92 * fb * ch.fed)));
                ch.fed = ch.line.read (at * ms);
                return ch.fed;
            }
            case phaser:
            {
                double y = x + std::tanh (0.85 * fb * ch.fed);
                ch.coeff += ch.coeffStep;
                for (auto& s : ch.stages) // passa-tudo de primeira ordem
                {
                    const double v = ch.coeff * y + s;
                    s = y - ch.coeff * v;
                    y = v;
                }
                ch.fed = y;
                return y;
            }
            case vibrato:
                ch.line.push (static_cast<float> (x));
                return ch.line.read ((1.0 + swing (70.0 * d, hz, 9.0) * (1.0 + wave (phase + 0.2 * side))) * ms);
            case rotary:
            {
                // Corneta em cima, tambor embaixo, cada um com o seu motor; os dois microfones ficam em lados opostos.
                const double low = ch.cross.process (x), high = x - low, turn = c == 0 ? 0.0 : 0.5;
                const double horn = wave (phase + turn), drum = wave (drumPhase + turn);
                ch.line.push (static_cast<float> (high));
                const double y = ch.line.read ((0.9 + 0.75 * d * swing (100.0, hz, 0.9) * (1.0 + horn)) * ms);
                const double front = 0.5 + 0.5 * std::cos (2 * dsp::kPi * (phase + turn));
                return 1.25 * y * (1.0 - 0.62 * d * (1.0 - front)) + low * (1.0 - 0.30 * d * (0.5 - 0.5 * drum));
            }
            default:
            {
                ch.line.push (static_cast<float> (x + 0.55 * fb * ch.fed));
                ch.fed = ch.line.read ((7.0 + swing (34.0 * d, hz, 4.5) * (1.0 + wave (phase + side)) + 0.25 * d * wave (slowPhase + side)) * ms);
                return ch.fed;
            }
        }
    }

    void tunePhaser (double d)
    {
        for (std::size_t c = 0; c < 2; ++c)
        {
            const double hz = 420.0 * std::pow (2.0, 2.3 * d * wave (phase + (c == 0 ? 0.0 : 0.12))), t = std::tan (dsp::kPi * std::min (hz, 0.4 * fs) / fs);
            const double wanted = (t - 1.0) / (t + 1.0);
            auto& ch = channels[c];
            if (ch.coeff >= 0.0) // primeira vez
                ch.coeff = wanted;
            ch.coeffStep = (wanted - ch.coeff) / step;
        }
    }

    void apply()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        depth.setTarget (knob (params.depth));
        feedback.setTarget (knob (params.feedback));
        mix.setTarget (knob (params.mix));
        rate.setTarget (std::clamp (static_cast<double> (params.rateHz), 0.02, 12.0));
        level.setTarget (dsp::dbToGain (params.outputDb));
        if (params.tone != appliedTone)
        {
            for (auto& c : channels)
                c.toneLp.lowPass (fs, 1500.0 * std::pow (10.0, knob (params.tone)));
            appliedTone = params.tone;
        }
    }

    Params params;
    double fs = 48000.0, ms = 48.0, phase = 0, slowPhase = 0, drumPhase = 0;
    int step = 1, counter = 0;
    float appliedTone = -1.0f;
    std::array<Channel, 2> channels;
    dsp::Smoother depth, feedback, mix, level, rate;
};
} // namespace onda

//==============================================================================
namespace pulso
{
// Optical: abre depressa e fecha devagar. Bias: válvula do amplificador balançando. Harmonic: graves e agudos
// se revezam. Chopper: liga e desliga. Auto-Pan: de um lado ao outro. Ramp: cresce e corta.
enum Mode { optical = 0, bias, harmonic, chopper, autoPan, ramp, numModes };

struct Params
{
    int    mode    = optical;
    double rateHz  = 5.0;
    float  depth   = 0.6f;
    float  shape   = 0.3f;  // redondo .. quadrado; no Chopper e no Ramp, quanto tempo fica aberto
    float  levelDb = 0.0f;
    double lock    = -1.0;  // posição no compasso (0..1), para bater junto com a música; -1 = livre
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* s : { &depth, &shape, &level })
            s->prepare (fs, 0.03);
        smooth = 1.0 - std::exp (-1.0 / (0.0018 * fs));
        cross = 1.0 - std::exp (-2 * dsp::kPi * 700.0 / fs);
        apply();
        reset();
    }

    void reset()
    {
        phase = params.lock >= 0.0 ? params.lock : 0.0;
        drift = 0.0;
        for (auto* s : { &depth, &shape, &level })
            s->snap();
        low = {};
        for (std::size_t c = 0; c < 2; ++c)
            open[c] = wanted (c == 0 ? phase : phase + 0.5, shape.current());
        openHigh = wanted (phase + 0.5, shape.current());
    }

    void setParams (const Params& p)
    {
        params = p;
        apply();
    }

    void process (float* left, float* right, int n)
    {
        if (params.lock >= 0.0) // aproxima da batida sem salto
        {
            double e = params.lock - phase;
            e -= std::round (e);
            drift = e * (std::fabs (e) > 0.02 ? 0.25 : 0.05) / std::max (n, 1);
        }
        else
            drift = 0.0;
        const double increment = std::clamp (params.rateHz, 0.05, 30.0) / fs;
        for (int i = 0; i < n; ++i)
        {
            phase += increment + drift;
            phase -= std::floor (phase);
            const double d = depth.next(), s = shape.next(), out = level.next();
            // O ganho anda com um pequeno amortecimento: corta seco, mas não estala.
            open[0] += smooth * (wanted (phase, s) - open[0]);
            if (params.mode == autoPan)
                open[1] += smooth * (wanted (phase + 0.5, s) - open[1]);
            else
                open[1] = open[0];
            if (params.mode == harmonic)
                openHigh += smooth * (wanted (phase + 0.5, s) - openHigh);

            float* io[2] = { left + i, right + i };
            for (std::size_t c = 0; c < 2; ++c)
            {
                const double x = *io[c], g = 1.0 - d * (1.0 - open[c]);
                double y;
                if (params.mode == harmonic)
                {
                    low[c] += cross * (x - low[c]);
                    y = 1.3 * (low[c] * g + (x - low[c]) * (1.0 - d * (1.0 - openHigh)));
                }
                else if (params.mode == bias)
                {
                    const double push = 1.0 + 2.2 * d * (1.0 - open[c]); // quanto mais fechada, mais suja
                    y = std::tanh (2.6 * push * x) / (2.6 * push) * g;
                }
                else
                    y = x * g;
                *io[c] = static_cast<float> (y * out);
            }
        }
    }

private:
    // Abertura de 0 a 1 em cada ponto da volta.
    double wanted (double p, double s) const
    {
        p -= std::floor (p);
        switch (params.mode)
        {
            case chopper: return p < 0.80 - 0.60 * s ? 1.0 : 0.0;
            case ramp:    return std::pow (p, 0.6 + 2.4 * s);
            case optical:
            {
                const double w = 0.5 + 0.5 * std::sin (2 * dsp::kPi * p + 0.95 * std::sin (2 * dsp::kPi * p + 0.5)); // sobe depressa, desce devagar
                return std::pow (w, 1.0 + 1.5 * s);
            }
            default:
            {
                const double k = 0.05 + 6.0 * s * s, w = std::sin (2 * dsp::kPi * p);
                return 0.5 + 0.5 * std::tanh (k * w) / std::tanh (k);
            }
        }
    }

    void apply()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        depth.setTarget (knob (params.depth));
        shape.setTarget (knob (params.shape));
        // Tremolo tira volume: devolve uma parte.
        level.setTarget (dsp::dbToGain (params.levelDb + 3.0 * knob (params.depth)));
    }

    Params params;
    double fs = 48000.0, phase = 0, drift = 0, smooth = 1, cross = 0.1, openHigh = 1;
    std::array<double, 2> open { 1.0, 1.0 }, low {};
    dsp::Smoother depth, shape, level;
};
} // namespace pulso
