#pragma once
#include "FxCommon.h"

namespace coro
{
// Toca de trás para a frente a fatia que acabou de passar, presa à grade do DAW.
class Reverse
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        clock.prepare (fs);
        mix.prepare (fs, 0.02);
        feedback.prepare (fs, 0.02);
        maxDelay = static_cast<int> ((2.0 * kMaxSlice + 0.2) * fs);
        for (auto& c : channels)
        {
            c.line.prepare (static_cast<std::size_t> (maxDelay) + 8);
            c.low.highPass (fs, 60.0, 0.6);
            c.high.lowPass (fs, 11000.0, 0.6);
        }
        reset();
    }

    void reset()
    {
        clock.reset();
        for (auto& c : channels)
        {
            c.line.reset();
            c.low.reset();
            c.high.reset();
            c.back = 0.0;
        }
        for (auto& g : grains)
            g = {};
        fresh = true;
    }

    void setParams (const Context& c, const ReverseParams& p)
    {
        clock.set (c);
        static constexpr std::array<double, 4> beats { 0.5, 1.0, 2.0, 4.0 };
        size = beats[static_cast<std::size_t> (std::clamp (p.size, 0, 3))];
        // Andamento muito lento: divide a fatia ao meio, sem sair da grade.
        while (size * clock.samplesPerBeat() > kMaxSlice * fs)
            size *= 0.5;
        mix.set (fx::percent (p.mix));
        feedback.set (std::min (0.9, fx::percent (p.feedback)));
    }

    void process (float* l, float* r, int n)
    {
        if (fresh)
        {
            mix.snap();
            feedback.snap();
        }
        for (int s = 0; s < n; ++s)
        {
            const double index = std::floor (clock.position() / size + 1.0e-7);
            clock.advance();
            if (fresh || index != lastIndex)
            {
                lastIndex = index;
                fresh = false;
                startGrain();
            }

            const double fb = feedback.next();
            const std::array<double, 2> in { fx::safe (l[s]), fx::safe (r[s]) };
            for (std::size_t c = 0; c < 2; ++c)
                channels[c].line.push (static_cast<float> (in[c] + fb * channels[c].back));

            std::array<double, 2> wet { 0.0, 0.0 }, again { 0.0, 0.0 };
            for (auto& g : grains)
            {
                if (! g.active)
                    continue;
                g.fade += g.releasing ? -g.step : g.step;
                if (g.fade >= 1.0)
                    g.fade = 1.0;
                if (g.fade <= 0.0 || 2 * g.age >= maxDelay)
                {
                    g.active = false;
                    continue;
                }
                const double w = g.fade >= 1.0 ? 1.0 : std::sin (0.5 * dsp::kPi * fx::smoothStep (g.fade));
                for (std::size_t c = 0; c < 2; ++c)
                {
                    const double x = channels[c].line.readInt (static_cast<std::size_t> (2 * g.age));
                    wet[c] += w * x;
                    again[c] += w * w * x; // na volta os pesos somam 1: a emenda nunca amplifica
                }
                ++g.age;
                if (! g.releasing && 2 * g.age + static_cast<int> (2.0 / g.step) + 2 >= maxDelay)
                    g.releasing = true; // fim da memória: sai sem estalo
            }
            for (std::size_t c = 0; c < 2; ++c)
            {
                auto& ch = channels[c];
                const double y = ch.high.process (ch.low.process (again[c]));
                ch.back = std::abs (y) < 1.0 ? y : std::copysign (1.0 + std::tanh (std::abs (y) - 1.0), y);
            }

            // Até 50 % a voz fica inteira; daí em diante ela é que diminui.
            const double m = mix.next(), dry = std::min (1.0, 2.0 - 2.0 * m), w = std::min (1.0, 2.0 * m);
            l[s] = static_cast<float> (dry * l[s] + w * wet[0]);
            r[s] = static_cast<float> (dry * r[s] + w * wet[1]);
        }
    }

private:
    static constexpr double kMaxSlice = 4.0; // segundos

    struct Channel { dsp::DelayLine line; dsp::Biquad low, high; double back = 0.0; };
    struct Grain { bool active = false, releasing = false; int age = 0; double fade = 0.0, step = 0.01; };

    void startGrain()
    {
        const double slice = size * clock.samplesPerBeat();
        const double step = 1.0 / std::min (0.4 * slice, std::clamp (0.08 * slice, 0.008 * fs, 0.040 * fs));
        Grain* free = &grains[0];
        for (auto& g : grains)
        {
            if (g.active)
            {
                g.releasing = true;
                g.step = std::max (g.step, step);
            }
            if (! g.active || (free->active && g.fade < free->fade))
                free = &g;
        }
        *free = { true, false, 0, 0.0, step };
    }

    double fs = 48000.0, size = 1.0, lastIndex = 0.0;
    int maxDelay = 0;
    std::array<Channel, 2> channels;
    std::array<Grain, 6> grains;
    fx::BeatClock clock;
    fx::Glide mix, feedback;
    bool fresh = true;
};
} // namespace coro
