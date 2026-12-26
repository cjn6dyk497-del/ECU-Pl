#pragma once

// Coice (distorção) e Goela (wah e filtros), dois pedais que só existem no Rig 2.
// Rodam com sobreamostragem, sem dependência do JUCE e sem latência.

#include <array>

#include "../../common/dsp/Filters.h"

//==============================================================================
// Coice: entrada -> corte de graves -> realce -> um ou dois cortes -> equalização do
// tipo escolhido -> Body (grave) -> Tone (agudo) -> volume.
namespace coice
{
// Hard: corte seco de diodo. Bite: ganho que rouba agudo conforme sobe. Fat: dois estágios macios.
// Scooped: médios cavados. Stack: três estágios, como um amplificador no talo. Fold: a onda dobra sobre si mesma.
enum Mode { hard = 0, bite, fat, scooped, stack, fold, numModes };

struct Params
{
    int   mode    = hard;
    float drive   = 0.6f; // 0..1
    float body    = 0.5f; // 0..1
    float tone    = 0.5f; // 0..1
    float levelDb = 0.0f;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* s : { &gain, &level })
            s->prepare (fs);
        dc.prepare (fs);
        applied = {};
        applied.mode = -1;
        apply();
        reset();
    }

    void reset()
    {
        for (auto* f : { &low, &push, &slew, &inter, &shapeA, &shapeB, &shapeC, &bodyShelf, &toneLp, &toneShelf })
            f->reset();
        dc.reset();
        gain.snap();
        level.snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        apply();
    }

    float process (float input)
    {
        double x = push.process (low.process (input)) * gain.next();
        switch (params.mode)
        {
            case bite:
                x = clip (slew.process (x));
                break;
            case fat:
                x = std::tanh (0.35 * x + 0.12) - 0.1194;
                x = std::tanh (3.2 * inter.process (x));
                break;
            case scooped:
                x = clip (0.8 * x);
                x = clip (2.6 * inter.process (x));
                break;
            case stack:
                x = std::tanh (0.30 * x + 0.20) - 0.1974;
                x = std::tanh (3.4 * inter.process (x) - 0.15) + 0.1489;
                x = std::tanh (1.6 * x);
                break;
            case fold:
                x = std::sin (1.35 * std::tanh (0.12 * x) * 6.5) * 0.9;
                break;
            default:
                x = clip (x);
                break;
        }
        x = shapeC.process (shapeB.process (shapeA.process (x)));
        x = toneLp.process (toneShelf.process (bodyShelf.process (x)));
        return static_cast<float> (dc.process (x) * level.next());
    }

private:
    // Corte quase reto, com o canto arredondado.
    static double clip (double x)
    {
        const double x2 = x * x;
        return x / std::sqrt (std::sqrt (1.0 + x2 * x2));
    }

    void apply()
    {
        //                                         Hard    Bite    Fat     Scooped Stack   Fold
        static constexpr double lowHz[]        = { 95.0,   70.0,   45.0,   110.0,  120.0,  80.0 },
                                pushHz[]       = { 1500.0, 2200.0, 520.0,  1300.0, 800.0,  900.0 }, pushDb[] = { 5.0, 7.0, 4.0, 5.0, 6.0, 2.0 },
                                minDb[]        = { 16.0,   18.0,   16.0,   20.0,   18.0,   10.0 },  spanDb[] = { 36.0, 40.0, 34.0, 38.0, 36.0, 30.0 },
                                topHz[]        = { 6500.0, 9000.0, 5200.0, 6800.0, 4600.0, 5500.0 },
                                trimDb[]       = { -11.5,  -12.0,  -12.0,  -10.5,  -13.0,  -8.0 };
        const auto m = static_cast<std::size_t> (std::clamp (params.mode, 0, numModes - 1));
        const double drive = std::clamp (static_cast<double> (params.drive), 0.0, 1.0);
        const bool newMode = params.mode != applied.mode;
        if (newMode)
        {
            low.highPass (fs, lowHz[m]);
            push.peak (fs, pushHz[m], 0.6, pushDb[m]);
            inter.lowPass (fs, m == stack ? 3800.0 : (m == fat ? 4200.0 : 6000.0));
            // O timbre de cada tipo, depois do corte.
            switch (m)
            {
                case scooped: shapeA.peak (fs, 95.0, 0.9, 6.0); shapeB.peak (fs, 620.0, 0.75, -11.0); shapeC.peak (fs, 3200.0, 0.8, 5.0); break;
                case stack:   shapeA.peak (fs, 130.0, 0.9, 3.0); shapeB.peak (fs, 720.0, 0.7, 3.5); shapeC.lowPass (fs, 5200.0, 0.6); break;
                case fat:     shapeA.lowShelf (fs, 180.0, 3.0); shapeB.peak (fs, 480.0, 0.7, 2.0); shapeC.lowPass (fs, 7000.0); break;
                case bite:    shapeA.peak (fs, 250.0, 0.7, -2.0); shapeB.peak (fs, 1800.0, 0.8, 3.0); shapeC.lowPass (fs, 9500.0); break;
                default:      shapeA.peak (fs, 900.0, 0.6, 1.5); shapeB.peak (fs, 200.0, 0.7, 0.0); shapeC.lowPass (fs, 8500.0); break;
            }
        }
        if (newMode || params.drive != applied.drive)
            slew.lowPass (fs, 14000.0 * std::pow (0.18, drive), 0.55);
        if (newMode || params.body != applied.body)
            bodyShelf.lowShelf (fs, 220.0, 20.0 * (std::clamp (params.body, 0.0f, 1.0f) - 0.5));
        if (newMode || params.tone != applied.tone)
        {
            const double tone = std::clamp (static_cast<double> (params.tone), 0.0, 1.0);
            toneLp.lowPass (fs, std::min (topHz[m] * std::pow (2.0, 2.4 * (tone - 0.5)), 16000.0));
            toneShelf.highShelf (fs, 1800.0, 14.0 * (tone - 0.5));
        }
        applied = params;
        gain.setTarget (dsp::dbToGain (minDb[m] + spanDb[m] * drive));
        level.setTarget (dsp::dbToGain (params.levelDb + trimDb[m]));
    }

    Params params, applied;
    double fs = 48000.0;
    dsp::Biquad low, push, slew, inter, shapeA, shapeB, shapeC, bodyShelf, toneLp, toneShelf;
    dsp::DcBlocker dc;
    dsp::Smoother gain, level;
};
} // namespace coice

//==============================================================================
// Goela: um filtro que se move pela força da palheta, por um oscilador, ou fica parado.
// Estéreo, com um só detector: a imagem não balança.
namespace goela
{
// Touch: abre com a palheta. Down: fecha. Pulse: sobe e desce sozinho (Sens vira a velocidade).
// Fixed: pedal parado no meio do curso. Talk: duas vogais. Synth: passa-baixa ressonante com o som quadrado.
enum Mode { touch = 0, down, pulse, fixed, talk, synth, numModes };

struct Params
{
    int   mode    = touch;
    float sens    = 0.55f; // 0..1
    float range   = 0.45f; // 0..1: grave .. agudo
    float peak    = 0.6f;  // 0..1: ressonância
    float mix     = 1.0f;
    float levelDb = 0.0f;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        step = std::max (1, static_cast<int> (std::lround (fs / 24000.0)));
        for (auto* s : { &mix, &level, &range, &sens, &peak })
            s->prepare (s == &mix || s == &level ? fs : fs / step, 0.02);
        attack = 1.0 - std::exp (-1.0 / (0.004 * fs));
        fall = 1.0 - std::exp (-1.0 / (0.160 * fs));
        apply();
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
            c = {};
        envelope = moved = phase = 0.0;
        counter = 0;
        for (auto* s : { &mix, &level, &range, &sens, &peak })
            s->snap();
        tick();
        first = nextFirst;
        second = nextSecond;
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
            const double in[2] = { left[i], right[i] };
            const double loud = std::max (std::fabs (in[0]), std::fabs (in[1]));
            envelope += (loud > envelope ? attack : fall) * (loud - envelope);
            if (counter == 0)
            {
                first = nextFirst;
                second = nextSecond;
                tick();
            }
            counter = counter + 1 == step ? 0 : counter + 1;

            const double wet = mix.next(), out = level.next();
            float* io[2] = { left + i, right + i };
            for (std::size_t c = 0; c < 2; ++c)
            {
                auto& ch = channels[c];
                double y;
                if (params.mode == talk)
                    y = 1.5 * ch.a.process (in[c], first).band + 1.3 * ch.b.process (in[c], second).band + 0.10 * in[c];
                else if (params.mode == synth)
                {
                    const double square = 0.42 * std::tanh (30.0 * in[c]) * std::min (1.0, 5.0 * envelope);
                    const auto s = ch.a.process (0.35 * in[c] + square, first);
                    y = 0.9 * s.low + 0.25 * s.band;
                }
                else
                {
                    const auto s = ch.a.process (in[c], first);
                    y = 1.7 * s.band + 0.28 * s.low; // o corpo do wah: passa-banda com um resto de graves
                }
                *io[c] = static_cast<float> ((in[c] + wet * (y - in[c])) * out);
            }
        }
    }

private:
    // Filtro de estado variável (forma trapezoidal): aguenta a frequência andando rápido.
    struct Tuning { double g = 0.1, k = 1.0, a1 = 1.0; };
    struct Outs { double low, band; };
    struct Filter
    {
        double s1 = 0, s2 = 0;
        Outs process (double x, const Tuning& t)
        {
            const double v3 = x - s2, v1 = t.a1 * (s1 + t.g * v3), v2 = s2 + t.g * v1;
            s1 = 2 * v1 - s1;
            s2 = 2 * v2 - s2;
            return { v2, v1 * t.k };
        }
    };
    struct Channel { Filter a, b; };

    Tuning tune (double hz, double q) const
    {
        Tuning t;
        t.g = std::tan (dsp::kPi * std::clamp (hz, 40.0, 9000.0) / fs);
        t.k = 1.0 / q;
        t.a1 = 1.0 / (1.0 + t.g * (t.g + t.k));
        return t;
    }

    void tick()
    {
        const double r = range.next(), s = sens.next(), q = 1.2 + 7.0 * peak.next() * peak.current();
        // Quanto o filtro abre: de nada a tudo, seguindo o ataque.
        const double driven = std::min (1.0, envelope * 1.6 * std::pow (24.0, s));
        moved += (driven - moved) * (1.0 - std::exp (-1.0 / (0.006 * fs / step)));
        phase += 0.15 * std::pow (55.0, s) * step / fs;
        phase -= std::floor (phase);
        const double base = 260.0 * std::pow (2.0, 1.7 * r);
        switch (params.mode)
        {
            case down:  nextFirst = tune (base * std::pow (2.0, 2.7 * (1.0 - moved)), q); break;
            case pulse: nextFirst = tune (base * std::pow (2.0, 1.3 + 1.3 * std::sin (2 * dsp::kPi * phase)), q); break;
            case fixed: nextFirst = tune (260.0 * std::pow (2.0, 3.4 * r) * (1.0 + 0.25 * s * moved), q); break;
            case synth: nextFirst = tune (0.6 * base * std::pow (2.0, 4.2 * moved), q); break;
            case talk:
            {
                // De "u" para "a" e "i": as duas ressonâncias da boca.
                static constexpr double f1[] = { 330.0, 720.0, 300.0 }, f2[] = { 800.0, 1250.0, 2300.0 };
                const double at = 2.0 * moved, t = at < 1.0 ? at : at - 1.0, shift = std::pow (2.0, 0.8 * (r - 0.45));
                const std::size_t v = at < 1.0 ? 0 : 1;
                nextFirst = tune (shift * f1[v] * std::pow (f1[v + 1] / f1[v], t), q + 1.0);
                nextSecond = tune (shift * f2[v] * std::pow (f2[v + 1] / f2[v], t), q + 2.0);
                break;
            }
            default: nextFirst = tune (base * std::pow (2.0, 2.7 * moved), q); break;
        }
    }

    void apply()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        static constexpr double trimDb[] = { 4.5, 3.5, 4.0, 3.0, 6.0, -8.0 };
        sens.setTarget (knob (params.sens));
        range.setTarget (knob (params.range));
        peak.setTarget (knob (params.peak));
        mix.setTarget (knob (params.mix));
        level.setTarget (dsp::dbToGain (params.levelDb + trimDb[std::clamp (params.mode, 0, numModes - 1)] * params.mix));
    }

    Params params;
    double fs = 48000.0, attack = 0.1, fall = 0.001, envelope = 0, moved = 0, phase = 0;
    int step = 1, counter = 0;
    std::array<Channel, 2> channels;
    Tuning first, second, nextFirst, nextSecond;
    dsp::Smoother mix, level, range, sens, peak;
};
} // namespace goela
