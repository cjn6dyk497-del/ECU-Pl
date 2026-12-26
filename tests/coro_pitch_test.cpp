// Testes do bloco de altura do Coro: Tune, Pitch, Harmony e Doubler.
// A voz é sintética (pulsos da glote + formantes), então a resposta certa é conhecida.

#include "../plugins/Coro/KeyFinder.h"
#include "../plugins/Coro/PitchBlock.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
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

std::string num (double v, int decimals = 1)
{
    char text[64];
    std::snprintf (text, sizeof text, "%.*f", decimals, v);
    return text;
}

using Signal = std::vector<float>;
struct Stereo { Signal l, r; };
using Curve = std::function<double (double)>; // Hz em função do tempo

double hz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }
double cents (double measured, double wanted) { return measured > 0 ? 1200.0 * std::log2 (measured / wanted) : 9999.0; }

struct Vowel { double f[3], q[3]; };
const Vowel ah { { 700, 1200, 2600 }, { 7, 9, 12 } };
const Vowel ee { { 300, 2300, 3000 }, { 5, 14, 14 } };
const Vowel oo { { 320, 800, 2300 }, { 5, 8, 12 } };

// Ganho de um formante (dsp::Biquad::peak de 24 dB), usado para gerar e para conferir.
constexpr double formantDb = 24.0;

struct Random
{
    unsigned state = 12345;
    float next()
    {
        state = state * 1664525u + 1013904223u;
        return static_cast<float> (static_cast<double> (state) / 2147483648.0 - 1.0);
    }
};

// rough > 0: ciclos irregulares em tempo e volume e um pouco de sopro, como numa voz real.
Signal voice (double fs, double seconds, const Curve& f0, const Vowel& v = ah, double amp = 0.25, double rough = 0.0,
              const std::function<double (double)>& alternate = {})
{
    Signal s (static_cast<std::size_t> (fs * seconds));
    dsp::Biquad formant[3];
    for (int i = 0; i < 3; ++i)
        formant[i].peak (fs, v.f[i], v.q[i], formantDb);
    double phase = 0.0, energy = 0.0, jitter = 0.0, shimmer = 1.0;
    bool odd = false;
    Random random;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const double f = f0 (static_cast<double> (i) / fs);
        phase += f * (1.0 + jitter) / fs;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            jitter = rough * 0.006 * random.next();
            shimmer = 1.0 + rough * 0.05 * random.next();
            // Um ciclo forte e longo, um fraco e curto: a voz "racha" por um instante.
            const double a = alternate ? alternate (static_cast<double> (i) / fs) : 0.0;
            odd = ! odd;
            jitter += odd ? 0.02 * a : -0.02 * a;
            shimmer *= odd ? 1.0 : 1.0 - 0.45 * a;
        }
        // Soma de harmônicos com queda de ~12 dB/oitava, sem rebatimento.
        const int top = static_cast<int> (std::min (10000.0, 0.45 * fs) / f);
        const double w = 2 * dsp::kPi * phase, c = 2 * std::cos (w);
        double a = 0.0, b = std::sin (w), x = 0.0;
        for (int k = 1; k <= top; ++k)
        {
            x += b / (k * (1.0 + 0.15 * k));
            const double next = c * b - a;
            a = b;
            b = next;
        }
        x = x * shimmer + rough * 0.05 * random.next();
        for (auto& p : formant)
            x = p.process (x);
        s[i] = static_cast<float> (x);
        energy += x * x;
    }
    const double g = amp / std::sqrt (energy / static_cast<double> (s.size()) + 1e-20);
    for (auto& x : s)
        x = static_cast<float> (x * g);
    return s;
}

Signal sine (double fs, double seconds, double f, double amp = 0.3)
{
    Signal s (static_cast<std::size_t> (fs * seconds));
    for (std::size_t i = 0; i < s.size(); ++i)
        s[i] = static_cast<float> (amp * std::sin (2 * dsp::kPi * f * static_cast<double> (i) / fs));
    return s;
}

Signal noise (double fs, double seconds, double amp)
{
    Random random;
    Signal s (static_cast<std::size_t> (fs * seconds));
    for (auto& x : s)
        x = static_cast<float> (amp) * random.next();
    return s;
}

struct Setup
{
    coro::Context context;
    coro::TuneParams tune;
    coro::PitchParams pitch;
    coro::HarmonyParams harmony;
    coro::DoublerParams doubler;
};

using Automation = std::function<void (Setup&, double)>;

Stereo run (Setup s, const Signal& l, const Signal& r, double fs, int block = 256, const Automation& change = {},
            const std::function<void (const coro::PitchBlock&, double)>& watch = {})
{
    coro::PitchBlock e;
    e.prepare (fs, block);
    e.setParams (s.context, s.tune, s.pitch, s.harmony, s.doubler);
    e.reset();
    Stereo out { l, r };
    for (std::size_t i = 0; i < l.size(); i += static_cast<std::size_t> (block))
    {
        const int n = static_cast<int> (std::min (static_cast<std::size_t> (block), l.size() - i));
        if (change)
        {
            change (s, static_cast<double> (i) / fs);
            e.setParams (s.context, s.tune, s.pitch, s.harmony, s.doubler);
        }
        e.process (out.l.data() + i, out.r.data() + i, n);
        if (watch)
            watch (e, static_cast<double> (i + static_cast<std::size_t> (n)) / fs);
    }
    return out;
}

Stereo run (const Setup& s, const Signal& in, double fs, int block = 256, const Automation& change = {})
{
    return run (s, in, in, fs, block, change);
}

int latencyOf (double fs)
{
    coro::PitchBlock e;
    e.prepare (fs, 256);
    return e.latencySamples();
}

double rms (const Signal& x, std::size_t from, std::size_t to)
{
    double s = 0;
    for (std::size_t i = from; i < to; ++i)
        s += static_cast<double> (x[i]) * x[i];
    return std::sqrt (s / static_cast<double> (to - from));
}
double rms (const Signal& x) { return rms (x, 0, x.size()); }
double toDb (double v) { return 20 * std::log10 (std::max (v, 1e-12)); }

double peak (const Signal& x)
{
    double p = 0;
    for (float v : x)
        p = std::isfinite (v) ? std::max (p, std::abs (static_cast<double> (v))) : 1e9;
    return p;
}

// Medidor de altura independente do motor: semelhança do trecho com ele mesmo um certo
// número de ciclos adiante, só em volta do valor esperado (+-1,5 semitom e as oitavas).
double measureHz (const Signal& x, double fs, double centre, double expected, double window = 0.06)
{
    const auto w = static_cast<int> (window * fs);
    const auto similarity = [&] (double lag)
    {
        const int whole = static_cast<int> (lag);
        const double t = lag - whole;
        const int start = static_cast<int> (centre * fs) - (w + whole) / 2;
        if (start < 0 || start + w + whole + 1 >= static_cast<int> (x.size()))
            return -1.0;
        double ab = 0, aa = 1e-12, bb = 1e-12;
        for (int i = 0; i < w; i += 2)
        {
            const double a = x[static_cast<std::size_t> (start + i)];
            const double b = (1 - t) * x[static_cast<std::size_t> (start + i + whole)] + t * x[static_cast<std::size_t> (start + i + whole + 1)];
            ab += a * b; aa += a * a; bb += b * b;
        }
        return ab / std::sqrt (aa * bb);
    };
    double bestF = 0, best = -1;
    for (double c = -150; c <= 150; c += 6)
    {
        const double f = expected * std::pow (2.0, c / 1200.0), s = similarity (fs / f);
        if (s > best) { best = s; bestF = f; }
    }
    // Refina medindo mais ciclos.
    const int cycles = std::max (1, static_cast<int> (0.03 * bestF));
    for (int k = 1; ; k = std::min (cycles, k * 2))
    {
        double local = -1, f0 = bestF;
        for (int j = -12; j <= 12; ++j)
        {
            const double f = f0 * std::pow (2.0, j * 0.6 / (k * 1200.0) * 1.0), s = similarity (k * fs / f);
            if (s > local) { local = s; bestF = f; }
        }
        if (k == cycles)
            break;
    }
    return best > 0.3 ? bestF : 0.0;
}

double amplitudeAt (const Signal& x, double fs, double f, std::size_t from, std::size_t to)
{
    double re = 0, im = 0, sum = 0;
    for (std::size_t i = from; i < to; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2 * dsp::kPi * static_cast<double> (i - from) / static_cast<double> (to - from));
        const double w = 2 * dsp::kPi * f * static_cast<double> (i) / fs;
        re += h * x[i] * std::cos (w);
        im -= h * x[i] * std::sin (w);
        sum += h;
    }
    return 2 * std::sqrt (re * re + im * im) / sum;
}

Signal difference (const Signal& a, const Signal& b)
{
    Signal d (a.size());
    for (std::size_t i = 0; i < d.size(); ++i)
        d[i] = a[i] - b[i];
    return d;
}

Signal delayed (const Signal& x, int samples)
{
    Signal d (x.size(), 0.0f);
    for (std::size_t i = static_cast<std::size_t> (samples); i < d.size(); ++i)
        d[i] = x[i - static_cast<std::size_t> (samples)];
    return d;
}

// ------------------------------------------------------------------------------

void testDry()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const int latency = latencyOf (fs);
        Setup s;
        const Signal l = voice (fs, 0.5, [] (double) { return 180.0; }), r = noise (fs, 0.5, 0.3);
        const auto out = run (s, l, r, fs);
        check (out.l == delayed (l, latency) && out.r == delayed (r, latency) && latency <= 0.035 * fs,
               "desligado: saída idêntica à entrada atrasada, " + num (fs / 1000) + " kHz, " + num (1000.0 * latency / fs) + " ms");
    }
}

void testDetector()
{
    // Altura informada em notas paradas, várias vogais e taxas.
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double worst = 0;
        int missing = 0, total = 0;
        for (const auto* v : { &ah, &ee, &oo })
            for (double f : { 70.0, 98.0, 147.0, 155.0, 220.0, 330.0, 523.0, 784.0, 980.0 })
            {
                const Signal x = voice (fs, 0.35, [f] (double) { return f; }, *v);
                run ({}, x, x, fs, 256, {}, [&] (const coro::PitchBlock& e, double t)
                {
                    if (t < 0.12) return;
                    ++total;
                    if (e.detectedHz() <= 0) ++missing;
                    else worst = std::max (worst, std::abs (cents (e.detectedHz(), f)));
                });
            }
        check (worst < 6 && missing == 0, "altura 70-980 Hz em 3 vogais, " + num (fs / 1000) + " kHz: pior erro " + num (worst, 2) + " cents, falhas " + num (missing, 0) + "/" + num (total, 0));
    }

    const double fs = 48000.0;
    double worst = 0;
    int missing = 0;
    for (double f : { 80.0, 200.0, 440.0, 900.0 })
    {
        const Signal x = sine (fs, 0.4, f);
        run ({}, x, x, fs, 256, {}, [&] (const coro::PitchBlock& e, double t)
        {
            if (t < 0.12) return;
            if (e.detectedHz() <= 0) ++missing;
            else worst = std::max (worst, std::abs (cents (e.detectedHz(), f)));
        });
    }
    check (worst < 6 && missing == 0, "senoides 80-900 Hz: pior erro " + num (worst, 2) + " cents");

    // Vibrato e glissando: a leitura acompanha o áudio que está saindo.
    const double lat = latencyOf (fs) / fs;
    const Curve vibrato = [] (double t) { return 220.0 * std::pow (2.0, 0.6 / 12.0 * std::sin (2 * dsp::kPi * 5.8 * t)); };
    const Curve slide = [] (double t) { return 110.0 * std::pow (2.0, std::clamp (t - 0.2, 0.0, 1.0) * 2.0); };
    const auto follow = [&] (const Curve& f, double seconds, bool pure, double limit, const char* name)
    {
        Signal x = voice (fs, seconds, f);
        double phase = 0;
        for (std::size_t i = 0; pure && i < x.size(); ++i)
        {
            phase += f (static_cast<double> (i) / fs) / fs;
            x[i] = static_cast<float> (0.3 * std::sin (2 * dsp::kPi * phase));
        }
        double sum = 0, top = 0;
        int n = 0, octaves = 0;
        run ({}, x, x, fs, 64, {}, [&] (const coro::PitchBlock& e, double t)
        {
            if (t < 0.15) return;
            const double c = std::abs (cents (e.detectedHz(), f (t - lat)));
            sum += c * c; top = std::max (top, c); ++n;
            octaves += c > 300 ? 1 : 0;
        });
        const double error = std::sqrt (sum / n);
        check (error < limit && octaves == 0, std::string (name) + ": erro médio " + num (error, 2) + " cents, máximo " + num (top) + ", saltos de oitava " + num (octaves, 0));
    };
    follow (vibrato, 1.0, false, 4, "vibrato de 60 cents a 5,8 Hz");
    follow (slide, 1.4, true, 3, "glissando de duas oitavas em 1 s, senoide");
    // Na voz, os próprios formantes sintéticos ressoam atrasados e desviam alguns cents.
    follow (slide, 1.4, false, 12, "glissando de duas oitavas em 1 s, voz");

    // Ciclos irregulares e sopro, com vibrato: nenhum salto de oitava.
    int jumps = 0, frames = 0;
    for (const auto* v : { &ah, &ee, &oo })
        for (double f : { 80.0, 130.0, 210.0, 350.0, 600.0, 850.0 })
        {
            const Signal x = voice (fs, 0.8, [f] (double t) { return f * std::pow (2.0, 0.3 / 12.0 * std::sin (2 * dsp::kPi * 5.5 * t)); }, *v, 0.25, 1.0);
            run ({}, x, x, fs, 128, {}, [&] (const coro::PitchBlock& e, double t)
            {
                if (t < 0.12) return;
                ++frames;
                jumps += std::abs (cents (e.detectedHz(), f)) > 200 ? 1 : 0;
            });
        }
    check (jumps * 200 < frames, "voz irregular com sopro, 80-850 Hz: " + num (100.0 * jumps / frames, 2) + " % do tempo na oitava errada");

    // Ciclos alternados (forte e longo, fraco e curto) por 50 a 100 ms: o som repete melhor
    // de dois em dois ciclos, mas a nota não caiu uma oitava.
    int fallen = 0, watched = 0;
    std::vector<double> needed;
    for (const auto* v : { &ah, &ee, &oo })
        for (double f : { 150.0, 220.0, 330.0, 440.0 })
            for (double length : { 0.05, 0.075, 0.1 })
            {
                const Signal x = voice (fs, 0.6, [f] (double) { return f; }, *v, 0.25, 0.3,
                                        [length] (double t) { return t > 0.3 && t < 0.3 + length ? 1.0 : 0.0; });
                run ({}, x, x, fs, 128, {}, [&] (const coro::PitchBlock& e, double t)
                {
                    if (t < 0.12) return;
                    ++watched;
                    fallen += e.detectedHz() <= 0 || std::abs (cents (e.detectedHz(), f)) > 200 ? 1 : 0;
                });
            }
    check (fallen * 40 < watched, "ciclos alternados por 50-100 ms: " + num (100.0 * fallen / watched, 2) + " % do tempo fora da nota");

    // Saltos de oitava cantados, em várias alturas e vogais: aceitos logo, e sem voltar atrás.
    for (const auto* v : { &ah, &ee, &oo })
        for (double low : { 110.0, 165.0, 220.0, 330.0 })
            for (bool rising : { true, false })
            {
                const double from = rising ? low : 2 * low, to = rising ? 2 * low : low;
                const Signal x = voice (fs, 0.8, [&] (double t) { return t < 0.4 ? from : to; }, *v, 0.25, 0.5);
                double wrong = 0.4;
                run ({}, x, x, fs, 64, {}, [&] (const coro::PitchBlock& e, double t)
                {
                    if (t - lat > 0.4 && t < 0.78 && std::abs (cents (e.detectedHz(), to)) > 60) wrong = t - lat;
                });
                needed.push_back (1000 * (wrong - 0.4));
            }
    std::sort (needed.begin(), needed.end());
    check (needed[12] < 35 && needed.back() < 100, "24 saltos reais de oitava: aceitos em " + num (needed[12]) + " ms (mediana), " + num (needed.back()) + " no pior caso");

    // Entrada da voz e saltos de oitava de verdade: em quanto tempo a leitura se acerta.
    const auto settle = [&] (double from, double to)
    {
        Signal x = voice (fs, 0.8, [&] (double t) { return t < 0.4 ? std::max (from, 1.0) : to; }, ah, 0.25, 0.5);
        if (from <= 0) std::fill (x.begin(), x.begin() + 19200, 0.0f);
        double lastWrong = 0.4;
        run ({}, x, x, fs, 32, {}, [&] (const coro::PitchBlock& e, double t)
        {
            if (t - lat > 0.4 && t < 0.78 && std::abs (cents (e.detectedHz(), to)) > 60) lastWrong = t - lat;
        });
        return 1000 * (lastWrong - 0.4);
    };
    const double onset = std::max (settle (0, 110), settle (0, 440)), up = settle (165, 330), down = settle (330, 165);
    check (onset < 20 && up < 30 && down < 50, "tempo para acertar a nota: entrada " + num (onset) + " ms, oitava acima " + num (up) + " ms, oitava abaixo " + num (down) + " ms");

    // Silêncio, chiado e respiração não têm altura.
    int voiced = 0, total = 0;
    const auto count = [&] (const coro::PitchBlock& e, double) { ++total; voiced += e.detectedHz() > 0 ? 1 : 0; };
    const Signal hiss = noise (fs, 3.0, 0.3);
    run ({}, hiss, hiss, fs, 128, {}, count);
    check (voiced * 100 < total, "ruído branco: " + num (100.0 * voiced / total, 2) + " % do tempo com altura falsa");
    voiced = total = 0;
    const Signal nothing (24000, 0.0f);
    run ({}, nothing, nothing, fs, 128, {}, count);
    check (voiced == 0, "silêncio: nenhuma altura");

    // Voz com ruído de sala 20 dB abaixo.
    Signal dirty = voice (fs, 1.0, [] (double) { return 165.0; });
    const Signal room = noise (fs, 1.0, 0.025 * std::sqrt (3.0));
    for (std::size_t i = 0; i < dirty.size(); ++i)
        dirty[i] += room[i];
    double top = 0;
    run ({}, dirty, dirty, fs, 128, {}, [&] (const coro::PitchBlock& e, double t) { if (t > 0.12) top = std::max (top, std::abs (cents (e.detectedHz(), 165.0))); });
    check (top < 20, "voz com ruído a -20 dB: pior erro " + num (top) + " cents");
}

void testPitch()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        double worst = 0, worstLevel = 0;
        std::string where;
        for (double f : { 98.0, 165.0, 330.0, 620.0 })
            for (float st : { -12.0f, -5.0f, 0.3f, 5.0f, 12.0f })
            {
                Setup s;
                s.pitch.on = true;
                s.pitch.semitones = st;
                const Signal x = voice (fs, 0.6, [f] (double) { return f; });
                const auto out = run (s, x, fs);
                const double wanted = f * std::pow (2.0, st / 12.0);
                const double c = std::abs (cents (measureHz (out.l, fs, 0.42, wanted), wanted));
                if (c > worst) { worst = c; where = num (f, 0) + " Hz " + num (st) + " st"; }
                const auto from = static_cast<std::size_t> (0.3 * fs);
                worstLevel = std::max (worstLevel, std::abs (toDb (rms (out.l, from, x.size()) / rms (x, from, x.size()))));
            }
        check (worst < 5, "Pitch -12 a +12 st, " + num (fs / 1000) + " kHz: pior erro " + num (worst, 2) + " cents (" + where + ")");
        check (worstLevel < 2.0, "  volume mantido: pior diferença " + num (worstLevel, 2) + " dB");
    }

    const double fs = 48000.0;
    double worst = 0, quietest = 0;
    for (double f : { 150.0, 440.0, 700.0 })
        for (float st : { -12.0f, -4.0f, 4.0f, 7.0f, 12.0f })
        {
            Setup s;
            s.pitch.on = true;
            s.pitch.semitones = st;
            const Signal x = sine (fs, 0.6, f);
            const auto out = run (s, x, fs);
            const double wanted = f * std::pow (2.0, st / 12.0);
            worst = std::max (worst, std::abs (cents (measureHz (out.l, fs, 0.42, wanted), wanted)));
            quietest = std::min (quietest, toDb (rms (out.l, 14400, x.size()) / rms (x)));
        }
    check (worst < 5 && quietest > -7, "senoides transpostas: pior erro " + num (worst, 2) + " cents, menor volume " + num (quietest) + " dB");
}

// Voz irregular levada a uma nota fixa: o quanto cada ciclo da saída repete o anterior
// (vozes roucas por marcas mal colocadas apareceriam aqui).
void testSmoothness()
{
    const double fs = 48000.0;
    double worst = -99;
    std::string where;
    for (double note : { 38.2, 45.1, 57.3, 64.1, 76.2 })
        for (float st : { -5.0f, 0.0f, 5.0f })
        {
            const Signal x = voice (fs, 0.9, [note] (double t) { return hz (note + 0.2 * std::sin (2 * dsp::kPi * 5.5 * t)); }, ah, 0.25, 0.5);
            Setup s;
            s.context.scale = coro::chromatic;
            s.tune.on = s.pitch.on = true;
            s.tune.speed = 100;
            s.tune.humanize = 0;
            s.pitch.semitones = st;
            const auto out = run (s, x, fs);
            const double lag = fs / hz (std::round (note) + st);
            const auto whole = static_cast<std::size_t> (lag);
            const double t = lag - static_cast<double> (whole);
            double change = 0, total = 0;
            for (std::size_t i = 14400; i + whole + 1 < out.l.size(); ++i)
            {
                const double b = (1 - t) * out.l[i + whole] + t * out.l[i + whole + 1];
                change += (out.l[i] - b) * (out.l[i] - b);
                total += out.l[i] * out.l[i] + b * b;
            }
            const double d = 10 * std::log10 (change / total);
            if (d > worst) { worst = d; where = num (note) + ", " + num (st, 0) + " st"; }
        }
    check (worst < -18, "ciclos regulares na saída: irregularidade " + num (worst) + " dB no pior caso (nota " + where + ")");
}

// Envelope dos harmônicos comparado ao trato vocal que gerou a voz (média removida).
double envelopeError (const Signal& x, double fs, double f, const Vowel& v, double stretch)
{
    std::vector<double> d;
    const auto from = static_cast<std::size_t> (0.3 * fs);
    for (int k = 1; k * f < 4000; ++k)
    {
        const double at = k * f / stretch; // onde esse ponto do envelope estava antes
        const Signal reference = [&]
        {
            // Resposta do trato na frequência "at", medida no próprio filtro.
            Signal p (4096, 0.0f);
            dsp::Biquad b[3];
            for (int i = 0; i < 3; ++i)
                b[i].peak (fs, v.f[i], v.q[i], formantDb);
            for (std::size_t i = 0; i < p.size(); ++i)
            {
                double y = i == 0 ? 1.0 : 0.0;
                for (auto& q : b)
                    y = q.process (y);
                p[i] = static_cast<float> (y);
            }
            return p;
        }();
        double re = 0, im = 0;
        for (std::size_t i = 0; i < reference.size(); ++i)
        {
            const double w = 2 * dsp::kPi * at * static_cast<double> (i) / fs;
            re += reference[i] * std::cos (w);
            im += reference[i] * std::sin (w);
        }
        const double h = at / 165.0; // queda da glote, contínua
        const double expected = toDb (std::sqrt (re * re + im * im) / (h * (1 + 0.15 * h)));
        d.push_back (toDb (amplitudeAt (x, fs, k * f, from, x.size())) - expected);
    }
    double mean = 0, var = 0;
    for (double e : d) mean += e / static_cast<double> (d.size());
    for (double e : d) var += (e - mean) * (e - mean) / static_cast<double> (d.size());
    return std::sqrt (var);
}

void testFormants()
{
    const double fs = 48000.0, f = 165.0;
    for (const auto* v : { &ah, &ee, &oo })
    {
        const Signal x = voice (fs, 0.8, [f] (double) { return f; }, *v);
        Setup s;
        s.pitch.on = true;
        s.pitch.semitones = 5;
        const double up = std::pow (2.0, 5.0 / 12.0);
        const auto shifted = run (s, x, fs);
        // Comparação: transposição por fita, que arrasta os formantes junto.
        const Signal tape = voice (fs, 0.8, [&] (double) { return f * up; }, { { v->f[0] * up, v->f[1] * up, v->f[2] * up }, { v->q[0], v->q[1], v->q[2] } });
        const double kept = envelopeError (shifted.l, fs, f * up, *v, 1.0), dragged = envelopeError (tape, fs, f * up, *v, 1.0);
        s.pitch.semitones = 0;
        s.pitch.formant = 4;
        const double g = std::pow (2.0, 4.0 / 12.0);
        const auto moved = run (s, x, fs);
        const double follows = envelopeError (moved.l, fs, f, *v, g), stays = envelopeError (moved.l, fs, f, *v, 1.0);
        const double tuning = std::abs (cents (measureHz (moved.l, fs, 0.6, f), f));
        const std::string name = v == &ah ? "a" : v == &ee ? "i" : "u";
        check (kept < 4.5 && kept < 0.6 * dragged, "formantes de \"" + name + "\" em +5 st: desvio " + num (kept) + " dB (fita: " + num (dragged) + " dB)");
        check (follows < 0.8 * stays && tuning < 5, "  formante +4 st sem mudar a nota: " + num (follows) + " dB do envelope deslocado, " + num (stays) + " do original, " + num (tuning, 2) + " cents");
    }
}

void testTune()
{
    const double fs = 48000.0, lat = latencyOf (fs) / fs;
    Setup s;
    s.tune.on = true;
    s.tune.speed = 100;
    s.tune.humanize = 0;

    // Escada desafinada em dó maior: cada nota vai para a mais próxima da escala.
    const double sung[5] = { 60.35, 62.3, 63.75, 65.4, 66.8 };
    const double right[5] = { 60, 62, 64, 65, 67 };
    const Curve steps = [&] (double t) { return hz (sung[std::min (4, static_cast<int> (t / 0.3))]); };
    const Signal x = voice (fs, 1.5, steps);
    const auto out = run (s, x, fs);
    double worst = 0, settle = 0;
    for (int i = 0; i < 5; ++i)
        worst = std::max (worst, std::abs (cents (measureHz (out.l, fs, 0.3 * i + 0.17 + lat, hz (right[i])), hz (right[i]))));
    check (worst < 5, "Tune 100: notas da escala, pior erro " + num (worst, 2) + " cents");

    // Glissando com speed 100 vira degraus: a altura-alvo só assume notas da escala.
    const Curve gliss = [] (double t) { return hz (57.0 + 12.0 * t); };
    const Signal g = voice (fs, 1.0, gliss);
    int off = 0, total = 0;
    run (s, g, g, fs, 32, {}, [&] (const coro::PitchBlock& e, double t)
    {
        if (t < 0.12 || e.targetHz() <= 0) return;
        const double n = 69 + 12 * std::log2 (e.targetHz() / 440.0), nearest = std::round (n);
        const int pc = static_cast<int> (nearest) % 12;
        const bool scale = pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
        ++total;
        off += std::abs (n - nearest) > 0.03 || ! scale ? 1 : 0;
    });
    check (off * 100 < 2 * total, "Tune 100 em glissando: degraus (" + num (100.0 * off / total) + " % do tempo fora das notas)");

    // Speed baixo chega devagar; amount 50 corrige metade; histerese segura o vibrato no limite.
    const Signal flat = voice (fs, 1.4, [] (double) { return hz (59.7); });
    const auto errorAt = [&] (const Setup& p, double t) { const auto o = run (p, flat, fs); return cents (measureHz (o.l, fs, t + lat, hz (60)), hz (60)); };
    Setup slow = s;
    slow.tune.speed = 15;
    const double early = errorAt (slow, 0.12), late = errorAt (slow, 1.3);
    check (early < -12 && std::abs (late) < 6, "Tune 15: " + num (early) + " cents no começo, " + num (late) + " depois de 1,3 s");
    Setup halfway = s;
    halfway.tune.amount = 50;
    settle = errorAt (halfway, 0.6);
    check (std::abs (settle + 15) < 4, "Tune amount 50: " + num (settle) + " cents (esperado -15)");

    const Signal edge = voice (fs, 1.2, [] (double t) { return hz (61.0 + 0.10 * std::sin (2 * dsp::kPi * 5 * t)); });
    double lowest = 1e9, highest = 0;
    run (s, edge, edge, fs, 64, {}, [&] (const coro::PitchBlock& e, double t)
    {
        if (t < 0.12 || e.targetHz() <= 0) return;
        lowest = std::min (lowest, e.targetHz());
        highest = std::max (highest, e.targetHz());
    });
    check (cents (highest, lowest) < 10, "histerese: vibrato entre duas notas não faz a correção pular");

    // Vibrato: robótico em 100/0, preservado em parte com humanize e speed moderado.
    const Curve vibrato = [] (double t) { return hz (62.0 + 0.4 * std::sin (2 * dsp::kPi * 5.5 * t)); };
    const Signal v = voice (fs, 1.2, vibrato);
    const auto depth = [&] (const Setup& p)
    {
        const auto o = run (p, v, fs);
        double lo = 1e9, hi = -1e9;
        for (double t = 0.4; t < 1.1; t += 0.015)
        {
            const double c = cents (measureHz (o.l, fs, t, hz (62), 0.02), hz (62));
            lo = std::min (lo, c); hi = std::max (hi, c);
        }
        return 0.5 * (hi - lo);
    };
    Setup natural = s;
    natural.tune.speed = 40;
    natural.tune.humanize = 50;
    const double robotic = depth (s), human = depth (natural);
    check (robotic < 8 && human > 20, "vibrato de 40 cents: sobra " + num (robotic) + " no robótico e " + num (human) + " no natural");

    // Tune e Pitch em série.
    Setup both = s;
    both.pitch.on = true;
    both.pitch.semitones = 3;
    const auto o = run (both, flat, fs);
    const double serial = cents (measureHz (o.l, fs, 0.8, hz (63)), hz (63));
    check (std::abs (serial) < 5, "Tune + Pitch de 3 st: " + num (serial, 2) + " cents");
}

void testHarmony()
{
    using namespace coro;
    const double fs = 48000.0;
    const auto single = [&] (int note, int interval, int scale, int key, double detune, bool tuned)
    {
        Setup s;
        s.context.key = key;
        s.context.scale = scale;
        s.harmony.on = true;
        s.harmony.voice[0] = interval;
        s.harmony.voice[1] = voiceOff;
        s.harmony.level = 0;
        s.harmony.humanize = 0;
        if (tuned) { s.tune.on = true; s.tune.speed = 100; s.tune.humanize = 0; }
        const Signal x = voice (fs, 0.5, [&] (double) { return hz (note + detune); });
        const auto with = run (s, x, fs);
        s.harmony.on = false;
        return difference (with.l, run (s, x, fs).l);
    };
    struct Case { int note, interval, scale, key, semitones; const char* name; };
    const Case cases[] = {
        { 60, thirdUp, majorScale, 0, 4, "dó maior, dó, 3ª acima = maior" }, { 62, thirdUp, majorScale, 0, 3, "dó maior, ré, 3ª acima = menor" },
        { 59, fifthUp, majorScale, 0, 6, "dó maior, si, 5ª diminuta" },      { 64, thirdDown, majorScale, 0, -4, "dó maior, mi, 3ª abaixo = maior" },
        { 57, thirdUp, minorScale, 9, 3, "lá menor, lá, 3ª acima = menor" }, { 64, thirdUp, harmonicMinor, 9, 4, "lá menor harmônica, mi, 3ª = maior" },
        { 67, sixthUp, majorScale, 7, 9, "sol maior, sol, 6ª maior" },       { 60, thirdUp, majorPenta, 0, 4, "pentatônica, dó, 3ª de verdade" },
        { 65, fourthUp, majorScale, 0, 6, "dó maior, fá, 4ª aumentada" },    { 60, octaveDown, chromatic, 0, -12, "cromática, 8ª abaixo" },
        { 60, sixthDown, majorScale, 0, -8, "dó maior, dó, 6ª abaixo" },     { 61, fifthUp, chromatic, 0, 7, "cromática, 5ª" } };
    double worst = 0;
    for (const auto& c : cases)
    {
        const double wanted = hz (c.note + c.semitones);
        const double error = std::abs (cents (measureHz (single (c.note, c.interval, c.scale, c.key, 0.0, false), fs, 0.36, wanted), wanted));
        worst = std::max (worst, error);
        if (error > 6)
            check (false, std::string (c.name) + ": " + num (error) + " cents");
    }
    check (worst <= 6, "12 intervalos no grau certo da escala: pior erro " + num (worst, 2) + " cents");

    // Voz 30 cents abaixo: sem Tune a harmonia acompanha a voz; com Tune sai afinada.
    const double loose = cents (measureHz (single (60, thirdUp, majorScale, 0, -0.3, false), fs, 0.36, hz (63.7)), hz (63.7));
    const double tight = cents (measureHz (single (60, thirdUp, majorScale, 0, -0.3, true), fs, 0.36, hz (64)), hz (64));
    check (std::abs (loose) < 6 && std::abs (tight) < 6, "harmonia segue a voz (" + num (loose) + ") ou a nota corrigida (" + num (tight) + " cents)");

    // Estéreo original preservado: L e R diferentes, a parte lateral (L-R) sai intacta.
    Setup s;
    s.harmony.on = true;
    s.harmony.spread = 0;
    const Signal a = voice (fs, 0.6, [] (double) { return 200.0; }), b = noise (fs, 0.6, 0.05);
    Signal l = a, r = a;
    for (std::size_t i = 0; i < a.size(); ++i) { l[i] += b[i]; r[i] -= b[i]; }
    const auto wide = run (s, l, r, fs);
    const Signal side = difference (wide.l, wide.r), wanted = difference (delayed (l, latencyOf (fs)), delayed (r, latencyOf (fs)));
    check (peak (difference (side, wanted)) < 1e-5, "harmonia só soma vozes: lateral do estéreo intacta");

    s.harmony.voice[2] = octaveDown;
    s.harmony.voice[3] = octaveUp;
    s.harmony.spread = 100;
    const auto four = run (s, a, fs);
    const double leftDb = toDb (rms (four.l, 14400, a.size())), rightDb = toDb (rms (four.r, 14400, a.size()));
    const double width = rms (difference (four.l, four.r), 14400, a.size()) / rms (four.l, 14400, a.size());
    check (std::abs (leftDb - rightDb) < 3 && width > 0.3, "quatro vozes abertas: lados " + num (leftDb) + " / " + num (rightDb) + " dB, abertura " + num (width, 2));
}

void testDoubler()
{
    const double fs = 48000.0;
    const Signal x = voice (fs, 3.0, [] (double) { return 196.0; });
    double levels[3] = {};
    for (int voices = 0; voices < 3; ++voices)
    {
        Setup s;
        s.doubler.on = true;
        s.doubler.voices = voices;
        s.doubler.level = 0;
        const auto with = run (s, x, fs);
        const Signal dry = delayed (x, latencyOf (fs));
        const Signal l = difference (with.l, dry), r = difference (with.r, dry);
        levels[voices] = toDb (std::sqrt (0.5 * (std::pow (rms (l, 14400, l.size()), 2) + std::pow (rms (r, 14400, r.size()), 2))) / rms (x));

        // Um pente parado tem harmônicos de nível fixo; aqui eles precisam se mover.
        double movement = 0;
        for (int k = 1; k <= 8; ++k)
        {
            double lo = 1e9, hi = -1e9;
            for (std::size_t from = 24000; from + 9600 < x.size(); from += 9600)
            {
                const double d = toDb (amplitudeAt (with.l, fs, 196.0 * k, from, from + 9600));
                lo = std::min (lo, d); hi = std::max (hi, d);
            }
            movement += (hi - lo) / 8;
        }
        double lr = 0;
        for (std::size_t i = 14400; i < l.size(); ++i)
            lr += static_cast<double> (l[i]) * r[i];
        const double correlation = lr / (rms (l, 14400, l.size()) * rms (r, 14400, r.size()) * static_cast<double> (l.size() - 14400));
        check (movement > 2 && correlation < 0.7, "Doubler " + std::to_string (2 << voices) + " vozes: " + num (levels[voices]) + " dB, harmônicos variam " + num (movement) + " dB, correlação L/R " + num (correlation, 2));
    }
    check (std::max ({ levels[0], levels[1], levels[2] }) - std::min ({ levels[0], levels[1], levels[2] }) < 3 && std::abs (levels[0]) < 2.5, "volume das dobras não depende do número de vozes");

    Setup s;
    s.doubler.on = true;
    s.doubler.detune = 0;
    s.doubler.timing = 0;
    s.doubler.width = 0;
    const auto narrow = run (s, x, fs);
    check (peak (difference (narrow.l, narrow.r)) < 1e-6, "width 0: dobras no centro");
    double lo = 1e9, hi = -1e9;
    for (std::size_t from = 24000; from + 9600 < x.size(); from += 4800)
    {
        const double d = toDb (amplitudeAt (narrow.l, fs, 196.0 * 6, from, from + 9600));
        lo = std::min (lo, d); hi = std::max (hi, d);
    }
    check (hi - lo > 1, "  com detune e timing 0 ainda há movimento (" + num (hi - lo) + " dB)");
}

void testUnvoiced()
{
    // Chiado passa pelo Pitch sem mudar de cor nem virar apito.
    const double fs = 48000.0;
    const Signal hiss = noise (fs, 1.5, 0.2);
    Setup s;
    s.pitch.on = true;
    s.pitch.semitones = 7;
    s.pitch.formant = 5;
    const auto out = run (s, hiss, fs);
    const Signal d = difference (out.l, delayed (hiss, latencyOf (fs)));
    const double error = toDb (rms (d, 9600, d.size()) / rms (hiss));
    check (error < -20, "consoantes sem altura passam intactas: diferença " + num (error) + " dB");

    // Voz - s - voz: o "s" no meio continua o mesmo, com o brilho.
    Signal word = voice (fs, 0.9, [] (double) { return 210.0; });
    const Signal ess = noise (fs, 0.9, 0.12);
    for (std::size_t i = 14400; i < 28800; ++i)
        word[i] = ess[i];
    const auto spoken = run (s, word, fs);
    const Signal dry = delayed (word, latencyOf (fs));
    const std::size_t from = 14400 + 1344 + 1500, to = 28800 + 1344 - 1500;
    const double middle = toDb (rms (difference (spoken.l, dry), from, to) / rms (dry, from, to));
    check (middle < -20, "\"s\" entre vogais: diferença " + num (middle) + " dB");
}

void testRobust()
{
    using namespace coro;
    const double fs = 48000.0;
    Setup all;
    all.tune.on = all.pitch.on = all.harmony.on = all.doubler.on = true;
    all.pitch.semitones = 12;
    all.pitch.formant = -12;
    all.pitch.mix = 70;
    all.harmony.voice[2] = octaveUp;
    all.harmony.voice[3] = octaveDown;
    all.harmony.formant = 6;
    all.doubler.voices = 2;
    all.doubler.timing = 50;

    // Polifonia, ruído, estalos, nível alto e valores inválidos.
    Signal chord (static_cast<std::size_t> (fs));
    Random random;
    for (std::size_t i = 0; i < chord.size(); ++i)
        for (double f : { 130.8, 164.8, 196.0, 246.9, 329.6 })
            chord[i] += static_cast<float> (0.12 * std::sin (2 * dsp::kPi * f * static_cast<double> (i) / fs) + 0.05 * std::sin (4 * dsp::kPi * f * static_cast<double> (i) / fs));
    const double chordPeak = peak (run (all, chord, fs).l), chordIn = peak (chord);
    check (chordPeak < 8 * chordIn, "acorde com tudo ligado: pico " + num (chordPeak / chordIn, 2) + "x a entrada (14 vozes)");
    Setup only;
    only.pitch.on = true;
    only.pitch.semitones = 5;
    const double shiftedChord = toDb (rms (run (only, chord, fs).l) / rms (chord));
    check (std::abs (shiftedChord) < 3, "acorde transposto não explode: " + num (shiftedChord) + " dB");

    Signal wild (static_cast<std::size_t> (fs * 0.6));
    for (std::size_t i = 0; i < wild.size(); ++i)
        wild[i] = i % 3001 == 0 ? 4.0f : (i / 4000) % 2 == 0 ? 2.0f * random.next() : i % 240 < 120 ? 1.0f : -1.0f;
    const double wildPeak = peak (run (all, wild, fs, 97).l);
    check (wildPeak < 60, "estalos, ruído forte e onda quadrada: pico " + num (wildPeak));
    Signal broken = voice (fs, 0.6, [] (double) { return 200.0; });
    broken[5000] = std::numeric_limits<float>::quiet_NaN();
    broken[5001] = std::numeric_limits<float>::infinity();
    check (peak (run (all, broken, fs).l) < 10, "entrada com NaN e infinito não contamina a saída");

    // Depois da voz, silêncio de verdade.
    Signal stop = voice (fs, 1.6, [] (double) { return 200.0; });
    std::fill (stop.begin() + 24000, stop.end(), 0.0f);
    const auto quiet = run (all, stop, fs);
    const double rest = toDb (rms (quiet.l, 55000, stop.size()));
    check (rest < -110, "silêncio depois da voz: " + num (rest) + " dBFS");

    // Mesmo resultado em qualquer tamanho de bloco.
    for (double rate : { 44100.0, 96000.0 })
    {
        const Signal x = voice (rate, 0.7, [] (double t) { return 180.0 + 120.0 * t; });
        const auto reference = run (all, x, rate, 512);
        bool same = true;
        for (int block : { 1, 7, 64, 333, 2048 })
        {
            const auto o = run (all, x, rate, block);
            same = same && o.l == reference.l && o.r == reference.r;
        }
        check (same, "blocos de 1 a 2048 amostras: resultado idêntico, " + num (rate / 1000) + " kHz");
    }
}

// Estalo = salto que o próprio som não tem: maior segunda diferença, comparada à da voz normal.
double roughness (const Signal& x, std::size_t from)
{
    double p = 0;
    for (std::size_t i = from + 2; i < x.size(); ++i)
        p = std::max (p, std::abs (static_cast<double> (x[i]) - 2.0 * x[i - 1] + x[i - 2]));
    return p;
}

void testClicks()
{
    using namespace coro;
    const double fs = 48000.0;
    // Senoide: qualquer descontinuidade aparece muito acima da curvatura natural.
    const Signal x = sine (fs, 2.0, 220.0, 0.3);
    const auto test = [&] (const char* name, const Setup& s, const Automation& change, double limit)
    {
        const double steady = std::max (roughness (run (s, x, fs, 64).l, 4800), roughness (x, 0));
        const auto o = run (s, x, fs, 64, change);
        const double moving = std::max (roughness (o.l, 4800), roughness (o.r, 4800));
        check (moving < limit * steady + 0.0005, std::string ("sem estalo: ") + name + " (" + num (moving / steady, 2) + "x o som parado)");
    };
    const auto toggle = [] (double t) { return static_cast<int> (t / 0.11) % 2 == 1; };
    Setup tune; tune.tune.on = true;
    test ("Tune liga/desliga", tune, [=] (Setup& s, double t) { s.tune.on = toggle (t); }, 1.6);
    Setup pitch; pitch.pitch.on = true; pitch.pitch.semitones = 4;
    test ("Pitch liga/desliga", pitch, [=] (Setup& s, double t) { s.pitch.on = toggle (t); }, 1.6);
    Setup harmony; harmony.harmony.on = true;
    test ("Harmony liga/desliga", harmony, [=] (Setup& s, double t) { s.harmony.on = toggle (t); }, 1.6);
    test ("troca de intervalo e nível", harmony, [=] (Setup& s, double t) { s.harmony.voice[0] = toggle (t) ? static_cast<int> (fifthDown) : static_cast<int> (thirdUp); s.harmony.level = toggle (t) ? -20.0f : -6.0f; }, 1.6);
    Setup doubler; doubler.doubler.on = true; doubler.doubler.voices = 1;
    test ("Doubler liga/desliga", doubler, [=] (Setup& s, double t) { s.doubler.on = toggle (t); }, 1.6);
    test ("Doubler 2/8 vozes, atraso e largura", doubler, [=] (Setup& s, double t) { s.doubler.voices = toggle (t) ? 2 : 0; s.doubler.timing = toggle (t) ? 50.0f : 0.0f; s.doubler.width = toggle (t) ? 0.0f : 100.0f; }, 1.8);
    pitch.pitch.semitones = 7;
    pitch.pitch.formant = 6;
    test ("tom, formante e mix automatizados", pitch, [=] (Setup& s, double t) { s.pitch.semitones = static_cast<float> (7 * std::sin (9 * t)); s.pitch.formant = static_cast<float> (6 * std::cos (7 * t)); s.pitch.mix = toggle (t) ? 40.0f : 100.0f; }, 1.8);
}

void testCost()
{
    using namespace coro;
    const auto cost = [] (const Setup& s, double fs)
    {
        const Signal x = voice (fs, 2.0, [] (double t) { return 200.0 + 100.0 * t; });
        const auto begin = std::chrono::steady_clock::now();
        run (s, x, fs, 128);
        return std::chrono::duration<double> (std::chrono::steady_clock::now() - begin).count() / 2.0;
    };
    Setup all;
    all.tune.on = all.pitch.on = all.harmony.on = all.doubler.on = true;
    all.pitch.semitones = 5;
    all.pitch.mix = 60;
    all.pitch.formant = 3;
    all.harmony.voice[2] = octaveDown;
    all.harmony.voice[3] = octaveUp;
    all.doubler.voices = 2;
    const double idle = cost ({}, 48000.0), full = cost (all, 48000.0), high = cost (all, 96000.0), top = cost (all, 192000.0);
    check (idle < 0.5 && full < 1.0, "custo: " + num (100 * idle, 2) + " % do tempo real desligado, " + num (100 * full, 2) + " % com 14 vozes, " + num (100 * high, 2) + " % em 96 kHz, " + num (100 * top, 2) + " % em 192 kHz");
}

// Nota de passagem, portamento e vibrato aberto não puxam o Tune para a nota vizinha.
void testNoteChoice()
{
    const double fs = 48000.0;
    Setup s;
    s.context.key = 1; // dó sustenido menor
    s.context.scale = coro::minorScale;
    s.tune.on = true;
    s.tune.speed = 100;
    s.tune.humanize = 0;
    const auto changes = [&] (const Curve& note, double seconds, double& wrong)
    {
        const Signal x = voice (fs, seconds, [&] (double t) { return hz (note (t)); });
        int count = 0, last = 0, bad = 0, total = 0;
        run (s, x, x, fs, 32, {}, [&] (const coro::PitchBlock& e, double t)
        {
            if (t < 0.12 || t > seconds - 0.05 || e.targetHz() <= 0) return;
            const int n = static_cast<int> (std::lround (69 + 12 * std::log2 (e.targetHz() / 440.0)));
            count += last != 0 && n != last ? 1 : 0;
            last = n;
            const double heard = t - latencyOf (fs) / fs;
            ++total;
            bad += n != (heard < 0.5 * seconds ? 51 : 56) ? 1 : 0;
        });
        wrong = 100.0 * bad / total;
        return count;
    };
    double wrong = 0;
    // Ré sustenido com vibrato de 80 cents para cada lado (mi está a 1 st), depois sol sustenido, ligados por 90 ms.
    const int moves = changes ([] (double t)
    {
        const double glide = std::clamp ((t - 0.555) / 0.090, 0.0, 1.0);
        return 51.0 + 5.0 * glide + 0.8 * std::sin (2 * dsp::kPi * 5.5 * t) * (t < 0.5 || t > 0.7 ? 1.0 : 0.0);
    }, 1.2, wrong);
    check (moves <= 3 && wrong < 6, "Tune 100: vibrato aberto e ligadura trocam de nota " + std::to_string (moves) + " vez(es), " + num (wrong) + " % do tempo na nota errada");
}

void testKeyFinder()
{
    const auto best = [] (const std::vector<double>& notes, double seconds)
    {
        coro::KeyFinder k;
        k.prepare (64.0 / 48000.0);
        k.start();
        for (const double n : notes)
        {
            for (int i = 0; i < static_cast<int> (seconds * 750); ++i)
                k.push (hz (n + 0.15 * std::sin (0.05 * i)));
            for (int i = 0; i < 60; ++i)
                k.push (0.0);
        }
        return k.guesses();
    };
    int right = 0;
    for (int k = 0; k < 12; ++k)
    {
        const auto a = best ({ 60.0 + k, 64.0 + k, 67.0 + k, 65.0 + k, 64.0 + k, 62.0 + k, 59.0 + k, 60.0 + k, 69.0 + k, 67.0 + k, 60.0 + k }, 0.6)[0];
        const auto b = best ({ 57.0 + k, 60.0 + k, 64.0 + k, 62.0 + k, 60.0 + k, 59.0 + k, 55.0 + k, 57.0 + k, 65.0 + k, 64.0 + k, 57.0 + k }, 0.6)[0];
        right += (a.key == k && a.scale == coro::majorScale ? 1 : 0) + (b.key == (9 + k) % 12 && b.scale == coro::minorScale ? 1 : 0);
    }
    check (right == 24, "Find key: " + std::to_string (right) + " de 24 tons certos");
    // Poucas notas (dó#, ré#, mi, fá#, sol#): o palpite precisa conter todas.
    const auto few = best ({ 56, 54, 52, 51, 49, 56, 54, 51, 52, 49 }, 0.6)[0];
    check (few.key == 1 && few.scale == coro::minorScale, "Find key: melodia de cinco notas dá dó# menor");
}
} // namespace

int main()
{
    testDry();
    testDetector();
    testPitch();
    testSmoothness();
    testFormants();
    testTune();
    testNoteChoice();
    testKeyFinder();
    testHarmony();
    testDoubler();
    testUnvoiced();
    testRobust();
    testClicks();
    testCost();
    std::printf (failures == 0 ? "\nTudo certo.\n" : "\n%d falha(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
