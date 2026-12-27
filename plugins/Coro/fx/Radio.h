#pragma once
#include "FxCommon.h"

namespace coro
{
// Voz por um meio de transmissão: telefone, rádio AM, megafone e disco.
class Radio
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        for (auto* g : { &mix, &noiseAmount })
            g->prepare (fs, 0.02);
        for (auto* g : { &amount, &amountEase })
            g->prepare (fs / kFine, 0.035);
        modes.prepare (fs, 0.015);
        match.prepare (fs);
        match.setRange (0.02, 8.0);
        attack = fx::onePole (fs, 0.010);
        release = fx::onePole (fs, 0.220);
        crackleDecay = std::exp (-1.0 / (0.00035 * fs));
        for (std::size_t m = 0; m < 4; ++m)
            for (auto& c : noiseBands[m])
            {
                static constexpr std::array<double, 4> lows { 450.0, 250.0, 600.0, 900.0 }, highs { 3000.0, 3800.0, 4000.0, 9000.0 };
                c.hp.highPass (fs, lows[m]);
                c.lp.lowPass (fs, highs[m]);
            }
        for (auto& f : rumble)
            f.lowPass (fs, 55.0, 0.9);
        reset();
    }

    void reset()
    {
        for (auto& m : voices)
            for (auto& c : m)
            {
                for (auto* f : { &c.hp1, &c.hp2, &c.peak1, &c.peak2, &c.lp1, &c.lp2 })
                    f->reset();
                c.sat.reset();
            }
        for (auto& m : noiseBands)
            for (auto& c : m)
            {
                c.hp.reset();
                c.lp.reset();
            }
        for (auto& f : rumble) f.reset();
        crackle.fill (0.0);
        random.reset();
        match.reset();
        energy = envelope = 0.0;
        humPhase = whistlePhase = slowPhase = 0.0;
        tick = 0;
        fresh = true;
    }

    void setParams (const Context&, const RadioParams& p)
    {
        mix.set (fx::percent (p.mix));
        noiseAmount.set (fx::percent (p.noise));
        amountEase.set (fx::percent (p.amount));
        modes.set (p.mode);
    }

    void process (float* l, float* r, int n)
    {
        if (fresh)
        {
            for (auto* g : { &mix, &noiseAmount, &amountEase })
                g->snap();
            amount.set (amountEase.current());
            amount.snap();
            modes.snap();
            setFilters();
            fresh = false;
        }
        for (int s = 0; s < n; ++s)
        {
            // Passos bem curtos e partida gradual: mover filtros aos saltos faria chiado.
            if (tick % kFine == 0 && (amountEase.moving() || amount.moving()))
            {
                amount.set (amountEase.next());
                amount.next();
                setFilters();
            }
            if (tick == 0)
            {
                slowPhase = wrap (slowPhase + 0.23 * fx::kTick / fs);
                fading = 0.6 * std::sin (2.0 * dsp::kPi * slowPhase) + 0.4 * std::sin (6.0 * dsp::kPi * slowPhase + 1.0);
            }
            tick = (tick + 1) % fx::kTick;
            modes.next();

            const double inL = fx::safe (l[s]), inR = fx::safe (r[s]);
            double wetL = 0.0, wetR = 0.0;
            for (int m = 0; m < 4; ++m)
                if (modes[m] > 0.0)
                {
                    auto& v = voices[static_cast<std::size_t> (m)];
                    wetL += modes[m] * v[0].process (inL, driveGain[static_cast<std::size_t> (m)]);
                    wetR += modes[m] * v[1].process (inR, driveGain[static_cast<std::size_t> (m)]);
                }
            const double g = match.next (inL, inR, wetL, wetR) * (1.0 + 0.12 * modes[radioAm] * amount.current() * fading);
            wetL *= g;
            wetR *= g;

            // O ruído segue a voz: em silêncio, some junto com ela.
            const double e = 0.5 * (inL * inL + inR * inR);
            energy += (e > energy ? attack : release * 2.0) * (e - energy);
            const double level = std::sqrt (energy);
            envelope += attack * (level - envelope);
            const double amt = noiseAmount.next() * envelope;
            if (amt > 1.0e-9)
            {
                double nl = 0.0, nr = 0.0;
                makeNoise (nl, nr);
                wetL += 0.5 * amt * nl;
                wetR += 0.5 * amt * nr;
            }

            const double m = mix.next();
            l[s] = static_cast<float> (l[s] + m * (wetL - l[s]));
            r[s] = static_cast<float> (r[s] + m * (wetR - r[s]));
        }
    }

private:
    static constexpr int kFine = 4;

    struct Voice
    {
        dsp::Biquad hp1, hp2, peak1, peak2, lp1, lp2;
        fx::Adaa<fx::TanhShape> sat;
        double process (double x, double drive)
        {
            x = peak2.process (peak1.process (hp2.process (hp1.process (x))));
            return lp2.process (lp1.process (sat.process (drive * x))) / drive;
        }
    };
    struct NoiseBand { dsp::Biquad hp, lp; double process (double x) { return lp.process (hp.process (x)); } };
    struct Shape { double hp, lp, peak1, q1, gain1, peak2, q2, gain2, drive; };

    static double wrap (double p) { return p >= 1.0 ? p - 1.0 : p; }

    void setFilters()
    {
        // Valores com amount em 100 %; em 0 % a voz passa quase inteira.
        static constexpr std::array<Shape, 4> shapes { {
            { 380.0, 3000.0, 1700.0, 1.0, 5.0, 900.0, 1.2, 1.5, 5.0 },    // telefone
            { 190.0, 3900.0, 800.0, 0.7, 4.0, 2600.0, 1.0, 2.0, 3.5 },    // AM
            { 520.0, 4300.0, 1350.0, 2.2, 9.0, 2700.0, 2.8, 7.0, 16.0 },  // megafone
            { 85.0, 7500.0, 180.0, 0.8, 2.0, 2800.0, 0.8, 2.5, 2.0 },     // disco
        } };
        const double a = amount.current();
        for (std::size_t m = 0; m < shapes.size(); ++m)
        {
            const auto& s = shapes[m];
            auto& v = voices[m];
            driveGain[m] = fx::lerpLog (0.15, s.drive, a);
            const double hp = fx::lerpLog (20.0, s.hp, a), lp = fx::lerpLog (std::min (20000.0, 0.45 * fs), s.lp, a);
            for (auto& c : v)
            {
                c.hp1.highPass (fs, hp, 0.5412);
                c.hp2.highPass (fs, hp, 1.3066);
                c.lp1.lowPass (fs, lp, 0.5412);
                c.lp2.lowPass (fs, lp, 1.3066);
                c.peak1.peak (fs, s.peak1, s.q1, s.gain1 * a);
                c.peak2.peak (fs, s.peak2, s.q2, s.gain2 * a);
            }
        }
    }

    void makeNoise (double& left, double& right)
    {
        const double wl = random.bipolar(), wr = random.bipolar();
        humPhase = wrap (humPhase + 60.0 / fs);
        whistlePhase = wrap (whistlePhase + (1250.0 + 90.0 * fading) / fs);
        const double hum = std::sin (2.0 * dsp::kPi * humPhase);
        const double buzz = hum * hum * hum; // 60 e 180 Hz

        // Estalos: poucos por segundo, a maioria bem fraca.
        const double rate = 5.0 * modes[radioPhone] + 14.0 * modes[radioAm] + 3.0 * modes[radioMegaphone] + 22.0 * modes[radioVinyl];
        for (auto& c : crackle)
        {
            c *= crackleDecay;
            if (random.unipolar() * fs < rate)
            {
                const double a = random.unipolar();
                c = 6.0 * a * a * a + 0.4;
            }
        }
        const double cl = crackle[0], cr = crackle[1], cm = 0.5 * (cl + cr);
        const auto band = [this] (int m, std::size_t ch, double x) { return noiseBands[static_cast<std::size_t> (m)][ch].process (x); };

        if (const double w = modes[radioPhone]; w > 0.0)
        {
            const double x = w * (band (radioPhone, 0, wl * (3.0 + 2.0 * cm)) + 0.25 * buzz);
            left += x;
            right += x;
        }
        if (const double w = modes[radioAm]; w > 0.0)
        {
            const double x = w * (band (radioAm, 0, wl * (1.9 * (1.0 + 0.6 * fading) + 3.2 * cm)) + 0.10 * std::sin (2.0 * dsp::kPi * whistlePhase));
            left += x;
            right += x;
        }
        if (const double w = modes[radioMegaphone]; w > 0.0)
        {
            const double x = w * (band (radioMegaphone, 0, wl * (2.4 + 2.0 * cm)) + 0.35 * buzz);
            left += x;
            right += x;
        }
        if (const double w = modes[radioVinyl]; w > 0.0)
        {
            left += w * (band (radioVinyl, 0, wl * (0.45 + 7.0 * cl)) + 9.0 * rumble[0].process (wl));
            right += w * (band (radioVinyl, 1, wr * (0.45 + 7.0 * cr)) + 9.0 * rumble[1].process (wr));
        }
    }

    double fs = 48000.0;
    std::array<std::array<Voice, 2>, 4> voices;
    std::array<std::array<NoiseBand, 2>, 4> noiseBands;
    std::array<dsp::Biquad, 2> rumble;
    std::array<double, 2> crackle {};
    std::array<double, 4> driveGain { 1.0, 1.0, 1.0, 1.0 };
    fx::Glide mix, amount, amountEase, noiseAmount;
    fx::ModeFade<4> modes;
    fx::LevelMatch match;
    fx::Random random { 0x2b7e1516u };
    double attack = 0.0, release = 0.0, crackleDecay = 0.0, energy = 0.0, envelope = 0.0;
    double humPhase = 0.0, whistlePhase = 0.0, slowPhase = 0.0, fading = 0.0;
    int tick = 0;
    bool fresh = true;
};
} // namespace coro
