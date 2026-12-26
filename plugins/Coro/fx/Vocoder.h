#pragma once
#include "FxCommon.h"

namespace coro
{
// Vocoder de 28 bandas com portadora própria (serras antialiasing e ruído).
class Vocoder
{
public:
    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        const double top = std::min (12000.0, 0.40 * fs);
        for (int b = 0; b < kBands; ++b)
            centre[idx (b)] = fx::lerpLog (95.0, top, static_cast<double> (b) / (kBands - 1));
        const double ratio = std::sqrt (centre[1] / centre[0]);
        q = 0.644 / (ratio - 1.0 / ratio); // dois filtros iguais em série, cruzando a -3 dB
        for (int b = 0; b < kBands; ++b)
        {
            const auto i = idx (b);
            setBand (analysis, i, centre[i]);
            envCoeff[i] = static_cast<float> (fx::onePole (fs, 1.0 / (2.0 * dsp::kPi * std::clamp (centre[i] * 0.15, 20.0, 75.0))));
        }
        carrierCoeff = static_cast<float> (fx::onePole (fs, 0.040));
        invCoeff = static_cast<float> (fx::onePole (fs, 0.002));
        gainCoeff = fx::onePole (fs, 0.020);
        followCoeff = fx::onePole (fs / fx::kTick, 0.018);
        voicedCoeff = fx::onePole (fs, 0.004);
        for (auto* g : { &mix, &detail })
            g->prepare (fs, 0.02);
        for (auto* g : { &tone, &formant })
            g->prepare (fs / fx::kTick, 0.03);
        for (auto& f : airHp)
            f.highPass (fs, 4500.0);
        sHp.highPass (fs, 3200.0);
        sLp.lowPass (fs, 1100.0);
        match.prepare (fs, 0.2);
        match.setRange (0.1, 6.0);
        lastHz = 0.0;
        reset();
    }

    void reset()
    {
        for (auto& s : analysis.state) s.fill (0.0f);
        for (auto& ch : synthState)
            for (auto& s : ch) s.fill (0.0f);
        env1.fill (0.0f); env2.fill (0.0f);
        for (std::size_t i = 0; i < centre.size(); ++i) // estimativa até medir de verdade
            carrierEnergy[i] = static_cast<float> (std::min (0.2, 18.0 / centre[i]));
        inv.fill (0.0f);
        for (std::size_t i = 0; i < kOscs; ++i)
            oscs[i].phase = std::fmod (0.381966 * static_cast<double> (i + 1), 1.0);
        for (auto& f : airHp) f.reset();
        sHp.reset(); sLp.reset();
        eHigh = eLow = 0.0;
        noise.reset();
        match.reset();
        tick = 0;
        fresh = true;
    }

    void setParams (const Context& c, const VocoderParams& p)
    {
        mix.set (fx::percent (p.mix));
        detail.set (fx::percent (p.detail));
        tone.set (std::clamp (static_cast<double> (p.tone), 0.0, 10.0));
        formant.set (std::clamp (static_cast<double> (p.formant), -12.0, 12.0));
        const int key = ((c.key % 12) + 12) % 12;
        if (c.detectedHz > 20.0 && c.detectedHz < 4000.0)
            lastHz = c.detectedHz; // sem altura: segura a última nota
        setNotes (std::clamp (p.mode, 0, 3), key, c.scale);
    }

    void process (float* l, float* r, int n)
    {
        if (fresh)
            snap();
        for (int s = 0; s < n; ++s)
        {
            if (tick == 0)
                update();
            tick = (tick + 1) % fx::kTick;

            const double inL = fx::safe (l[s]), inR = fx::safe (r[s]);
            const double voice = 0.5 * (inL + inR);

            // Consoante ou vogal: compara os agudos com os graves da voz.
            const double hi = sHp.process (voice), lo = sLp.process (voice);
            eHigh += voicedCoeff * (hi * hi - eHigh);
            eLow += voicedCoeff * (lo * lo - eLow);
            const double share = eHigh / (eHigh + eLow + 1.0e-9);
            const double t = std::clamp ((share - 0.35) / 0.4, 0.0, 1.0);
            const double unvoiced = t * t * (3.0 - 2.0 * t);

            const double det = detail.next(), hiss = unvoiced * det;
            float carL = 0.0f, carR = 0.0f;
            carrier (static_cast<float> (1.0 - 0.7 * hiss), static_cast<float> (0.4 * hiss), carL, carR);

            float outL = 0.0f, outR = 0.0f;
            bands (static_cast<float> (voice), carL, carR, outL, outR);

            const double air = det * (0.12 + 0.88 * unvoiced) * 0.8;
            double wetL = outL + air * airHp[0].process (inL), wetR = outR + air * airHp[1].process (inR);
            const double g = match.next (inL, inR, wetL, wetR);
            wetL *= g;
            wetR *= g;

            const double m = mix.next();
            l[s] = static_cast<float> (l[s] + m * (wetL - l[s]));
            r[s] = static_cast<float> (r[s] + m * (wetR - r[s]));
        }
    }

private:
    static constexpr int kBands = 28;
    static constexpr std::size_t kOscs = 12;
    using Row = std::array<float, static_cast<std::size_t> (kBands)>;
    static std::size_t idx (int i) { return static_cast<std::size_t> (i); }

    struct Bank { Row a1 {}, a2 {}, a3 {}; std::array<Row, 4> state {}; };
    struct Osc { double phase = 0.0, step = 0.0, note = 0.0, target = 48.0; float gain = 0.0f, gainTarget = 0.0f, left = 0.7f, right = 0.7f, leftTarget = 0.7f, rightTarget = 0.7f; };

    void setBand (Bank& bank, std::size_t i, double f) const
    {
        const double g = std::tan (dsp::kPi * std::min (f, 0.45 * fs) / fs), k = 1.0 / q;
        const double a1 = 1.0 / (1.0 + g * (g + k));
        bank.a1[i] = static_cast<float> (a1);
        bank.a2[i] = static_cast<float> (g * a1);
        bank.a3[i] = static_cast<float> (g * g * a1);
    }

    static void bandPass (const Bank& c, Row& ic1, Row& ic2, Row& x, float k)
    {
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const float v3 = x[i] - ic2[i];
            const float v1 = c.a1[i] * ic1[i] + c.a2[i] * v3;
            const float v2 = ic2[i] + c.a2[i] * ic1[i] + c.a3[i] * v3;
            ic1[i] = 2.0f * v1 - ic1[i];
            ic2[i] = 2.0f * v2 - ic2[i];
            x[i] = k * v1;
        }
    }

    void bands (float voice, float carL, float carR, float& outL, float& outR)
    {
        const float k = static_cast<float> (1.0 / q);
        Row a, sl, sr;
        a.fill (voice);
        sl.fill (carL);
        sr.fill (carR);
        bandPass (analysis, analysis.state[0], analysis.state[1], a, k);
        bandPass (analysis, analysis.state[2], analysis.state[3], a, k);
        bandPass (synthesis, synthState[0][0], synthState[0][1], sl, k);
        bandPass (synthesis, synthState[0][2], synthState[0][3], sl, k);
        bandPass (synthesis, synthState[1][0], synthState[1][1], sr, k);
        bandPass (synthesis, synthState[1][2], synthState[1][3], sr, k);
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            env1[i] += envCoeff[i] * (std::abs (a[i]) - env1[i]);
            env2[i] += envCoeff[i] * (env1[i] - env2[i]);
            carrierEnergy[i] += carrierCoeff * (0.5f * (sl[i] * sl[i] + sr[i] * sr[i]) - carrierEnergy[i]);
            inv[i] += invCoeff * (invTarget[i] - inv[i]);
            const float g = env2[i] * inv[i];
            sl[i] *= g;
            sr[i] *= g;
        }
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            outL += sl[i];
            outR += sr[i];
        }
    }

    // Serra com os cantos arredondados (polyBLEP).
    static double saw (double phase, double step)
    {
        double y = 2.0 * phase - 1.0;
        if (phase < step)
        {
            const double t = phase / step;
            y -= t + t - t * t - 1.0;
        }
        else if (phase > 1.0 - step)
        {
            const double t = (phase - 1.0) / step;
            y -= t * t + t + t + 1.0;
        }
        return y;
    }

    void carrier (float tonal, float hiss, float& left, float& right)
    {
        const auto c = static_cast<float> (gainCoeff);
        for (auto& o : oscs)
        {
            o.gain += c * (o.gainTarget - o.gain);
            o.left += c * (o.leftTarget - o.left);
            o.right += c * (o.rightTarget - o.right);
            o.phase += o.step;
            if (o.phase >= 1.0)
                o.phase -= 1.0;
            if (o.gain < 1.0e-5f)
                continue;
            const float y = o.gain * static_cast<float> (saw (o.phase, o.step));
            left += y * o.left;
            right += y * o.right;
        }
        noiseGain += c * (noiseTarget - noiseGain);
        const float ng = noiseGain + hiss;
        left = left * tonal + ng * 1.732f * noise.bipolar();
        right = right * tonal + ng * 1.732f * noise.bipolar();
    }

    void setNotes (int mode, int key, int scale)
    {
        std::size_t used = 0;
        double power = 0.0;
        const auto add = [&] (double note, double cents, double level, double pan)
        {
            auto& o = oscs[used++];
            o.target = note + 0.01 * cents;
            const double a = (pan + 1.0) * 0.25 * dsp::kPi;
            o.leftTarget = static_cast<float> (std::cos (a));
            o.rightTarget = static_cast<float> (std::sin (a));
            o.gainTarget = static_cast<float> (level);
            power += level * level;
        };

        noiseTarget = mode == vocoderWhisper ? 1.0f : 0.0f;
        if (mode == vocoderChord)
        {
            const double root = key + (key >= 7 ? 36.0 : 48.0);
            const bool minorThird = scale == minorScale || scale == harmonicMinor || scale == minorPenta;
            const double third = scale == chromatic ? 7.0 : (minorThird ? 3.0 : 4.0); // cromática: só tônica e quinta
            add (root - 12.0, -3.0, 0.55, -0.1); add (root - 12.0, 3.0, 0.55, 0.1);
            add (root, -6.0, 0.8, -0.5);         add (root, 6.0, 0.8, 0.5);
            add (root + third, -5.0, 0.7, 0.6);  add (root + third, 6.0, 0.7, -0.4);
            add (root + 7.0, -6.0, 0.7, 0.3);    add (root + 7.0, 5.0, 0.7, -0.6);
            add (root + 12.0, -5.0, 0.7, -0.4);  add (root + 12.0, 6.0, 0.7, 0.6);
            add (root + 12.0 + third, -4.0, 0.5, 0.5); add (root + 12.0 + third, 5.0, 0.5, -0.5);
        }
        else if (mode == vocoderFollow)
        {
            const double note = lastHz > 0.0 ? 69.0 + 12.0 * std::log2 (lastHz / 440.0) : key + 48.0;
            add (note, 0.0, 1.0, 0.0);
            add (note, -8.0, 0.8, -0.7);         add (note, 8.0, 0.8, 0.7);
            add (note - 12.0, -3.0, 0.5, -0.2);  add (note - 12.0, 3.0, 0.5, 0.2);
            add (note + 12.0, -6.0, 0.4, 0.6);   add (note + 12.0, 6.0, 0.4, -0.6);
        }
        else if (mode == vocoderDrone)
        {
            const double root = key + (key >= 7 ? 24.0 : 36.0);
            add (root, 0.0, 1.0, 0.0);
            add (root, -7.0, 0.8, -0.6);         add (root, 7.0, 0.8, 0.6);
            add (root + 12.0, -5.0, 0.7, 0.6);   add (root + 12.0, 5.0, 0.7, -0.6);
            add (root + 24.0, -5.0, 0.35, -0.7); add (root + 24.0, 5.0, 0.35, 0.7);
        }
        // Soma das serras (energia 1/3 cada) com volume eficaz 1 em cada lado.
        const auto norm = static_cast<float> (power > 0.0 ? std::sqrt (6.0 / power) : 0.0);
        for (std::size_t i = 0; i < kOscs; ++i)
            oscs[i].gainTarget = i < used ? oscs[i].gainTarget * norm : 0.0f;
    }

    void snap()
    {
        for (auto* g : { &mix, &detail, &tone, &formant })
            g->snap();
        for (auto& o : oscs)
        {
            o.note = o.target;
            o.gain = o.gainTarget;
            o.left = o.leftTarget;
            o.right = o.rightTarget;
        }
        noiseGain = noiseTarget;
        dirty = true;
        update();
        for (std::size_t i = 0; i < inv.size(); ++i)
            inv[i] = invTarget[i];
        fresh = false;
    }

    void update()
    {
        for (auto& o : oscs)
        {
            if (o.gain < 1.0e-4f) // nota que estava calada já entra na altura certa
                o.note = o.target;
            o.note += followCoeff * (o.target - o.note);
            o.step = std::min (0.25, fx::midiToHz (o.note) / fs);
        }
        const double f = formant.next(), tn = tone.next();
        if (dirty || formant.moving() || f != lastFormant)
        {
            const double shift = std::pow (2.0, f / 12.0);
            for (std::size_t i = 0; i < centre.size(); ++i)
            {
                const double c = centre[i] * shift;
                setBand (synthesis, i, c);
                floorEnergy[i] = static_cast<float> (1.0 / c);
                // Bandas empurradas para fora do espectro se calam aos poucos.
                inRange[i] = static_cast<float> (std::clamp ((0.45 * fs - c) / (0.05 * fs), 0.0, 1.0));
            }
            lastFormant = f;
        }
        if (dirty || tone.moving() || tn != lastTone)
        {
            for (std::size_t i = 0; i < centre.size(); ++i)
            {
                const double x = 2.0 * static_cast<double> (i) / (kBands - 1) - 1.0;
                tilt[i] = static_cast<float> (dsp::dbToGain ((tn - 5.0) * 2.4 * x));
            }
            lastTone = tn;
        }
        dirty = false;
        for (std::size_t i = 0; i < inv.size(); ++i)
            invTarget[i] = 1.3f * tilt[i] * inRange[i] / std::sqrt (carrierEnergy[i] + floorEnergy[i]);
    }

    double fs = 48000.0, q = 3.0;
    std::array<double, static_cast<std::size_t> (kBands)> centre {};
    Bank analysis, synthesis;
    std::array<std::array<Row, 4>, 2> synthState {};
    Row envCoeff {}, env1 {}, env2 {}, carrierEnergy {}, floorEnergy {}, inRange {}, tilt {}, inv {}, invTarget {};
    std::array<Osc, kOscs> oscs;
    std::array<dsp::Biquad, 2> airHp;
    dsp::Biquad sHp, sLp;
    fx::Glide mix, detail, tone, formant;
    fx::LevelMatch match;
    fx::Random noise { 0x51f15e5u };
    float carrierCoeff = 0.0f, invCoeff = 0.0f, noiseGain = 0.0f, noiseTarget = 0.0f;
    double gainCoeff = 0.0, followCoeff = 0.0, voicedCoeff = 0.0, eHigh = 0.0, eLow = 0.0;
    double lastHz = 0.0, lastFormant = 0.0, lastTone = 5.0;
    int tick = 0;
    bool fresh = true, dirty = true;
};
} // namespace coro
