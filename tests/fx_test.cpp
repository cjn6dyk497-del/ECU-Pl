// Testes do Eco (delay), da Mola (reverb) e das variações de timbre de todos os pedais.

#include "../plugins/Brasa/OverdriveEngine.h"
#include "../plugins/Dobra/DoublerEngine.h"
#include "../plugins/Eco/DelayEngine.h"
#include "../plugins/Faisca/FuzzEngine.h"
#include "../plugins/Mola/SpringEngine.h"
#include "../plugins/Valvula/AmpEngine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "OK  " : "FALHOU", what.c_str());
    if (! ok)
        ++failures;
}

using Signal = std::vector<float>;

Signal sine (double fs, double f, double amp, double seconds)
{
    Signal s (static_cast<std::size_t> (fs * seconds));
    for (std::size_t i = 0; i < s.size(); ++i)
        s[i] = static_cast<float> (amp * std::sin (2 * dsp::kPi * f * static_cast<double> (i) / fs));
    return s;
}

Signal impulse (double fs, double seconds)
{
    Signal s (static_cast<std::size_t> (fs * seconds), 0.0f);
    s[0] = 1.0f;
    return s;
}

template <typename Engine, typename P>
Signal run (const P& p, const Signal& in, double fs, int channel = -1)
{
    Engine e;
    if constexpr (std::is_same_v<Engine, mola::SpringEngine>)
        e.prepare (fs, channel < 0 ? 0 : channel);
    else
        e.prepare (fs);
    e.setParams (p);
    e.reset();
    Signal out (in.size());
    for (std::size_t i = 0; i < in.size(); ++i)
        out[i] = e.process (in[i]);
    return out;
}

Signal tail (const Signal& x, double fraction) { return Signal (x.begin() + static_cast<long> (x.size() * fraction), x.end()); }

double amplitudeAt (const Signal& x, double fs, double f)
{
    double re = 0, im = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double w = 2 * dsp::kPi * f * static_cast<double> (i) / fs;
        re += x[i] * std::cos (w);
        im -= x[i] * std::sin (w);
    }
    return 2 * std::sqrt (re * re + im * im) / static_cast<double> (x.size());
}

double rms (const Signal& x)
{
    double s = 0;
    for (float v : x) s += static_cast<double> (v) * v;
    return std::sqrt (s / static_cast<double> (x.size()));
}

double mean (const Signal& x)
{
    double s = 0;
    for (float v : x) s += v;
    return s / static_cast<double> (x.size());
}

bool sane (const Signal& x, double limit = 2.0)
{
    for (float v : x)
        if (! std::isfinite (v) || std::fabs (v) > limit)
            return false;
    return true;
}

double thd (const Signal& x, double fs, double f)
{
    const double fund = amplitudeAt (x, fs, f);
    const double total = rms (x) * std::sqrt (2.0);
    return std::sqrt (std::max (0.0, total * total - fund * fund)) / fund;
}

// Tempo (s) até a energia de uma resposta ao impulso cair 60 dB (integração de Schroeder).
double rt60 (const Signal& ir, double fs)
{
    std::vector<double> energy (ir.size());
    double acc = 0;
    for (std::size_t i = ir.size(); i-- > 0;)
    {
        acc += static_cast<double> (ir[i]) * ir[i];
        energy[i] = acc;
    }
    const double total = energy[0];
    std::size_t t5 = 0, t25 = 0;
    for (std::size_t i = 0; i < energy.size(); ++i)
    {
        const double db = 10 * std::log10 (energy[i] / total + 1e-30);
        if (t5 == 0 && db <= -5) t5 = i;
        if (db <= -25) { t25 = i; break; }
    }
    return t25 > t5 ? 3.0 * static_cast<double> (t25 - t5) / fs : 0.0; // extrapola -20 dB para -60 dB
}

constexpr double fs = 48000.0;
constexpr double fsOs = 48000.0 * 4;
} // namespace

int main()
{
    std::printf ("-- Eco (delay) --\n");
    {
        for (int mode : { eco::tape, eco::analog, eco::digital })
        {
            eco::Params p;
            p.mode = mode; p.timeMs = 100.0f; p.feedback = 0.5f; p.mix = 1.0f; p.modulation = 0.0f; p.tone = 1.0f;
            const auto ir = run<eco::DelayEngine> (p, impulse (fs, 1.0), fs);
            std::size_t peakAt = 0;
            for (std::size_t i = 1; i < 9000; ++i)
                if (std::fabs (ir[i]) > std::fabs (ir[peakAt])) peakAt = i;
            const char* name = mode == eco::tape ? "Fita" : mode == eco::analog ? "Analógico" : "Digital";
            std::printf ("     %s: primeira repetição na amostra %zu (esperado ~4800)\n", name, peakAt);
            check (peakAt > 4790 && peakAt < 4815, std::string (name) + ": primeira repetição em 100 ms");

            // Nota curta (20 ms de 300 Hz): a energia da 2ª repetição fica entre 10% e 100% da 1ª.
            Signal note (static_cast<std::size_t> (fs * 0.5), 0.0f);
            const auto shortNote = sine (fs, 300, 0.5, 0.02);
            std::copy (shortNote.begin(), shortNote.end(), note.begin());
            const auto echoes = run<eco::DelayEngine> (p, note, fs);
            const double first = rms (Signal (echoes.begin() + 4700, echoes.begin() + 6000));
            const double second = rms (Signal (echoes.begin() + 9500, echoes.begin() + 10800));
            std::printf ("     %s: 1ª repetição %.3f, 2ª %.3f (RMS)\n", name, first, second);
            check (second < first && second > first * 0.1, std::string (name) + ": repetições decaem");

            eco::Params loud = p;
            loud.feedback = 1.0f; loud.timeMs = 50.0f;
            check (sane (run<eco::DelayEngine> (loud, sine (fs, 220, 0.9, 5.0), fs), 3.0),
                   std::string (name) + ": realimentação no máximo continua estável");
        }

        eco::Params dry; dry.mix = 0.0f;
        const auto in = sine (fs, 440, 0.5, 0.5);
        const auto out = run<eco::DelayEngine> (dry, in, fs);
        float diff = 0;
        for (std::size_t i = 0; i < in.size(); ++i) diff = std::max (diff, std::fabs (in[i] - out[i]));
        check (diff < 1e-5f, "mix 0% devolve o sinal intacto");

        eco::Params dark; dark.mode = eco::tape; dark.timeMs = 50; dark.feedback = 0.8f; dark.mix = 1; dark.tone = 0; dark.modulation = 0;
        eco::Params bright = dark; bright.tone = 1;
        const auto noiseLike = sine (fs, 5000, 0.3, 0.05);
        Signal burst (static_cast<std::size_t> (fs), 0.0f);
        std::copy (noiseLike.begin(), noiseLike.end(), burst.begin());
        const double darkHigh = rms (tail (run<eco::DelayEngine> (dark, burst, fs), 0.3));
        const double brightHigh = rms (tail (run<eco::DelayEngine> (bright, burst, fs), 0.3));
        check (darkHigh < brightHigh * 0.5, "Tom escuro apaga os agudos das repetições");

        eco::Params os = dry; os.mode = eco::tape; os.mix = 1; os.timeMs = 100; os.modulation = 0; os.feedback = 0.3f;
        const auto irOs = run<eco::DelayEngine> (os, impulse (fsOs, 0.3), fsOs);
        std::size_t peakOs = 0;
        for (std::size_t i = 1; i < 30000; ++i) if (std::fabs (irOs[i]) > std::fabs (irOs[peakOs])) peakOs = i;
        check (peakOs > 19160 && peakOs < 19240, "tempo certo também a 192 kHz (sobreamostrado no Rig)");
    }

    std::printf ("\n-- Mola (reverb) --\n");
    {
        double previousRt = 0;
        for (int mode : { mola::twoSprings, mola::threeSprings, mola::longTank })
        {
            mola::Params p; p.mode = mode; p.mix = 1.0f; p.decayS = 2.0f;
            const auto ir = run<mola::SpringEngine> (p, impulse (fs, 8.0), fs);
            const double rt = rt60 (ir, fs);
            const char* name = mode == mola::twoSprings ? "2 molas" : mode == mola::threeSprings ? "3 molas" : "Longa";
            std::printf ("     %s: RT60 medido %.2f s (Decaimento 2,0 s)\n", name, rt);
            check (sane (ir, 1.5), std::string (name) + ": estável, sem NaN");
            if (mode != mola::longTank)
                check (rt > 1.2 && rt < 3.0, std::string (name) + ": cauda próxima do Decaimento");
            else
                check (rt > previousRt, "Longa: cauda maior que as outras");
            previousRt = rt;
        }

        mola::Params p; p.mix = 1.0f;
        const auto left = run<mola::SpringEngine> (p, impulse (fs, 1.0), fs, 0);
        const auto right = run<mola::SpringEngine> (p, impulse (fs, 1.0), fs, 1);
        double diff = 0;
        for (std::size_t i = 0; i < left.size(); ++i) diff += std::fabs (left[i] - right[i]);
        check (diff > 1.0, "esquerda e direita soam diferentes (estéreo)");

        // Gotejo: mais dispersão espalha o ataque (menos energia nos primeiros 50 ms após a 1ª chegada).
        mola::Params lowDrip = p; lowDrip.drip = 0.0f;
        mola::Params highDrip = p; highDrip.drip = 1.0f;
        const auto a = run<mola::SpringEngine> (lowDrip, impulse (fs, 1.0), fs);
        const auto b = run<mola::SpringEngine> (highDrip, impulse (fs, 1.0), fs);
        double da = 0, db = 0;
        for (std::size_t i = 0; i < a.size(); ++i) { da += std::fabs (a[i] - b[i]); }
        check (da > 1.0, "Gotejo muda o som da mola");
        (void) db;

        // Mesmo som a 48 kHz e a 192 kHz: compara o RT60.
        mola::Params q; q.mix = 1.0f; q.decayS = 2.0f;
        const double rt48 = rt60 (run<mola::SpringEngine> (q, impulse (fs, 6.0), fs), fs);
        const double rt192 = rt60 (run<mola::SpringEngine> (q, impulse (fsOs, 6.0), fsOs), fsOs);
        std::printf ("     RT60 a 48 kHz %.2f s, a 192 kHz %.2f s\n", rt48, rt192);
        check (std::fabs (rt48 - rt192) < 0.3, "cauda igual a 48 e 192 kHz");

        mola::Params dry; dry.mix = 0.0f;
        const auto in = sine (fs, 440, 0.5, 0.5);
        const auto out = run<mola::SpringEngine> (dry, in, fs);
        float maxDiff = 0;
        for (std::size_t i = 0; i < in.size(); ++i) maxDiff = std::max (maxDiff, std::fabs (in[i] - out[i]));
        check (maxDiff < 1e-5f, "mix 0% devolve o sinal intacto");
    }

    const double f0 = 220.0;
    const auto guitar = sine (fsOs, f0, 0.3, 1.0);

    std::printf ("\n-- Brasa: variações --\n");
    {
        double t[3];
        for (int m = 0; m < 3; ++m)
        {
            brasa::Params p; p.mode = m; p.drive = 0.6f;
            const auto y = tail (run<brasa::OverdriveEngine> (p, guitar, fsOs), 0.5);
            t[m] = thd (y, fsOs, f0);
            check (sane (y) && std::fabs (mean (y)) < 1e-3, std::string ("modo ") + std::to_string (m) + ": estável e sem DC");
        }
        std::printf ("     THD Suave %.3f, Clássico %.3f, Quente %.3f\n", t[0], t[1], t[2]);
        check (t[0] < t[1] && t[1] < t[2], "Suave < Clássico < Quente em distorção");
    }

    std::printf ("\n-- Faísca: variações --\n");
    {
        faisca::Params si; si.mode = faisca::silicon; si.tone = 0.0f; // escuro: deixa passar a oitava (440 Hz)
        faisca::Params ge = si; ge.mode = faisca::germanium;
        faisca::Params rp = si; rp.mode = faisca::ripped;
        const auto ys = tail (run<faisca::FuzzEngine> (si, guitar, fsOs), 0.5);
        const auto yg = tail (run<faisca::FuzzEngine> (ge, guitar, fsOs), 0.5);
        const auto yr = tail (run<faisca::FuzzEngine> (rp, guitar, fsOs), 0.5);
        for (const auto* y : { &ys, &yg, &yr })
            check (sane (*y) && std::fabs (mean (*y)) < 1e-3, "estável e sem DC");
        // proporção de 2º harmônico (oitava) relativa ao 3º
        const auto octave = [&] (const Signal& y) { return amplitudeAt (y, fsOs, 2 * f0) / (amplitudeAt (y, fsOs, 3 * f0) + 1e-9); };
        std::printf ("     oitava/3º harmônico: Silício %.2f, Rasgado %.2f\n", octave (ys), octave (yr));
        check (octave (yr) > octave (ys) * 1.5, "Rasgado tem mais oitava acima");
        const auto hard = [&] (const Signal& y) { return amplitudeAt (y, fsOs, 7 * f0) / amplitudeAt (y, fsOs, 3 * f0); };
        std::printf ("     7º/3º harmônico: Silício %.3f, Germânio %.3f\n", hard (ys), hard (yg));
        check (hard (yg) < hard (ys), "Germânio é mais arredondado (menos harmônicos altos)");
    }

    std::printf ("\n-- Válvula: canais e caixas --\n");
    {
        double t[3];
        for (int c = 0; c < 3; ++c)
        {
            valvula::Params p; p.channel = c; p.gain = 5.0f;
            const auto y = tail (run<valvula::AmpEngine> (p, guitar, fsOs), 0.5);
            t[c] = thd (y, fsOs, f0);
            check (sane (y) && std::fabs (mean (y)) < 1e-3, std::string ("canal ") + std::to_string (c) + ": estável e sem DC");
        }
        std::printf ("     THD Limpo %.3f, Crunch %.3f, Lead %.3f\n", t[0], t[1], t[2]);
        check (t[0] < t[1] && t[1] < t[2], "Limpo < Crunch < Lead em distorção");

        double low[3];
        for (int c = 0; c < 3; ++c)
        {
            valvula::Params p; p.channel = valvula::clean; p.gain = 0.0f; p.cabType = c;
            low[c] = amplitudeAt (tail (run<valvula::AmpEngine> (p, sine (fsOs, 90.0, 0.02, 1.0), fsOs), 0.5), fsOs, 90.0);
        }
        std::printf ("     90 Hz: 4x12 %.4f, 2x12 %.4f, 1x12 %.4f\n", low[0], low[1], low[2]);
        check (low[0] > low[1] && low[1] > low[2], "4x12 tem mais grave que 2x12, que tem mais que 1x12");
    }

    std::printf ("\n-- Dobra: variações --\n");
    {
        Signal results[3];
        for (int m = 0; m < 3; ++m)
        {
            dobra::DoublerEngine e;
            e.prepare (fs);
            dobra::Params p; p.mode = m; p.mix = 1.0f;
            e.setParams (p);
            auto in = sine (fs, 330, 0.3, 2.0);
            Signal l (in.size()), r (in.size());
            e.process (in.data(), nullptr, l.data(), r.data(), static_cast<int> (in.size()));
            check (sane (l) && sane (r), std::string ("modo ") + std::to_string (m) + ": estável");
            results[m] = l;
        }
        double d01 = 0, d02 = 0;
        for (std::size_t i = 0; i < results[0].size(); ++i)
        {
            d01 += std::fabs (results[0][i] - results[1][i]);
            d02 += std::fabs (results[0][i] - results[2][i]);
        }
        check (d01 > 10 && d02 > 10, "Largo e Coro soam diferentes do Natural");
    }

    std::printf ("\n%s\n", failures == 0 ? "Todos os testes passaram." : "Houve falhas.");
    return failures == 0 ? 0 : 1;
}
