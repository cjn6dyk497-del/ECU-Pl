#pragma once

// Oitava (oitavador) e Nuvem (reverb ambiente), dois pedais que só existem no Rig 2.
// Sem dependência do JUCE. O som direto nunca atrasa.

#include <array>

#include "../../common/dsp/DelayLine.h"
#include "../../common/dsp/Filters.h"
#include "../Dobra/DoublerEngine.h"

namespace oitava
{
// Sub: uma oitava abaixo, analógica (uma nota por vez). Deep: uma e duas abaixo. Up: oitava acima de fuzz antigo.
// Organ: abaixo e acima, aceita acordes. Fifth: uma quinta acima. Twelve: imita as doze cordas.
enum Mode { sub = 0, deep, up, organ, fifth, twelve, numModes };

struct Params
{
    int   mode    = sub;
    float voice   = 0.6f; // 0..1: volume das vozes novas
    float dry     = 0.8f; // 0..1: volume da guitarra
    float tone    = 0.4f; // 0..1: só nas vozes novas
    float levelDb = 0.0f;
};

// Muda a afinação sem mudar o tempo: lê a linha mais depressa (ou mais devagar) e, quando o atraso
// acaba, pula para o ponto mais parecido com aquele em que está. Aceita acordes.
class Shifter
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare (static_cast<std::size_t> (0.16 * fs));
        guide.prepare (static_cast<std::size_t> (0.16 * fs));
        soft.lowPass (fs, 1800.0);
        setSemitones (0.0);
        reset();
    }

    void reset()
    {
        line.reset();
        guide.reset();
        soft.reset();
        fade = 1.0;
        delay = old = start();
    }

    void setSemitones (double semitones)
    {
        ratio = std::pow (2.0, semitones / 12.0);
        const double fadeTime = 0.007 / std::max (1.0, ratio - 0.5);
        fadeStep = 1.0 / (fadeTime * fs);
        nearest = 0.002 * fs + std::max (0.0, ratio - 1.0) * fadeTime * fs;
        farthest = nearest + 0.044 * fs;
        delay = old = start();
    }

    double process (float x)
    {
        line.push (x);
        guide.push (static_cast<float> (soft.process (x)));
        delay += 1.0 - ratio;
        old += 1.0 - ratio;
        if (fade >= 1.0 && (ratio > 1.0 ? delay <= nearest : delay >= farthest))
            jump();
        double y = line.read (std::max (1.0, delay));
        if (fade < 1.0)
        {
            const double g = 0.5 - 0.5 * std::cos (dsp::kPi * fade);
            y = g * y + (1.0 - g) * line.read (std::max (1.0, old));
            fade += fadeStep;
        }
        return y;
    }

private:
    double start() const { return ratio > 1.0 ? nearest + 0.02 * fs : nearest + 0.01 * fs; }

    // Semelhança entre o trecho que está sendo lido e o mesmo trecho "lag" amostras adiante no atraso.
    double likeness (int here, int lag, int step) const
    {
        double both = 0, self = 1.0e-12;
        const int length = static_cast<int> (0.012 * fs);
        for (int i = 0; i < length; i += step)
        {
            const double a = guide.readInt (static_cast<std::size_t> (here + i)), b = guide.readInt (static_cast<std::size_t> (here + lag + i));
            both += a * b;
            self += b * b;
        }
        return both / std::sqrt (self);
    }

    void jump()
    {
        const int here = static_cast<int> (delay), side = ratio > 1.0 ? 1 : -1;
        const int shortest = static_cast<int> (0.010 * fs), longest = std::min (static_cast<int> (0.034 * fs), side > 0 ? static_cast<int> (0.034 * fs) : here - static_cast<int> (nearest));
        int best = shortest;
        double top = -1.0e9;
        const auto look = [&] (int from, int to, int stride, int step) {
            for (int lag = std::max (shortest, from); lag <= std::min (longest, to); lag += stride)
                if (const double s = likeness (here, side * lag, step); s > top)
                {
                    top = s;
                    best = lag;
                }
        };
        look (shortest, longest, 4, 5);
        top = -1.0e9;
        look (best - 4, best + 4, 1, 3);
        old = delay;
        delay += side * best;
        fade = 0.0;
    }

    double fs = 48000.0, ratio = 1.0, delay = 1000, old = 1000, fade = 1.0, fadeStep = 0.003, nearest = 100, farthest = 2000;
    dsp::DelayLine line, guide;
    dsp::Biquad soft;
};

class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // As vozes afinadas trabalham perto de 48 kHz: o som delas não passa de 11 kHz.
        factor = std::max (1, static_cast<int> (std::lround (fs / 48000.0)));
        rate = fs / factor;
        for (auto* f : { &downA, &upA })
            f->lowPass (fs, std::min (11000.0, 0.42 * rate), 0.541);
        for (auto* f : { &downB, &upB })
            f->lowPass (fs, std::min (11000.0, 0.42 * rate), 1.307);
        for (auto& v : shifters)
            v.prepare (rate);
        for (auto* s : { &voice, &dry, &level })
            s->prepare (fs);
        peakFall = std::exp (-1.0 / (0.030 * fs));
        slow = 1.0 - std::exp (-1.0 / (0.012 * fs));
        trackHp.highPass (fs, 65.0);
        trackLp.lowPass (fs, 380.0);
        trackLp2.lowPass (fs, 380.0);
        dc.prepare (fs);
        appliedMode = -1;
        apply();
        reset();
    }

    void reset()
    {
        for (auto& v : shifters)
            v.reset();
        for (auto* f : { &trackHp, &trackLp, &trackLp2, &toneLp, &toneLp2, &downA, &downB, &upA, &upB })
            f->reset();
        count = 0;
        now = before = 0.0;
        dc.reset();
        for (auto* s : { &voice, &dry, &level })
            s->snap();
        peak = last = body = 0.0;
        flip = flip2 = 1.0;
        armed = false;
    }

    void setParams (const Params& p)
    {
        params = p;
        apply();
    }

    float process (float input)
    {
        double y = 0.0;
        switch (params.mode)
        {
            case sub:
            case deep:
            {
                // Divisor de frequência: a fundamental, com o sinal trocado a cada volta completa.
                const double x = trackLp2.process (trackLp.process (trackHp.process (input)));
                peak = std::max (std::fabs (x), peak * peakFall);
                if (x < -0.45 * peak)
                    armed = true;
                if (armed && last <= 0.0 && x > 0.0 && peak > 1.0e-5)
                {
                    armed = false;
                    flip = -flip;
                    if (flip > 0.0)
                        flip2 = -flip2;
                }
                last = x;
                const double one = 1.7 * x * flip;
                y = params.mode == sub ? one : 0.55 * one + 1.15 * one * flip2;
                break;
            }
            case up:
            {
                // Retificar dobra a frequência, como nos pedais com transformador.
                const double x = trackHp.process (input), a = std::fabs (x);
                body += slow * (a - body);
                y = 2.4 * (a - body);
                y = 0.6 * std::tanh (3.0 * y);
                break;
            }
            default:
                y = voices (input);
                break;
        }
        y = dc.process (toneLp2.process (toneLp.process (y)));
        return static_cast<float> ((input * dry.next() + y * voice.next()) * level.next());
    }

private:
    double voices (float input)
    {
        const double x = factor == 1 ? input : downB.process (downA.process (input));
        if (count == 0)
        {
            before = now;
            const auto v = static_cast<float> (x);
            if (params.mode == organ)
                now = 0.75 * shifters[0].process (v) + 0.55 * shifters[1].process (v) + 0.28 * shifters[2].process (v);
            else if (params.mode == fifth)
                now = 0.95 * shifters[0].process (v);
            else // twelve: a oitava e um uníssono um pouco desafinado
                now = 0.70 * shifters[0].process (v) + 0.50 * shifters[1].process (v);
        }
        const double t = static_cast<double> (count + 1) / factor, y = before + t * (now - before);
        count = count + 1 == factor ? 0 : count + 1;
        return factor == 1 ? y : upB.process (upA.process (y));
    }

    void apply()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        const int m = std::clamp (params.mode, 0, numModes - 1);
        if (m != appliedMode)
        {
            shifters[0].setSemitones (m == organ ? -12.0 : (m == fifth ? 7.02 : 12.05));
            shifters[1].setSemitones (m == organ ? 12.0 : -0.09);
            shifters[2].setSemitones (19.02);
            trackHp.highPass (fs, m == up ? 180.0 : 65.0);
        }
        if (m != appliedMode || params.tone != appliedTone)
        {
            const bool low = m == sub || m == deep;
            const double hz = (low ? 170.0 : 1500.0) * std::pow (low ? 12.0 : 7.0, knob (params.tone));
            toneLp.lowPass (fs, hz);
            toneLp2.lowPass (fs, hz * 1.6);
            appliedTone = params.tone;
        }
        appliedMode = m;
        voice.setTarget (1.5 * knob (params.voice));
        dry.setTarget (knob (params.dry));
        level.setTarget (dsp::dbToGain (params.levelDb));
    }

    Params params;
    double fs = 48000.0, peakFall = 0, slow = 0, peak = 0, last = 0, body = 0, flip = 1, flip2 = 1;
    bool armed = false;
    int appliedMode = -1, factor = 1, count = 0;
    float appliedTone = -1.0f;
    double rate = 48000.0, now = 0, before = 0;
    std::array<Shifter, 3> shifters;
    dsp::Biquad downA, downB, upA, upB, trackHp, trackLp, trackLp2, toneLp, toneLp2;
    dsp::DcBlocker dc;
    dsp::Smoother voice, dry, level;
};
} // namespace oitava

//==============================================================================
namespace nuvem
{
// Plate: chapa de metal, densa e clara. Hall: sala grande. Shimmer: a cauda sobe uma oitava a cada volta.
// Swell: cada nota entra devagar, sem palheta. Gated: cauda cheia que corta de uma vez. Endless: quase não acaba.
enum Mode { plate = 0, hall, shimmer, swell, gated, endless, numModes };

struct Params
{
    int   mode     = hall;
    float mix      = 0.35f; // 0..1
    float decay    = 0.5f;  // 0..1
    float tone     = 0.55f; // 0..1
    float mod      = 0.3f;  // 0..1
    float preMs    = 20.0f; // 0..250
    float outputDb = 0.0f;
};

// Oito linhas de atraso que se realimentam cruzadas. Tudo roda perto de 48 kHz, mesmo com
// sobreamostragem por fora: a cauda não passa de 11 kHz.
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        factor = std::max (1, static_cast<int> (std::lround (fs / 48000.0)));
        rate = fs / factor;
        ms = rate / 1000.0;
        for (std::size_t c = 0; c < 2; ++c)
        {
            for (auto* f : { &downA[c], &downB[c], &upA[c], &upB[c] })
                f->lowPass (fs, std::min (11000.0, 0.42 * rate), f == &downA[c] || f == &upA[c] ? 0.541 : 1.307);
            pre[c].prepare (static_cast<std::size_t> (270.0 * ms));
            for (auto& d : diffusers[c])
                d.line.prepare (static_cast<std::size_t> (25.0 * ms));
            shifters[c].prepare (rate, 0.13);
            shifters[c].setPitch (2.0, 0.085 * rate);
        }
        for (auto& l : lines)
            l.line.prepare (static_cast<std::size_t> (150.0 * ms));
        mix.prepare (fs);
        level.prepare (fs);
        for (auto* s : { &depth, &feed, &preDelay })
            s->prepare (rate, 0.08);
        apply();
        reset();
    }

    void reset()
    {
        for (std::size_t c = 0; c < 2; ++c)
        {
            for (auto* f : { &downA[c], &downB[c], &upA[c], &upB[c], &shineLp[c], &shineHp[c] })
                f->reset();
            pre[c].reset();
            for (auto& d : diffusers[c])
                d.line.reset();
            shifters[c].reset();
            now[c] = before[c] = shine[c] = dark[c] = 0.0;
        }
        for (auto& l : lines)
        {
            l.line.reset();
            l.low = l.floor = 0.0;
        }
        phase = quick = lazy = rise = energy = 0.0;
        door = 0.0;
        hold = 0;
        count = 0;
        for (auto* s : { &mix, &level, &depth, &feed, &preDelay })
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
            float* io[2] = { left + i, right + i };
            double in[2];
            for (std::size_t c = 0; c < 2; ++c)
                in[c] = factor == 1 ? *io[c] : downB[c].process (downA[c].process (*io[c]));
            if (count == 0)
            {
                before = now;
                tick (in);
            }
            const double t = static_cast<double> (count + 1) / factor;
            count = count + 1 == factor ? 0 : count + 1;

            const double m = mix.next(), out = level.next();
            const double dryGain = std::cos (0.5 * dsp::kPi * m), wetGain = std::sin (0.5 * dsp::kPi * m);
            for (std::size_t c = 0; c < 2; ++c)
            {
                double wet = before[c] + t * (now[c] - before[c]);
                if (factor > 1)
                    wet = upB[c].process (upA[c].process (wet));
                *io[c] = static_cast<float> ((*io[c] * dryGain + wet * wetGain) * out);
            }
        }
    }

private:
    struct Diffuser { dsp::DelayLine line; };
    struct Line
    {
        dsp::DelayLine line;
        double length = 100, gain = 0.5, low = 0, floor = 0;
    };

    void tick (const double (&in)[2])
    {
        static constexpr double diffuserMs[2][4] { { 4.77, 3.59, 12.73, 9.31 }, { 5.13, 3.97, 11.91, 8.69 } };
        const double loud = std::max (std::fabs (in[0]), std::fabs (in[1]));
        quick += (loud > quick ? quickUp : quickDown) * (loud - quick);
        lazy += (loud > lazy ? lazyUp : lazyDown) * (loud - lazy);

        double entry = 1.0;
        if (params.mode == swell)
        {
            // Nota nova: recomeça do silêncio e sobe.
            if (quick > 1.6 * lazy + 0.002)
                rise += 0.02 * (0.0 - rise);
            else
                rise += riseStep * (1.0 - rise);
            entry = 3.5 * rise * rise;
        }

        const double wander = depth.next(), send = feed.next(), before0 = preDelay.next();
        phase += 1.0 / rate;
        if (phase >= 1000.0)
            phase -= 1000.0;

        double x[2];
        for (std::size_t c = 0; c < 2; ++c)
        {
            pre[c].push (static_cast<float> (in[c] * entry));
            double v = pre[c].read (std::max (1.0, before0)) + (params.mode == shimmer ? shine[c] : 0.0);
            for (std::size_t k = 0; k < 4; ++k)
            {
                auto& d = diffusers[c][k];
                const double g = k < 2 ? 0.72 : 0.60, old = d.line.read (diffuserMs[c][k] * ms), w = v - g * old;
                d.line.push (static_cast<float> (w));
                v = old + g * w;
            }
            x[c] = v * send;
        }

        // Troca entre as linhas: matriz de Householder, que não cria nem perde energia.
        std::array<double, 8> out;
        double sum = 0.0, power = 0.0;
        for (std::size_t k = 0; k < 8; ++k)
        {
            auto& l = lines[k];
            const double turn = std::sin (2 * dsp::kPi * (phase * (0.31 + 0.11 * static_cast<double> (k)) + 0.13 * static_cast<double> (k)));
            const double y = l.line.read (l.length + wander * (1.0 + turn));
            l.low += damping * (y - l.low);
            l.floor += rumble * (l.low - l.floor);
            out[k] = l.low - l.floor;
            sum += out[k];
            power += out[k] * out[k];
        }
        energy += 0.002 * (power - energy);
        const double calm = energy > 0.5 ? std::sqrt (0.5 / energy) : 1.0; // não deixa a cauda crescer sem fim
        sum *= 0.25;
        now = { 0.0, 0.0 };
        for (std::size_t k = 0; k < 8; ++k)
        {
            const double back = (out[k] - sum) * lines[k].gain * calm;
            lines[k].line.push (static_cast<float> (x[k & 1] * (k & 2 ? -1.0 : 1.0) + back));
            now[k & 1] += out[k] * (k & 4 ? -1.0 : 1.0);
        }
        for (std::size_t c = 0; c < 2; ++c)
        {
            now[c] *= wetTrim;
            if (params.mode == endless) // escurece na saída, para a volta não perder nada
                now[c] = dark[c] += shade * (now[c] - dark[c]);
            if (params.mode == shimmer)
                shine[c] = 0.62 * std::tanh (shineHp[c].process (shineLp[c].process (shifters[c].process (static_cast<float> (now[c]), 0.0))));
        }
        if (params.mode == gated)
        {
            if (loud > 0.012 && quick > 0.9 * lazy)
                hold = holdTime;
            else if (hold > 0)
                --hold;
            door += hold > 0 ? 0.004 * (1.0 - door) : -0.0011 * door;
            now[0] *= door;
            now[1] *= door;
        }
    }

    void apply()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        static constexpr double lengthMs[8] { 29.71, 37.13, 41.09, 46.73, 53.29, 60.17, 67.31, 73.87 };
        //                                   Plate  Hall   Shimmer Swell  Gated  Endless
        static constexpr double scale[]    { 0.62,  1.25,  1.30,   1.30,  0.80,  1.45 },
                                shortest[] { 0.4,   0.9,   1.5,    1.5,   2.0,   12.0 }, longest[] { 6.0, 14.0, 14.0, 16.0, 2.0, 90.0 }, // s
                                top[]      { 5200,  3400,  3800,   3000,  4600,  14000 },
                                floorHz[]  { 90.0,  45.0,  110.0,  80.0,  90.0,  12.0 },
                                sends[]    { 0.50,  0.42,  0.34,   0.55,  0.62,  0.24 };
        const auto m = static_cast<std::size_t> (std::clamp (params.mode, 0, numModes - 1));
        const double seconds = shortest[m] * std::pow (longest[m] / shortest[m], knob (params.decay));
        for (std::size_t k = 0; k < 8; ++k)
        {
            lines[k].length = lengthMs[k] * scale[m] * ms;
            lines[k].gain = std::pow (10.0, -3.0 * lines[k].length / (rate * seconds));
        }
        const double hz = top[m] * std::pow (4.0, knob (params.tone) - 0.5);
        damping = 1.0 - std::exp (-2 * dsp::kPi * std::min (hz, 0.45 * rate) / rate);
        shade = 1.0 - std::exp (-2 * dsp::kPi * std::min (2400.0 * std::pow (4.0, knob (params.tone) - 0.5), 0.45 * rate) / rate);
        rumble = 1.0 - std::exp (-2 * dsp::kPi * floorHz[m] / rate);
        wetTrim = 0.62;
        quickUp = 1.0 - std::exp (-1.0 / (0.003 * rate));
        quickDown = 1.0 - std::exp (-1.0 / (0.060 * rate));
        lazyUp = 1.0 - std::exp (-1.0 / (0.060 * rate));
        lazyDown = 1.0 - std::exp (-1.0 / (0.120 * rate));
        riseStep = 1.0 / (0.22 * rate);
        holdTime = static_cast<int> ((0.08 + 0.75 * knob (params.decay)) * rate);
        for (std::size_t c = 0; c < 2; ++c)
        {
            shineLp[c].lowPass (rate, 5500.0);
            shineHp[c].highPass (rate, 350.0);
        }
        // Cauda longa junta mais energia: manda menos para dentro.
        feed.setTarget (sends[m] / std::sqrt (std::max (1.0, 0.35 * seconds)));
        depth.setTarget (0.55 * knob (params.mod) * ms);
        preDelay.setTarget (std::max (1.0, std::clamp (static_cast<double> (params.preMs), 0.0, 260.0) * ms));
        mix.setTarget (knob (params.mix));
        level.setTarget (dsp::dbToGain (params.outputDb));
    }

    Params params;
    double fs = 48000.0, rate = 48000.0, ms = 48.0;
    int factor = 1, count = 0, hold = 0, holdTime = 1000;
    std::array<dsp::Biquad, 2> downA, downB, upA, upB, shineLp, shineHp;
    std::array<dsp::DelayLine, 2> pre;
    std::array<std::array<Diffuser, 4>, 2> diffusers;
    std::array<dobra::PitchVoice, 2> shifters;
    std::array<Line, 8> lines;
    std::array<double, 2> now {}, before {}, shine {}, dark {};
    double damping = 0.3, shade = 0.3, rumble = 0.01, wetTrim = 0.6, quickUp = 0, quickDown = 0, lazyUp = 0, lazyDown = 0, riseStep = 0;
    double phase = 0, quick = 0, lazy = 0, rise = 0, energy = 0, door = 0;
    dsp::Smoother mix, level, depth, feed, preDelay;
};
} // namespace nuvem
