#pragma once
#include "FxCommon.h"

namespace coro
{
// Reverb etéreo: 16 atrasos realimentados por uma matriz sem perdas, com brilho
// (cópia uma oitava acima) devolvido à entrada.
//
// Por que não explode: a matriz e as rotações conservam energia, os filtros só
// tiram, e o brilho sempre sobe de altura, então nunca volta à própria frequência.
// Por que não soa metálico: a matriz gira sem parar e os modos nunca ficam parados.
class Halo
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        for (auto* g : { &mix, &freeze, &inputGain, &fifthGain, &shimmerGain })
            g->prepare (fs, 0.03);
        for (auto* g : { &decay, &tone, &shimmer, &fifth, &dark })
            g->prepare (fs / fx::kTick, 0.05);
        std::size_t length = 1;
        while (length < static_cast<std::size_t> (kBaseMs[kLines - 1] * 0.001 * kMaxScale * fs) + 64)
            length <<= 1;
        mask = length - 1;
        memory.assign (length * kLines, 0.0f);
        for (std::size_t c = 0; c < 2; ++c)
        {
            auto& ch = channels[c];
            static constexpr double lengths[2][4] = { { 4.31, 7.13, 11.37, 17.9 }, { 4.73, 6.61, 12.23, 16.7 } };
            for (std::size_t i = 0; i < 4; ++i)
            {
                ch.diffusers[i].delay = prime (lengths[c][i] * 0.001 * fs);
                ch.diffusers[i].line.prepare (ch.diffusers[i].delay + 4);
            }
            ch.inputHp.highPass (fs, 90.0, 0.6);
            ch.octave.prepare (fs);
            ch.fifth.prepare (fs);
        }
        grain = 4 * static_cast<int> (0.110 * fs / 4.0);
        gainCoeff = static_cast<float> (fx::onePole (fs, 0.03));
        fadeStep = static_cast<float> (1.0 / (0.080 * fs));
        reset();
    }

    void reset()
    {
        std::fill (memory.begin(), memory.end(), 0.0f);
        lowState.fill (0.0f);
        for (auto& c : channels)
        {
            for (auto& d : c.diffusers) d.line.reset();
            c.inputHp.reset();
            c.octave.reset();
            c.fifth.reset();
            c.back = 0.0;
        }
        for (std::size_t i = 0; i < kPairs; ++i)
            angles[i] = 0.37 * static_cast<double> (i);
        write = 0;
        grainPos = 0;
        fade = 1.0f;
        tick = 0;
        random.reset();
        fresh = true;
    }

    void setParams (const Context&, const HaloParams& p)
    {
        mix.set (fx::percent (p.mix));
        freeze.set (p.freeze ? 1.0 : 0.0);
        decay.set (std::log (std::clamp (static_cast<double> (p.decay), 0.3, 20.0)));
        tone.set (std::clamp (static_cast<double> (p.tone), 0.0, 10.0));
        shimmer.set (p.mode == haloDark ? 0.0 : fx::percent (p.shimmer));
        fifth.set (p.mode == haloFifth ? 1.0 : 0.0);
        dark.set (p.mode == haloDark ? 1.0 : 0.0);
        sizeTarget = fx::percent (p.size);
    }

    void process (float* l, float* r, int n)
    {
        if (fresh)
        {
            for (auto* g : { &mix, &freeze, &decay, &tone, &shimmer, &fifth, &dark })
                g->snap();
            size = sizeTarget;
            setDelays (delays);
            oldDelays = delays;
            rotate();
            rotCos = nextCos;
            rotSin = nextSin;
            setGains();
            for (auto* g : { &inputGain, &fifthGain, &shimmerGain })
                g->snap();
            gainLow = targetLow;
            gainHigh = targetHigh;
            fresh = false;
        }
        for (int s = 0; s < n; ++s)
        {
            if (tick == 0)
                update();
            tick = (tick + 1) % fx::kTick;

            const double fz = freeze.next(), live = 1.0 - fz;
            const double gIn = inputGain.next(), gFifth = fifthGain.next(), gShimmer = shimmerGain.next();
            windows();

            std::array<float, 2> feed {};
            for (std::size_t c = 0; c < 2; ++c)
            {
                auto& ch = channels[c];
                const double x = live * gIn * ch.inputHp.process (fx::safe (c == 0 ? l[s] : r[s]));
                // Oitava: vem da cauda e se acumula. Quinta: vem da entrada, para não empilhar nonas.
                double up = ch.octave.process (ch.back, grain, grainPos, window, 2);
                if (gFifth > 0.0)
                    up += gFifth * ch.fifth.process (x, grain, grainPos, window, 1);
                up *= gShimmer * live;
                double y = x + 6.0 * std::tanh (up / 6.0);
                for (auto& d : ch.diffusers)
                    y = d.process (y);
                feed[c] = static_cast<float> (0.25 * y);
            }
            if (++grainPos >= grain)
                grainPos = 0;
            if (grainPos % (grain / 4) == 0)
                newGrain (static_cast<std::size_t> ((4 - grainPos / (grain / 4)) % 4));

            std::array<double, 2> wet {};
            network (feed[0], feed[1], static_cast<float> (fz), wet);
            channels[0].back = wet[0];
            channels[1].back = wet[1];

            const double m = mix.next(), dry = std::min (1.0, 2.0 - 2.0 * m), w = kWet * std::min (1.0, 2.0 * m);
            l[s] = static_cast<float> (dry * l[s] + w * wet[0]);
            r[s] = static_cast<float> (dry * r[s] + w * wet[1]);
        }
    }

private:
    static constexpr std::size_t kLines = 16, kPairs = 8;
    static constexpr double kMaxScale = 1.6, kWet = 2.2;
    static constexpr std::array<double, kLines> kBaseMs { 23.1, 25.3, 28.9, 31.7, 34.3, 37.9, 41.3, 44.9,
                                                          48.1, 52.7, 56.3, 60.1, 64.9, 69.1, 73.7, 79.3 };
    using Row = std::array<float, kLines>;
    using Delays = std::array<std::size_t, kLines>;

    struct Diffuser
    {
        dsp::DelayLine line;
        std::size_t delay = 1;
        double process (double x)
        {
            const double d = line.readInt (delay - 1), v = x - 0.62 * d;
            line.push (static_cast<float> (v));
            return d + 0.62 * v;
        }
    };

    // Sobe a altura com quatro leituras sobrepostas, cada uma com início sorteado.
    struct Shifter
    {
        dsp::DelayLine line;
        dsp::Biquad lp1, lp2, hp;
        std::array<double, 4> jitter {};
        double minimum = 4.0;

        void prepare (double rate)
        {
            line.prepare (static_cast<std::size_t> (0.16 * rate) + 16);
            const double cut = std::min (6000.0, 0.2 * rate); // acima disso a oitava dobraria no espectro
            lp1.lowPass (rate, cut, 0.5412);
            lp2.lowPass (rate, cut, 1.3066);
            hp.highPass (rate, 220.0, 0.6);
        }
        void reset()
        {
            line.reset();
            lp1.reset(); lp2.reset(); hp.reset();
            jitter.fill (0.0);
        }
        // halfSteps: 2 = oitava acima, 1 = quinta acima (velocidade 1 + halfSteps / 2).
        double process (double x, int length, int pos, const std::array<double, 4>& gains, int halfSteps)
        {
            line.push (static_cast<float> (lp2.process (lp1.process (hp.process (x)))));
            double y = 0.0;
            for (std::size_t h = 0; h < 4; ++h)
            {
                const int p = (pos + static_cast<int> (h) * (length / 4)) % length;
                const double delay = minimum + jitter[h] + 0.5 * halfSteps * (length - p);
                y += gains[h] * line.read (delay);
            }
            return y;
        }
    };

    struct Channel
    {
        std::array<Diffuser, 4> diffusers;
        dsp::Biquad inputHp;
        Shifter octave, fifth;
        double back = 0.0;
    };

    static std::size_t prime (double samples)
    {
        auto n = static_cast<std::size_t> (std::max (3.0, samples)) | 1u;
        const auto isPrime = [] (std::size_t v)
        {
            for (std::size_t d = 3; d * d <= v; d += 2)
                if (v % d == 0)
                    return false;
            return true;
        };
        while (! isPrime (n))
            n += 2;
        return n;
    }

    void setDelays (Delays& out) const
    {
        const double scale = fx::lerpLog (0.5, kMaxScale, size);
        for (std::size_t i = 0; i < kLines; ++i)
            out[i] = std::min (mask - 1, prime (kBaseMs[i] * 0.001 * scale * fs));
    }

    void setGains()
    {
        const double dk = dark.current(), t = 0.1 * tone.current() * (1.0 - 0.5 * dk);
        const double seconds = std::exp (decay.current());
        const double crossover = fx::lerpLog (900.0, 9000.0, t), highShare = fx::lerp (0.12, 0.75, t);
        damp = static_cast<float> (1.0 - std::exp (-2.0 * dsp::kPi * crossover / fs));
        double mean = 0.0;
        for (std::size_t i = 0; i < kLines; ++i)
        {
            const double d = -6.907755 * static_cast<double> (delays[i]) / (fs * seconds);
            targetLow[i] = static_cast<float> (std::exp (d));
            targetHigh[i] = static_cast<float> (std::exp (d / highShare));
            mean += std::exp (2.0 * d) / static_cast<double> (kLines);
        }
        // Quanto da energia sai a cada volta: ajusta o brilho e o volume a cada duração.
        const double loss = std::max (1.0e-4, 1.0 - mean);
        inputGain.set (1.25 * std::pow (loss, 0.3));
        fifthGain.set (fifth.current() * 0.9 / std::sqrt (8.0 * loss));
        shimmerGain.set (0.85 * shimmer.current() * std::sqrt (8.0 * loss));
    }

    void rotate()
    {
        for (std::size_t i = 0; i < kPairs; ++i)
        {
            const double hz = 0.7 + 0.23 * static_cast<double> (i);
            angles[i] = std::fmod (angles[i] + 2.0 * dsp::kPi * hz * fx::kTick / fs, 2.0 * dsp::kPi);
            const double a = 0.9 * std::sin (angles[i]);
            nextCos[i] = static_cast<float> (std::cos (a));
            nextSin[i] = static_cast<float> (std::sin (a));
        }
    }

    void update()
    {
        rotCos = nextCos;
        rotSin = nextSin;
        rotate();
        for (std::size_t i = 0; i < kPairs; ++i)
        {
            stepCos[i] = (nextCos[i] - rotCos[i]) / static_cast<float> (fx::kTick);
            stepSin[i] = (nextSin[i] - rotSin[i]) / static_cast<float> (fx::kTick);
        }
        bool changed = false;
        for (auto* g : { &decay, &tone, &shimmer, &fifth, &dark })
            if (g->moving())
            {
                g->next();
                changed = true;
            }
        // Tamanho novo: passagem cruzada entre os atrasos, sem escorregar a afinação.
        // Congelado, espera: trocar de atraso mudaria o volume da cauda.
        if (fade >= 1.0f && std::abs (size - sizeTarget) > 1.0e-4 && ! freeze.moving() && freeze.current() == 0.0)
        {
            size = sizeTarget;
            oldDelays = delays;
            setDelays (delays);
            fade = 0.0f;
            changed = true;
        }
        if (changed)
            setGains();
        for (auto& v : lowState)
            if (std::abs (v) < 1.0e-18f)
                v = 0.0f;
    }

    void windows()
    {
        // Quatro janelas de Hann defasadas; a soma das energias é constante.
        const double a = 2.0 * dsp::kPi * grainPos / grain, c = std::cos (a), s = std::sin (a);
        constexpr double k = 0.5 * 0.816496580927726;
        window = { k * (1.0 - c), k * (1.0 + s), k * (1.0 + c), k * (1.0 - s) };
    }

    void newGrain (std::size_t head)
    {
        for (auto& c : channels)
        {
            c.octave.jitter[head] = std::floor (random.unipolar() * 0.030 * fs);
            c.fifth.jitter[head] = std::floor (random.unipolar() * 0.030 * fs);
        }
    }

    void network (float feedL, float feedR, float frozen, std::array<double, 2>& out)
    {
        Row y;
        const std::size_t stride = mask + 1;
        for (std::size_t i = 0; i < kLines; ++i)
            y[i] = memory[i * stride + ((write - delays[i]) & mask)];
        if (fade < 1.0f)
        {
            const float a = 1.57079633f * fade, in = std::sin (a), old = std::cos (a);
            for (std::size_t i = 0; i < kLines; ++i)
                y[i] = in * y[i] + old * memory[i * stride + ((write - oldDelays[i]) & mask)];
            fade = std::min (1.0f, fade + fadeStep);
        }

        // Graves e agudos decaem em tempos diferentes; congelado, passa sem perda.
        for (std::size_t i = 0; i < kLines; ++i)
        {
            gainLow[i] += gainCoeff * (targetLow[i] - gainLow[i]);
            gainHigh[i] += gainCoeff * (targetHigh[i] - gainHigh[i]);
            const float lo = gainLow[i] + frozen * (1.0f - gainLow[i]), hi = gainHigh[i] + frozen * (1.0f - gainHigh[i]);
            lowState[i] += damp * (y[i] - lowState[i]);
            y[i] = hi * y[i] + (lo - hi) * lowState[i];
        }

        float left = 0.0f, right = 0.0f;
        for (std::size_t i = 0; i < kLines; i += 4)
        {
            left += y[i] - y[i + 1] + y[i + 2] - y[i + 3];
            right += y[i] + y[i + 1] - y[i + 2] - y[i + 3];
        }
        out[0] = 0.25 * static_cast<double> (left);
        out[1] = 0.25 * static_cast<double> (right);

        for (std::size_t i = 0; i < kPairs; ++i)
        {
            const float c = rotCos[i], s = rotSin[i], a = y[i], b = y[i + kPairs];
            y[i] = c * a - s * b;
            y[i + kPairs] = s * a + c * b;
            rotCos[i] += stepCos[i];
            rotSin[i] += stepSin[i];
        }
        for (std::size_t half = 1; half < kLines; half <<= 1) // Hadamard
            for (std::size_t block = 0; block < kLines; block += 2 * half)
                for (std::size_t i = block; i < block + half; ++i)
                {
                    const float a = y[i], b = y[i + half];
                    y[i] = a + b;
                    y[i + half] = a - b;
                }
        for (std::size_t i = 0; i < kLines; ++i)
        {
            const float in = (i & 1u) ? feedR : feedL;
            memory[i * stride + write] = 0.25f * y[i] + 1.41421356f * ((i & 4u) ? -in : in);
        }
        write = (write + 1) & mask;
    }

    double fs = 48000.0;
    std::array<Channel, 2> channels;
    std::vector<float> memory;
    std::size_t mask = 0, write = 0;
    Delays delays {}, oldDelays {};
    Row lowState {}, gainLow {}, gainHigh {}, targetLow {}, targetHigh {};
    std::array<double, kPairs> angles {};
    std::array<float, kPairs> rotCos {}, rotSin {}, nextCos {}, nextSin {}, stepCos {}, stepSin {};
    std::array<double, 4> window {};
    fx::Glide mix, freeze, decay, tone, shimmer, fifth, dark, inputGain, fifthGain, shimmerGain;
    fx::Random random { 0x9e3779b9u };
    double size = 0.6, sizeTarget = 0.6;
    float damp = 0.5f, fade = 1.0f, fadeStep = 0.001f, gainCoeff = 0.001f;
    int grain = 4, grainPos = 0, tick = 0;
    bool fresh = true;
};
} // namespace coro
