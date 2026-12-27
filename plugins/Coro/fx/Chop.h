#pragma once
#include "FxCommon.h"

namespace coro
{
// Porta rítmica presa à grade do DAW. O volume é calculado da posição musical,
// então cai sempre no mesmo lugar, com qualquer tamanho de bloco.
class Chop
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        clock.prepare (fs);
        for (auto* g : { &depth, &smooth, &pan })
            g->prepare (fs, 0.02);
        stutterMix.prepare (fs, 0.004);
        slew = fx::onePole (fs, kSlew);
        maxDelay = static_cast<std::size_t> (kMaxSeconds * fs);
        for (auto& b : lines)
            b.prepare (maxDelay + 8);
        reset();
    }

    void reset()
    {
        clock.reset();
        for (auto& b : lines)
            b.reset();
        recorded = 0;
        tap = oldTap = 0;
        tapIndex = -1.0e18;
        tapFade = 1.0;
        fresh = true;
    }

    void setParams (const Context& c, const ChopParams& p)
    {
        clock.set (c);
        division = fx::divisionBeats (p.division);
        pattern = std::clamp (p.pattern, 0, static_cast<int> (chopGallop));
        depth.set (fx::percent (p.depth));
        smooth.set (fx::percent (p.smooth));
        pan.set (fx::percent (p.pan));
        stutterMix.set (pattern == chopStutter ? 1.0 : 0.0);
    }

    void process (float* l, float* r, int n)
    {
        const bool first = fresh;
        if (fresh)
        {
            for (auto* g : { &depth, &smooth, &pan, &stutterMix })
                g->snap();
            fresh = false;
        }
        for (int s = 0; s < n; ++s)
        {
            const double sm = smooth.next(), dp = depth.next(), pn = pan.next(), st = stutterMix.next();
            // A suavização atrasa o volume; olhar a grade um pouco adiante compensa.
            const Gate g = gateAt (clock.position() + 1.0e-9, sm);
            const Gate ahead = pattern == chopStutter ? g : gateAt (clock.position() + 2.0 * kSlew * fs / clock.samplesPerBeat(), sm);
            clock.advance();

            // Ganhos por lado: profundidade da porta e alternância.
            const double open = 1.0 - dp * (1.0 - ahead.open);
            const double targetL = open * (ahead.right ? 1.0 - pn : 1.0), targetR = open * (ahead.right ? 1.0 : 1.0 - pn);
            if (first && s == 0)
            {
                gainL = easeL = targetL;
                gainR = easeR = targetR;
            }
            easeL = approach (easeL, targetL);
            easeR = approach (easeR, targetR);
            gainL = approach (gainL, easeL);
            gainR = approach (gainR, easeR);

            double x[2] = { fx::safe (l[s]), fx::safe (r[s]) };
            lines[0].push (static_cast<float> (x[0]));
            lines[1].push (static_cast<float> (x[1]));
            recorded = std::min (recorded + 1, maxDelay);
            stutter (g, sm);
            if (st > 0.0)
            {
                const double a = 0.5 * dsp::kPi * fx::smoothStep (tapFade), fadeIn = std::sin (a), fadeOut = std::cos (a);
                for (std::size_t c = 0; c < 2; ++c)
                {
                    double y = lines[c].readInt (tap);
                    if (tapFade < 1.0)
                        y = fadeIn * y + fadeOut * static_cast<double> (lines[c].readInt (oldTap));
                    x[c] += st * dp * (y - x[c]);
                }
            }
            tapFade = std::min (1.0, tapFade + tapStep);

            l[s] = static_cast<float> (x[0] * gainL);
            r[s] = static_cast<float> (x[1] * gainR);
        }
    }

private:
    static constexpr double kSlew = 0.0005, kMaxSeconds = 4.6; // três fatias de 1/4 a 40 BPM

    struct Gate { double open = 1.0; bool right = false; double index = 0.0; int repeat = 0; };

    double approach (double value, double target) const
    {
        value += slew * (target - value);
        return std::abs (target - value) < 1.0e-7 ? target : value;
    }

    // Trecho aberto de "length" semínimas, visto "t" depois do início.
    double pulse (double t, double length, double sm) const
    {
        if (t < 0.0 || t >= length)
            return 0.0;
        const double minimum = 0.0015 * fs / clock.samplesPerBeat();
        const double edge = std::min (0.5 * length, minimum + 0.45 * sm * length);
        const double x = std::min (1.0, std::min (t, length - t) / edge);
        return 0.5 - 0.5 * std::cos (dsp::kPi * x);
    }

    Gate gateAt (double beats, double sm) const
    {
        Gate g;
        switch (pattern)
        {
            case chopTrance:
            {
                static constexpr std::array<bool, 16> steps { true, false, true, true, false, true, true, false,
                                                              true, true, false, true, true, false, true, true };
                g.index = std::floor (beats / division);
                const double inBar = g.index - 16.0 * std::floor (g.index / 16.0);
                const bool on = steps[static_cast<std::size_t> (inBar) & 15u];
                g.open = on ? pulse (beats - g.index * division, 0.78 * division, sm) : 0.0;
                break;
            }
            case chopTriplet: // três pulsos no tempo de duas divisões
            {
                const double step = division * 2.0 / 3.0;
                g.index = std::floor (beats / step);
                g.open = pulse (beats - g.index * step, 0.55 * step, sm);
                break;
            }
            case chopStutter: // primeira divisão ao vivo, as três seguintes a repetem
            {
                g.index = std::floor (beats / division);
                g.repeat = static_cast<int> (g.index - 4.0 * std::floor (g.index / 4.0));
                break;
            }
            case chopGallop: // longo, curto, curto
            {
                const double cycleLength = 2.0 * division, cycle = std::floor (beats / cycleLength);
                const double t = beats - cycle * cycleLength;
                const int hit = t < division ? 0 : (t < 1.5 * division ? 1 : 2);
                const double start = hit == 0 ? 0.0 : (hit == 1 ? division : 1.5 * division);
                g.open = pulse (t - start, hit == 0 ? 0.62 * division : 0.36 * division, sm);
                g.index = 3.0 * cycle + hit;
                break;
            }
            default:
                g.index = std::floor (beats / division);
                g.open = pulse (beats - g.index * division, 0.5 * division, sm);
                break;
        }
        g.right = fx::isOdd (g.index);
        return g;
    }

    // Repetir a fatia é ler 1, 2 ou 3 fatias atrás. Cada troca é uma passagem cruzada.
    void stutter (const Gate& g, double sm)
    {
        if (pattern != chopStutter || g.index == tapIndex)
            return;
        tapIndex = g.index;
        const double slice = division * clock.samplesPerBeat();
        const auto wanted = static_cast<std::size_t> (std::lround (slice * g.repeat));
        const std::size_t next = wanted < recorded ? wanted : 0; // ainda não gravou: segue ao vivo
        if (next == tap)
            return;
        oldTap = tapFade < 0.5 ? oldTap : tap;
        tap = next;
        tapFade = 0.0;
        tapStep = 1.0 / std::max (1.0, std::min (0.4 * slice, fs * 0.004 + 0.3 * sm * slice));
    }

    double fs = 48000.0, division = 0.5, slew = 0.03, gainL = 1.0, gainR = 1.0, easeL = 1.0, easeR = 1.0;
    int pattern = chopStraight;
    fx::BeatClock clock;
    fx::Glide depth, smooth, pan, stutterMix;
    std::array<dsp::DelayLine, 2> lines;
    std::size_t maxDelay = 0, recorded = 0, tap = 0, oldTap = 0;
    double tapIndex = -1.0e18, tapFade = 1.0, tapStep = 0.01;
    bool fresh = true;
};
} // namespace coro
