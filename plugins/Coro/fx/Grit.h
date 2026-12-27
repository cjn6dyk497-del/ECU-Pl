#pragma once
#include "FxCommon.h"

namespace coro
{
// Saturação para voz: válvula, fita, fuzz e redução de bits.
class Grit
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        mix.prepare (fs, 0.02);
        drive.prepare (fs, 0.03);
        for (auto* g : { &highGain, &lowGain })
            g->prepare (fs, 0.03);
        highSplit = fx::onePole (fs, 1.0 / (2.0 * dsp::kPi * 2400.0));
        lowSplit = fx::onePole (fs, 1.0 / (2.0 * dsp::kPi * 300.0));
        modes.prepare (fs, 0.012);
        match.prepare (fs);
        match.setRange (0.005, 8.0);
        for (auto& c : channels)
        {
            c.dc.prepare (fs);
            c.fuzzHp.highPass (fs, 140.0);
            c.fuzzLp.lowPass (fs, 7500.0);
            c.tapeBump.peak (fs, 95.0, 0.9, 2.0);
            c.tapeTop.highShelf (fs, 9000.0, -3.0);
        }
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            c.tube.reset (kBias);
            c.tape.reset();
            c.fuzz.reset();
            c.dc.reset();
            for (auto* f : { &c.fuzzHp, &c.fuzzLp, &c.tapeBump, &c.tapeTop })
                f->reset();
            c.held = c.high = c.low = 0.0;
        }
        match.reset();
        hold = 1.0;
        fresh = true;
    }

    void setParams (const Context&, const GritParams& p)
    {
        mix.set (fx::percent (p.mix));
        drive.set (std::clamp (static_cast<double> (p.drive), 0.0, 10.0));
        // Tom em volta do centro: 5 não altera nada.
        const double t = std::clamp (static_cast<double> (p.tone), 0.0, 10.0) - 5.0;
        highGain.set (dsp::dbToGain (2.4 * t));
        lowGain.set (dsp::dbToGain (-0.7 * t));
        modes.set (p.mode);
    }

    void process (float* l, float* r, int n)
    {
        if (fresh)
        {
            for (auto* g : { &mix, &drive, &highGain, &lowGain })
                g->snap();
            modes.snap();
            setDrive();
            fresh = false;
        }
        for (int s = 0; s < n; ++s)
        {
            if (drive.moving())
            {
                drive.next();
                setDrive();
            }
            modes.next();
            highGain.next();
            lowGain.next();

            hold += holdRate / fs;
            const bool sample = hold >= 1.0;
            if (sample)
                hold -= std::floor (hold);

            const double inL = fx::safe (l[s]), inR = fx::safe (r[s]);
            double wetL = shape (channels[0], inL, sample), wetR = shape (channels[1], inR, sample);
            const double g = match.next (inL, inR, wetL, wetR), m = mix.next();
            wetL *= g;
            wetR *= g;
            l[s] = static_cast<float> (l[s] + m * (wetL - l[s]));
            r[s] = static_cast<float> (r[s] + m * (wetR - r[s]));
        }
    }

private:
    static constexpr double kBias = 0.35;

    struct Channel
    {
        fx::Adaa<fx::TanhShape> tube;
        fx::Adaa<fx::TapeShape> tape;
        fx::Adaa<fx::ClipShape> fuzz;
        dsp::Biquad fuzzHp, fuzzLp, tapeBump, tapeTop;
        dsp::DcBlocker dc;
        double held = 0.0, high = 0.0, low = 0.0;
    };

    void setDrive()
    {
        const double d = drive.current();
        tubeGain = dsp::dbToGain (-4.0 + 3.2 * d);
        tapeGain = dsp::dbToGain (-4.0 + 2.6 * d);
        fuzzGain = dsp::dbToGain (12.0 + 3.0 * d);
        holdRate = std::min (fs, fx::lerpLog (22000.0, 2600.0, 0.1 * d));
        crushSteps = std::pow (2.0, fx::lerp (7.0, 2.0, 0.1 * d));
    }

    double shape (Channel& c, double x, bool sample)
    {
        double y = 0.0;
        if (modes[gritTube] > 0.0)
            y += modes[gritTube] * (c.tube.process (tubeGain * x + kBias) - tubeRest) * 1.14 / tubeGain;
        if (modes[gritTape] > 0.0)
            y += modes[gritTape] * c.tapeTop.process (c.tape.process (tapeGain * c.tapeBump.process (x))) / tapeGain;
        if (modes[gritFuzz] > 0.0)
            y += modes[gritFuzz] * c.fuzzLp.process (c.fuzz.process (fuzzGain * c.fuzzHp.process (x))) * 0.25;
        if (modes[gritCrush] > 0.0)
        {
            if (sample)
            {
                // Degraus menores perto do zero: a voz baixa não some.
                const double q = std::round (std::sqrt (std::min (std::abs (x), 1.5)) * crushSteps) / crushSteps;
                c.held = x < 0.0 ? -q * q : q * q;
            }
            y += modes[gritCrush] * c.held;
        }
        c.high += highSplit * (y - c.high);
        c.low += lowSplit * (y - c.low);
        return c.dc.process (y + (highGain.current() - 1.0) * (y - c.high) + (lowGain.current() - 1.0) * c.low);
    }

    double fs = 48000.0;
    double tubeRest = std::tanh (kBias);
    std::array<Channel, 2> channels;
    fx::Glide mix, drive, highGain, lowGain;
    fx::ModeFade<4> modes;
    fx::LevelMatch match;
    double tubeGain = 1.0, tapeGain = 1.0, fuzzGain = 1.0, holdRate = 20000.0, crushSteps = 64.0, hold = 1.0;
    double highSplit = 0.0, lowSplit = 0.0;
    bool fresh = true;
};
} // namespace coro
