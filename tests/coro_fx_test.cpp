// Testes dos seis efeitos do Coro que vêm depois da afinação:
// Vocoder, Grit, Radio, Chop, Reverse e Halo.

// Os testes costumam ser compilados sem otimização; aqui isso levaria quase um minuto.
#if defined (__GNUC__) && ! defined (__clang__) && ! defined (__OPTIMIZE__) && ! defined (__SANITIZE_ADDRESS__)
#pragma GCC optimize ("O2")
#endif

#include "../plugins/Coro/VoiceFx.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <memory>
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

std::string num (double v, const char* format = "%.2f")
{
    char text[64];
    std::snprintf (text, sizeof (text), format, v);
    return text;
}

using Signal = std::vector<float>;
struct Stereo { Signal l, r; };

std::size_t at (double fs, double seconds) { return static_cast<std::size_t> (fs * seconds); }
double toDb (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

Signal sine (double fs, double f, double amp, double seconds)
{
    Signal s (at (fs, seconds));
    for (std::size_t i = 0; i < s.size(); ++i)
        s[i] = static_cast<float> (amp * std::sin (2 * dsp::kPi * f * static_cast<double> (i) / fs));
    return s;
}

// Tom contínuo para procurar estalos: entra aos poucos, para o próprio início não virar um.
Signal steady (double fs, double f, double amp, double seconds)
{
    auto s = sine (fs, f, amp, seconds);
    const std::size_t ramp = at (fs, 0.05);
    for (std::size_t i = 0; i < ramp; ++i)
        s[i] *= static_cast<float> (0.5 - 0.5 * std::cos (dsp::kPi * static_cast<double> (i) / static_cast<double> (ramp)));
    return s;
}

Signal white (double fs, double amp, double seconds, std::uint32_t seed = 77)
{
    coro::fx::Random random (seed);
    Signal s (at (fs, seconds));
    for (auto& v : s)
        v = static_cast<float> (amp) * random.bipolar();
    return s;
}

Signal slice (const Signal& x, std::size_t from, std::size_t to)
{
    return Signal (x.begin() + static_cast<std::ptrdiff_t> (from), x.begin() + static_cast<std::ptrdiff_t> (std::min (to, x.size())));
}

double rms (const Signal& x)
{
    double s = 0;
    for (float v : x) s += static_cast<double> (v) * v;
    return std::sqrt (s / static_cast<double> (std::max<std::size_t> (1, x.size())));
}

double peak (const Signal& x)
{
    double p = 0;
    for (float v : x) p = std::max (p, std::abs (static_cast<double> (v)));
    return p;
}

double mean (const Signal& x)
{
    double s = 0;
    for (float v : x) s += v;
    return s / static_cast<double> (x.size());
}

bool finite (const Stereo& x)
{
    for (const auto* c : { &x.l, &x.r })
        for (float v : *c)
            if (! std::isfinite (v)) return false;
    return true;
}

double amplitudeAt (const Signal& x, double fs, double f)
{
    // Giros sucessivos em vez de seno e cosseno a cada amostra.
    const double w = 2 * dsp::kPi * f / fs, h = 2 * dsp::kPi / static_cast<double> (x.size());
    const double cw = std::cos (w), sw = std::sin (w), ch = std::cos (h), sh = std::sin (h);
    double re = 0, im = 0, c = 1, s = 0, hc = 1, hs = 0;
    for (float v : x)
    {
        const double a = (1.0 - hc) * v;
        re += a * c;
        im -= a * s;
        double t = c * cw - s * sw;
        s = s * cw + c * sw;
        c = t;
        t = hc * ch - hs * sh;
        hs = hs * ch + hc * sh;
        hc = t;
    }
    return 2 * std::sqrt (re * re + im * im) / static_cast<double> (x.size());
}

// Volume de uma faixa estreita, somando raias (os filtros comuns vazam demais).
double narrow (const Signal& x, double fs, double centre, double halfWidth)
{
    const double step = fs / static_cast<double> (x.size());
    double sum = 0;
    for (double f = centre - halfWidth; f <= centre + halfWidth; f += step)
    {
        const double a = amplitudeAt (x, fs, f);
        sum += a * a;
    }
    return std::sqrt (sum);
}

Signal band (const Signal& x, double fs, double lo, double hi)
{
    dsp::Biquad a, b, c, d;
    a.highPass (fs, lo, 0.5412); b.highPass (fs, lo, 1.3066);
    c.lowPass (fs, hi, 0.5412);  d.lowPass (fs, hi, 1.3066);
    Signal y (x.size());
    for (std::size_t i = 0; i < x.size(); ++i)
        y[i] = static_cast<float> (d.process (c.process (b.process (a.process (x[i])))));
    return y;
}

double bandRms (const Signal& x, double fs, double lo, double hi) { return rms (band (x, fs, lo, hi)); }

// Voz de mentira: serra com três formantes, sílabas a 3 Hz e um chiado entre elas.
Signal voice (double fs, double f0, double seconds, double level = 0.15)
{
    dsp::Biquad f1, f2, f3, sHp;
    f1.peak (fs, 650, 4, 20); f2.peak (fs, 1500, 6, 16); f3.peak (fs, 2700, 7, 14);
    sHp.highPass (fs, 5000);
    coro::fx::Random random (5);
    Signal s (at (fs, seconds));
    double phase = 0;
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const double t = static_cast<double> (i) / fs, syllable = std::fmod (t * 3.0, 1.0);
        phase = std::fmod (phase + f0 / fs, 1.0);
        double x = 0;
        const double turn = 2 * std::cos (2 * dsp::kPi * phase);
        double previous = 0, current = std::sin (2 * dsp::kPi * phase);
        for (int h = 1; h <= 12; ++h) // sen (h x) por recorrência
        {
            x += current / (h * 1.5);
            const double next = turn * current - previous;
            previous = current;
            current = next;
        }
        const double open = syllable < 0.7 ? std::sin (dsp::kPi * syllable / 0.7) : 0.0;
        const double hiss = syllable > 0.75 && syllable < 0.95 ? 0.4 : 0.0;
        s[i] = static_cast<float> (f3.process (f2.process (f1.process (0.25 * open * x))) + sHp.process (hiss * random.bipolar()));
    }
    const double g = level / rms (s);
    for (auto& v : s) v = static_cast<float> (v * g);
    return s;
}

struct Options
{
    double fs = 48000.0;
    int block = 256;
    coro::Context context;
};

// Roda o motor em blocos, avançando o ppq como um DAW. "change" pode mexer nos parâmetros no meio.
template <typename Engine, typename P>
Stereo run (P p, const Signal& inL, const Signal& inR, const Options& o, const std::function<void (P&, coro::Context&, double)>& change = {})
{
    auto engine = std::make_unique<Engine>();
    engine->prepare (o.fs, o.block);
    engine->reset();
    Stereo out { inL, inR };
    for (std::size_t i = 0; i < inL.size();)
    {
        const std::size_t n = std::min (static_cast<std::size_t> (o.block), inL.size() - i);
        auto context = o.context;
        const double t = static_cast<double> (i) / o.fs;
        context.ppq += t * context.bpm / 60.0;
        if (change)
            change (p, context, t);
        engine->setParams (context, p);
        engine->process (out.l.data() + i, out.r.data() + i, static_cast<int> (n));
        i += n;
    }
    return out;
}

template <typename Engine, typename P>
Stereo run (const P& p, const Signal& in, const Options& o = {}) { return run<Engine, P> (p, in, in, o); }

double maxDiff (const Stereo& a, const Stereo& b)
{
    double d = 0;
    for (std::size_t i = 0; i < a.l.size(); ++i)
        d = std::max ({ d, std::abs (static_cast<double> (a.l[i]) - b.l[i]), std::abs (static_cast<double> (a.r[i]) - b.r[i]) });
    return d;
}

// Um estalo espalha energia nos agudos: compara o pico acima de 9 kHz logo depois da
// mudança com o que já havia antes dela e bem depois. Resultado em dB (0 = nada novo).
double clickDb (const Signal& x, double fs, double when)
{
    const auto h = band (x, fs, 9000, 20000);
    const double usual = std::max (peak (slice (h, at (fs, when - 0.4), at (fs, when - 0.01))), peak (slice (h, at (fs, when + 0.5), at (fs, when + 0.9))));
    return toDb (peak (slice (h, at (fs, when - 0.002), at (fs, when + 0.25))) / std::max (usual, 2.0e-4)); // piso de -74 dBFS
}

// ---------------------------------------------------------------------------

template <typename Engine, typename P>
void common (const std::string& name, P p, const std::vector<std::pair<std::string, std::function<void (P&)>>>& extremes, bool hasMix)
{
    const auto in = voice (48000, 180, 1.2), in2 = voice (48000, 180, 1.2, 0.1);
    Options o;
    o.context.playing = true;
    o.context.ppq = 0.37;
    o.context.bpm = 128;
    o.context.detectedHz = 180;

    o.block = 1;
    const auto one = run<Engine, P> (p, in, in2, o);
    double diff = 0;
    for (int b : { 37, 512, 4096 })
    {
        o.block = b;
        diff = std::max (diff, maxDiff (one, run<Engine, P> (p, in, in2, o)));
    }
    check (diff < 1.0e-5, name + ": igual com blocos de 1, 37, 512 e 4096 (diferença " + num (diff, "%.1e") + ")");

    if constexpr (! std::is_same_v<P, coro::ChopParams>)
        if (hasMix)
        {
            auto dry = p;
            dry.mix = 0;
            check (maxDiff (run<Engine, P> (dry, in, in2, o), { in, in2 }) == 0.0, name + ": mix 0 devolve a entrada intacta");
        }

    // Mesmo volume em todas as taxas.
    std::string levels;
    double low = 1e9, high = -1e9;
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        o.fs = fs;
        o.block = 480;
        const auto v = voice (fs, 180, 0.67);
        const auto out = run<Engine, P> (p, v, v, o);
        const double g = toDb (rms (out.l) / rms (v));
        low = std::min (low, g);
        high = std::max (high, g);
        levels += num (g, " %.1f");
        if (! finite (out)) low = -1e9;
    }
    check (high - low < 1.5, name + ": volume parecido em 44.1/48/96/192 kHz (dB:" + levels + ")");

    // Extremos: entrada forte, NaN no meio, troca de parâmetros a cada bloco.
    o.fs = 44100;
    o.block = 333;
    auto loud = white (o.fs, 1.0, 2.0);
    for (std::size_t i = 0; i < loud.size(); ++i)
        if (i % 20000 > 14000) loud[i] = 0.0f;
    loud[50000] = std::numeric_limits<float>::quiet_NaN();
    loud[50001] = std::numeric_limits<float>::infinity();
    double worst = 0;
    bool ok = true;
    for (const auto& e : extremes)
    {
        auto q = p;
        e.second (q);
        auto out = run<Engine, P> (q, loud, loud, o);
        // Só o caminho seco pode deixar passar a amostra inválida, e só nela.
        out.l[50000] = out.r[50000] = out.l[50001] = out.r[50001] = 0.0f;
        const double pk = std::max (peak (out.l), peak (out.r));
        if (! finite (out) || pk > 12.0)
        {
            ok = false;
            std::printf ("        extremo: %s -> pico %.2f\n", e.first.c_str(), pk);
        }
        worst = std::max (worst, pk);
    }
    check (ok, name + ": estável nos extremos, com ruído a 0 dBFS e amostra inválida (maior pico " + num (worst) + ")");
}

template <typename Engine, typename P>
void clicks (const std::string& name, const P& p, const std::vector<std::pair<std::string, std::function<void (P&, coro::Context&)>>>& changes, const Signal& in, Options o, double limit = 6.0)
{
    double worst = -200;
    std::string which;
    for (const auto& c : changes)
    {
        const auto out = run<Engine, P> (p, in, in, o, [&] (P& q, coro::Context& context, double t) { if (t >= 1.0) c.second (q, context); });
        const double d = std::max (clickDb (out.l, o.fs, 1.0), clickDb (out.r, o.fs, 1.0));
        if (d > limit) std::printf ("        estalo: %s %.1f dB\n", c.first.c_str(), d);
        if (d > worst) { worst = d; which = c.first; }
    }
    check (worst <= limit, name + ": sem estalos ao mudar parâmetros (pior: " + which + ", " + num (worst, "%.1f") + " dB)");
}

// ---------------------------------------------------------------------------

void testVocoder()
{
    using namespace coro;
    const double fs = 48000;
    Options o;
    VocoderParams p;
    p.detail = 0;

    // Um tom fixo em cada banda: aparecem as notas do acorde e não as outras.
    Signal flat (at (fs, 3.0), 0.0f);
    for (double f = 130; f < 11000; f *= 1.41)
    {
        const auto s = sine (fs, f, 0.04, 3.0);
        for (std::size_t i = 0; i < flat.size(); ++i) flat[i] += s[i];
    }
    const auto noise = white (fs, 0.4, 3.0);
    struct Case { int key, scale; std::vector<int> notes; const char* name; };
    for (const auto& c : { Case { 0, majorScale, { 48, 52, 55, 60 }, "C maior" }, Case { 9, minorScale, { 45, 48, 52, 57 }, "A menor" }, Case { 5, chromatic, { 53, 60, 65 }, "F cromática (tônica e quinta)" } })
    {
        o.context.key = c.key;
        o.context.scale = c.scale;
        const auto out = slice (run<Vocoder> (p, flat, o).l, at (fs, 1), at (fs, 3));
        double weakest = 1e9, strongestOther = 0;
        for (int note = 44; note <= 66; ++note)
        {
            // Pequena janela em torno da nota: as serras são levemente desafinadas.
            double a = 0;
            for (double cents = -8; cents <= 8; cents += 2) a = std::max (a, amplitudeAt (out, fs, fx::midiToHz (note + cents * 0.01)));
            bool wanted = false, partial = false; // partial: mesma nota em outra oitava, também toca
            for (int root : c.notes)
            {
                wanted |= root == note;
                partial |= (note - root) % 12 == 0;
            }
            for (int base = c.key + 24; base < note; base += 12) // harmônicos do grave também podem soar
                for (int step : { 0, 7, 12, 19, 28 }) partial |= base + step == note;
            if (wanted) weakest = std::min (weakest, a);
            else if (! partial) strongestOther = std::max (strongestOther, a);
        }
        check (toDb (weakest / strongestOther) > 12, std::string ("Vocoder: acorde de ") + c.name + ", nota mais fraca " + num (toDb (weakest / strongestOther), "%.1f") + " dB acima das de fora");
    }

    // Segue a voz e segura a nota quando a altura some.
    o.context = {};
    p.mode = vocoderFollow;
    const auto follow = run<Vocoder, VocoderParams> (p, noise, noise, o, [] (VocoderParams&, Context& c, double t) { c.detectedHz = t < 1.0 ? 200.0 : (t < 2.0 ? 300.0 : 0.0); });
    const auto partAt = [&] (double t, double f) { return amplitudeAt (slice (follow.l, at (fs, t), at (fs, t + 0.7)), fs, f); };
    check (partAt (0.25, 200) > 4 * partAt (0.25, 300) && partAt (1.25, 300) > 4 * partAt (1.25, 200), "Vocoder: Follow vai de 200 a 300 Hz com a voz");
    check (partAt (2.25, 300) > 4 * partAt (2.25, 200), "Vocoder: Follow segura a última nota sem altura detectada");
    p.mode = vocoderDrone;
    o.context.key = 2;
    const auto drone = slice (run<Vocoder> (p, noise, o).l, at (fs, 1), at (fs, 3));
    check (amplitudeAt (drone, fs, fx::midiToHz (38)) > 5 * amplitudeAt (drone, fs, fx::midiToHz (41)), "Vocoder: Drone na tônica grave (D2)");
    o.context = {};

    // Envelope da voz: abre e fecha com as sílabas; silêncio continua silêncio.
    p = {};
    const auto v = voice (fs, 150, 4.0);
    for (int mode = 0; mode < 4; ++mode)
    {
        p.mode = mode;
        o.context.detectedHz = 150;
        const auto out = run<Vocoder> (p, v, o);
        double xy = 0, xx = 0, yy = 0, mx = 0, my = 0;
        std::vector<double> ex, ey;
        for (std::size_t i = at (fs, 0.5); i + 480 < v.size(); i += 480)
        {
            ex.push_back (rms (slice (v, i, i + 480)));
            ey.push_back (rms (slice (out.l, i, i + 480)));
            mx += ex.back(); my += ey.back();
        }
        mx /= static_cast<double> (ex.size()); my /= static_cast<double> (ey.size());
        for (std::size_t i = 0; i < ex.size(); ++i)
        {
            xy += (ex[i] - mx) * (ey[i] - my); xx += (ex[i] - mx) * (ex[i] - mx); yy += (ey[i] - my) * (ey[i] - my);
        }
        const double level = toDb (rms (out.l) / rms (v)), similar = xy / std::sqrt (xx * yy);
        static const char* names[] = { "Chord", "Follow", "Drone", "Whisper" };
        check (std::abs (level) < 2.0 && similar > 0.75, std::string ("Vocoder ") + names[mode] + ": volume " + num (level, "%+.1f") + " dB, envelope " + num (similar) + " de semelhança");
    }

    // Formantes da voz continuam na saída, e o controle Formant as desloca.
    p = {};
    p.detail = 0;
    const auto tone = band (white (fs, 0.5, 2.0), fs, 900, 1100);
    const auto centroid = [&] (float st)
    {
        p.formant = st;
        const auto out = slice (run<Vocoder> (p, tone, o).l, at (fs, 0.5), at (fs, 2));
        double best = 0, where = 0;
        for (double f = 300; f < 4000; f *= 1.12)
            if (const double e = bandRms (out, fs, f / 1.1, f * 1.1); e > best) { best = e; where = f; }
        return where;
    };
    const double down = centroid (-12), centre = centroid (0), up = centroid (12);
    check (std::abs (centre / 1000 - 1) < 0.2 && std::abs (down / 500 - 1) < 0.2 && std::abs (up / 2000 - 1) < 0.2, "Vocoder: formante em 1 kHz vai para " + num (down, "%.0f") + " / " + num (centre, "%.0f") + " / " + num (up, "%.0f") + " Hz com -12/0/+12");

    // Consoantes: com Detail, o "s" passa como ruído.
    p = {};
    const auto ess = band (white (fs, 0.4, 1.5), fs, 5000, 12000);
    p.detail = 100;
    const double withDetail = bandRms (run<Vocoder> (p, ess, o).l, fs, 5000, 12000);
    p.detail = 0;
    const auto plain = run<Vocoder> (p, ess, o);
    check (std::abs (toDb (withDetail / rms (ess))) < 3, "Vocoder: chiado do \"s\" sai com " + num (toDb (withDetail / rms (ess)), "%+.1f") + " dB no Detail 100");
    p.detail = 100;
    const auto mixed = run<Vocoder> (p, ess, o).l;
    const auto likeness = [&] (const Signal& y)
    {
        double xy = 0, xx = 0, yy = 0;
        for (std::size_t i = at (fs, 0.3); i < y.size(); ++i) { xy += static_cast<double> (ess[i]) * y[i]; xx += static_cast<double> (ess[i]) * ess[i]; yy += static_cast<double> (y[i]) * y[i]; }
        return std::abs (xy) / std::sqrt (xx * yy);
    };
    check (likeness (mixed) > 0.45 && likeness (plain.l) < 0.2, "Vocoder: Detail traz a consoante original (" + num (likeness (plain.l)) + " -> " + num (likeness (mixed)) + ")");

    p = {};
    const auto wide = run<Vocoder> (p, v, o);
    Signal side (v.size()), mid (v.size());
    for (std::size_t i = 0; i < v.size(); ++i) { side[i] = 0.5f * (wide.l[i] - wide.r[i]); mid[i] = 0.5f * (wide.l[i] + wide.r[i]); }
    const double width = toDb (rms (side) / rms (mid));
    check (width > -20 && width < -3, "Vocoder: leve largura estéreo (lados " + num (width, "%.1f") + " dB)");

    common<Vocoder, VocoderParams> ("Vocoder", p, { { "acorde +12", [] (VocoderParams& q) { q.formant = 12; q.tone = 10; q.detail = 100; } },
                                                    { "sussurro -12", [] (VocoderParams& q) { q.mode = vocoderWhisper; q.formant = -12; q.tone = 0; } },
                                                    { "drone", [] (VocoderParams& q) { q.mode = vocoderDrone; q.detail = 0; } } }, true);
    clicks<Vocoder, VocoderParams> ("Vocoder", p, { { "modo", [] (VocoderParams& q, Context&) { q.mode = vocoderFollow; } },
                                                    { "tom", [] (VocoderParams&, Context& c) { c.key = 5; c.scale = minorScale; } },
                                                    { "formant", [] (VocoderParams& q, Context&) { q.formant = -9; } },
                                                    { "tone", [] (VocoderParams& q, Context&) { q.tone = 1; } },
                                                    { "mix", [] (VocoderParams& q, Context&) { q.mix = 0; } } }, steady (fs, 220, 0.3, 2.0), {});
}

void testGrit()
{
    using namespace coro;
    const double fs = 48000;
    const auto v = voice (fs, 170, 3.0);
    const auto s = sine (fs, 200, 0.25, 1.5);
    static const char* names[] = { "Tube", "Tape", "Fuzz", "Crush" };
    for (int mode = 0; mode < 4; ++mode)
    {
        GritParams p;
        p.mode = mode;
        p.mix = 100;
        double low = 1e9, high = -1e9, dc = 0;
        std::vector<double> dirt;
        for (float d : { 0.0f, 3.0f, 6.0f, 10.0f })
        {
            p.drive = d;
            const double g = toDb (rms (run<Grit> (p, v).l) / rms (v));
            low = std::min (low, g);
            high = std::max (high, g);
            const auto y = slice (run<Grit> (p, s).l, at (fs, 0.5), at (fs, 1.5));
            dc = std::max (dc, std::abs (mean (y)));
            const double f = amplitudeAt (y, fs, 200), total = rms (y) * std::sqrt (2.0);
            dirt.push_back (100 * std::sqrt (std::max (0.0, total * total - f * f)) / f);
        }
        check (low > -1.5 && high < 1.5, std::string ("Grit ") + names[mode] + ": volume de " + num (low, "%+.1f") + " a " + num (high, "%+.1f") + " dB em todo o Drive");
        check (dirt[0] < dirt[1] && dirt[1] < dirt[2] && dirt[2] < dirt[3], std::string ("Grit ") + names[mode] + ": distorção cresce " + num (dirt[0], "%.1f") + " / " + num (dirt[1], "%.1f") + " / " + num (dirt[2], "%.1f") + " / " + num (dirt[3], "%.1f") + " %");
        check (dc < 5e-4, std::string ("Grit ") + names[mode] + ": sem DC (" + num (dc, "%.1e") + ")");
        check (peak (run<Grit> (p, Signal (24000, 0.0f)).l) < 1e-6, std::string ("Grit ") + names[mode] + ": silêncio continua silêncio");
    }

    // Alinhamento: limpo e processado somam sem cancelar os agudos.
    for (int mode : { static_cast<int> (gritTube), static_cast<int> (gritTape) })
    {
        GritParams p;
        p.mode = mode;
        p.drive = 0;
        p.mix = 50;
        double worst = 0;
        for (double f : { 1000.0, 4000.0, 8000.0 })
        {
            const auto x = sine (fs, f, 0.02, 0.5);
            const double half = toDb (rms (slice (run<Grit> (p, x).l, 12000, 24000)) / rms (x));
            worst = std::min (worst, half);
        }
        check (worst > -0.5, std::string ("Grit ") + names[mode] + ": seco e molhado alinhados, soma perde no máximo " + num (-worst) + " dB até 8 kHz");
    }

    // Aliasing: tom de 3,1 kHz; mede o que aparece fora dos harmônicos.
    GritParams p;
    p.mode = gritTube;
    p.mix = 100;
    p.drive = 6;
    const auto x = slice (run<Grit> (p, sine (fs, 3100, 0.25, 1.5)).l, at (fs, 0.5), at (fs, 1.5));
    double alias = 0;
    for (int h = 8; h <= 24; ++h)
    {
        const double f = std::abs (3100.0 * h - fs * std::round (3100.0 * h / fs));
        alias = std::max (alias, amplitudeAt (x, fs, f));
    }
    check (toDb (alias / amplitudeAt (x, fs, 3100)) < -40, "Grit Tube: aliasing " + num (toDb (alias / amplitudeAt (x, fs, 3100)), "%.1f") + " dB (3,1 kHz, Drive 6)");

    p = {};
    common<Grit, GritParams> ("Grit", p, { { "tube", [] (GritParams& q) { q.drive = 10; q.tone = 10; q.mix = 100; } }, { "tape", [] (GritParams& q) { q.mode = gritTape; q.drive = 10; q.mix = 100; } },
                                           { "fuzz", [] (GritParams& q) { q.mode = gritFuzz; q.drive = 10; q.tone = 10; q.mix = 100; } }, { "crush", [] (GritParams& q) { q.mode = gritCrush; q.drive = 10; q.mix = 100; } } }, true);
    clicks<Grit, GritParams> ("Grit", p, { { "modo", [] (GritParams& q, Context&) { q.mode = gritTape; } }, { "modo fuzz", [] (GritParams& q, Context&) { q.mode = gritFuzz; } },
                                           { "drive", [] (GritParams& q, Context&) { q.drive = 10; } }, { "tone", [] (GritParams& q, Context&) { q.tone = 0; } }, { "mix", [] (GritParams& q, Context&) { q.mix = 100; } } }, steady (fs, 220, 0.3, 2.0), {});
}

void testRadio()
{
    using namespace coro;
    const double fs = 48000;
    static const char* names[] = { "Phone", "AM", "Megaphone", "Vinyl" };
    const auto noise = white (fs, 0.05, 1.0);
    const auto v = voice (fs, 170, 3.0);
    for (int mode = 0; mode < 4; ++mode)
    {
        RadioParams p;
        p.mode = mode;
        p.noise = 0;
        const auto shape = [&] (double lo, double hi, float amount)
        {
            p.amount = amount;
            const auto y = run<Radio> (p, noise).l;
            const double ref = bandRms (y, fs, 1000, 2000) / bandRms (noise, fs, 1000, 2000);
            return toDb (bandRms (y, fs, lo, hi) / bandRms (noise, fs, lo, hi) / ref);
        };
        const double low = shape (40, 80, 100), top = shape (9000, 14000, 100), open = shape (9000, 14000, 0);
        const double limit = mode == radioVinyl ? -6 : -24;
        check (low < limit && top < limit && open > -1.5, std::string ("Radio ") + names[mode] + ": 60 Hz " + num (low, "%.0f") + " dB, 11 kHz " + num (top, "%.0f") + " dB; Amount 0 deixa " + num (open, "%.1f"));
        p.amount = 70;
        const double level = toDb (rms (run<Radio> (p, v).l) / rms (v));
        check (std::abs (level) < 2, std::string ("Radio ") + names[mode] + ": volume " + num (level, "%+.1f") + " dB");

        // Ruído: diferença entre com e sem. Segue a voz e some no silêncio.
        auto phrase = voice (fs, 170, 4.0);
        for (std::size_t i = at (fs, 2); i < phrase.size(); ++i) phrase[i] = 0.0f;
        const auto clean = run<Radio> (p, phrase).l;
        p.noise = 100;
        auto dirty = run<Radio> (p, phrase).l;
        for (std::size_t i = 0; i < dirty.size(); ++i) dirty[i] -= clean[i];
        const double during = toDb (rms (slice (dirty, at (fs, 0.5), at (fs, 2))) / rms (slice (phrase, at (fs, 0.5), at (fs, 2))));
        const double soon = toDb (rms (slice (dirty, at (fs, 2.1), at (fs, 2.3)))), later = toDb (rms (slice (dirty, at (fs, 3.6), at (fs, 4))));
        check (during > -18 && during < -3, std::string ("Radio ") + names[mode] + ": ruído em 100 % a " + num (during, "%.1f") + " dB da voz");
        check (later < -90 && soon > later + 20, std::string ("Radio ") + names[mode] + ": no silêncio o ruído cai de " + num (soon, "%.0f") + " para " + num (later, "%.0f") + " dBFS");
        p.noise = 0;
        check (peak (run<Radio> (p, Signal (24000, 0.0f)).l) == 0.0, std::string ("Radio ") + names[mode] + ": Noise 0 em silêncio é zero");
    }
    RadioParams p;
    common<Radio, RadioParams> ("Radio", p, { { "phone", [] (RadioParams& q) { q.amount = 100; q.noise = 100; } }, { "am", [] (RadioParams& q) { q.mode = radioAm; q.amount = 100; q.noise = 100; } },
                                              { "megaphone", [] (RadioParams& q) { q.mode = radioMegaphone; q.amount = 100; q.noise = 100; } }, { "vinyl", [] (RadioParams& q) { q.mode = radioVinyl; q.amount = 100; q.noise = 100; } } }, true);
    p.noise = 0;
    clicks<Radio, RadioParams> ("Radio", p, { { "modo", [] (RadioParams& q, Context&) { q.mode = radioMegaphone; } }, { "modo vinyl", [] (RadioParams& q, Context&) { q.mode = radioVinyl; } },
                                              { "amount", [] (RadioParams& q, Context&) { q.amount = 0; } }, { "mix", [] (RadioParams& q, Context&) { q.mix = 0; } } }, steady (fs, 700, 0.3, 2.0), {});
}

void testChop()
{
    using namespace coro;
    const double fs = 48000;
    // Entrada constante: a saída é o próprio desenho da porta.
    const Signal one (at (fs, 4.0), 0.5f);
    Options o;
    o.context.playing = true;
    o.context.bpm = 120;
    ChopParams p;
    p.smooth = 0;
    const auto starts = [] (const Signal& y)
    {
        std::vector<std::size_t> s;
        for (std::size_t i = 1; i < y.size(); ++i)
            if (y[i] > 0.005f && y[i - 1] <= 0.005f) s.push_back (i);
        return s;
    };
    struct Case { int pattern, division; std::vector<double> beats; double cycle; const char* name; };
    for (const auto& c : { Case { chopStraight, div1_8, { 0.0 }, 0.5, "Straight 1/8" }, Case { chopStraight, div1_16T, { 0.0 }, 1.0 / 6, "Straight 1/16T" },
                           Case { chopTrance, div1_16, { 0, 0.5, 0.75, 1.25, 1.5, 2.0, 2.25, 2.75, 3.0, 3.5, 3.75 }, 4.0, "Trance 1/16" },
                           Case { chopTriplet, div1_8, { 0, 1.0 / 3, 2.0 / 3 }, 1.0, "Triplet 1/8" }, Case { chopGallop, div1_8, { 0, 0.5, 0.75 }, 1.0, "Gallop 1/8" } })
        for (double ppq : { 0.0, 17.3 })
        {
            p.pattern = c.pattern;
            p.division = c.division;
            o.context.ppq = ppq;
            o.block = 301;
            const auto found = starts (run<Chop> (p, one, o).l);
            double worst = 0;
            for (auto i : found)
            {
                const double beat = ppq + static_cast<double> (i) * 2.0 / fs, inCycle = std::fmod (beat, c.cycle);
                double nearest = 1e9;
                for (double b : c.beats) nearest = std::min ({ nearest, std::abs (inCycle - b), std::abs (inCycle - b - c.cycle) });
                worst = std::max (worst, nearest * 500.0);
            }
            const double expected = 8.0 / c.cycle * static_cast<double> (c.beats.size());
            check (worst < 1.0 && std::abs (static_cast<double> (found.size()) - expected) <= 1.0, std::string ("Chop ") + c.name + " (ppq " + num (ppq, "%.1f") + "): " + std::to_string (found.size()) + " pulsos, desvio máximo da grade " + num (worst) + " ms");
        }

    // Parado, conta sozinho.
    o.context = {};
    o.context.bpm = 100;
    p.pattern = chopStraight;
    p.division = div1_4;
    const auto free = starts (run<Chop> (p, one, o).l);
    check (free.size() >= 3 && std::abs (static_cast<double> (free[2] - free[1]) - 0.6 * fs) < 3, "Chop: parado, segue o próprio relógio a 100 BPM");

    // Stutter: as três divisões seguintes repetem a primeira.
    o.context = {};
    o.context.playing = true;
    p.pattern = chopStutter;
    p.division = div1_8;
    const auto chirp = white (fs, 0.5, 4.0);
    const auto st = run<Chop> (p, chirp, o).l;
    const std::size_t step = at (fs, 0.25);
    double worst = 0, live = 0;
    for (std::size_t cycle = 0; cycle < 3; ++cycle)
        for (std::size_t k = 0; k < 4; ++k)
            for (std::size_t i = 400; i < step - 10; ++i)
            {
                const std::size_t base = cycle * 4 * step;
                const double d = std::abs (static_cast<double> (st[base + k * step + i]) - chirp[base + i]);
                (k == 0 ? live : worst) = std::max (k == 0 ? live : worst, d);
            }
    check (worst < 1e-6 && live < 1e-6, "Chop Stutter: repete exatamente a fatia capturada");

    // Profundidade, lados e suavidade.
    p = {};
    p.depth = 50;
    const auto half = slice (run<Chop> (p, one, o).l, 24000, 96000);
    double lowest = 1;
    for (float v : half) lowest = std::min (lowest, static_cast<double> (v));
    check (std::abs (lowest - 0.25) < 0.005 && std::abs (peak (half) - 0.5) < 0.005, "Chop: Depth 50 fecha pela metade");
    p.depth = 0;
    check (maxDiff (run<Chop> (p, one, o), { one, one }) == 0.0, "Chop: Depth 0 devolve a entrada intacta");
    p.depth = 100;
    p.pan = 100;
    const auto sides = run<Chop> (p, one, o);
    const double a = rms (slice (sides.l, 48000, 60000)), b = rms (slice (sides.r, 48000, 60000)), c = rms (slice (sides.l, 60000, 72000)), d = rms (slice (sides.r, 60000, 72000));
    check (a > 100 * b && d > 100 * c, "Chop: Pan 100 alterna esquerda e direita a cada passo");

    // Sem estalos com tudo no mínimo de suavidade: compara com uma porta sem rampa.
    p = {};
    p.smooth = 0;
    const auto tone = steady (fs, 200, 0.5, 2.0);
    double click = 0;
    for (int pattern : { static_cast<int> (chopStraight), static_cast<int> (chopTrance), static_cast<int> (chopTriplet), static_cast<int> (chopStutter), static_cast<int> (chopGallop) })
    {
        p.pattern = pattern;
        o.context.bpm = 133;
        click = std::max (click, peak (band (run<Chop> (p, tone, o).l, fs, 9000, 20000)));
    }
    check (toDb (click) < -50, "Chop: bordas sem estalo com Smooth 0 (pico acima de 9 kHz: " + num (toDb (click), "%.0f") + " dBFS)");

    p = {};
    common<Chop, ChopParams> ("Chop", p, { { "stutter", [] (ChopParams& q) { q.pattern = chopStutter; q.division = div1_4; q.pan = 100; } }, { "trance", [] (ChopParams& q) { q.pattern = chopTrance; q.division = div1_32; } } }, false);
    p.pattern = chopStutter;
    common<Chop, ChopParams> ("Chop Stutter", p, {}, false);
    p.pattern = chopStraight;
    o.context.bpm = 120;
    clicks<Chop, ChopParams> ("Chop", p, { { "padrão", [] (ChopParams& q, Context&) { q.pattern = chopStutter; } }, { "divisão", [] (ChopParams& q, Context&) { q.division = div1_16T; } }, { "pan", [] (ChopParams& q, Context&) { q.pan = 100; } },
                                           { "depth", [] (ChopParams& q, Context&) { q.depth = 0; } }, { "salto do DAW", [] (ChopParams&, Context& x) { x.ppq += 3.1; } } }, tone, o, 9.0);
}

void testReverse()
{
    using namespace coro;
    const double fs = 48000;
    Options o;
    o.context.playing = true;
    o.context.bpm = 120;
    ReverseParams p;
    p.mix = 100;
    p.feedback = 0;
    const auto in = white (fs, 0.5, 9.0);
    static constexpr double seconds[] = { 0.25, 0.5, 1.0, 2.0 };
    static const char* names[] = { "1/8", "1/4", "1/2", "1/1" };
    for (int size = 0; size < 4; ++size)
    {
        p.size = size;
        const auto out = run<Reverse> (p, in, o).l;
        const std::size_t n = at (fs, seconds[size]);
        double worst = 0;
        for (std::size_t k = 1; k < 4; ++k)
            for (std::size_t i = at (fs, 0.045); i < n; ++i)
                worst = std::max (worst, std::abs (static_cast<double> (out[k * n + i]) - in[k * n - i]));
        check (worst < 1e-6, std::string ("Reverse ") + names[size] + ": cada fatia sai exatamente de trás para a frente");
    }

    // Som contínuo não pode ter buracos nem saltos de volume.
    p.size = rev1_8;
    const auto out = run<Reverse> (p, in, o).l;
    double low = 1e9, high = 0;
    for (std::size_t i = at (fs, 1); i + 480 < out.size(); i += 240) { const double r = rms (slice (out, i, i + 480)); low = std::min (low, r); high = std::max (high, r); }
    check (toDb (high / low) < 3, "Reverse: volume contínuo nas emendas (variação " + num (toDb (high / low), "%.1f") + " dB)");

    // Feedback 90 %: cresce até estabilizar e cai quando a voz para.
    p.feedback = 90;
    auto loud = sine (fs, 400, 0.9, 20.0);
    for (std::size_t i = at (fs, 12); i < loud.size(); ++i) loud[i] = 0.0f;
    const auto fb = run<Reverse> (p, loud, o).l;
    const double p1 = peak (slice (fb, at (fs, 4), at (fs, 8))), p2 = peak (slice (fb, at (fs, 8), at (fs, 12)));
    const double end = rms (slice (fb, at (fs, 18), at (fs, 20)));
    check (p2 < 1.15 * p1 && p2 < 5.0, "Reverse: Feedback 90 estabiliza (picos " + num (p1) + " e " + num (p2) + ")");
    check (toDb (end) < -15 && toDb (end) > -90, "Reverse: Feedback 90 deixa repetições que morrem (" + num (toDb (end), "%.0f") + " dBFS 6 s depois)");

    p = {};
    common<Reverse, ReverseParams> ("Reverse", p, { { "fb 90", [] (ReverseParams& q) { q.feedback = 90; q.mix = 100; q.size = rev1_8; } }, { "1/1", [] (ReverseParams& q) { q.feedback = 90; q.size = rev1_1; } } }, true);
    clicks<Reverse, ReverseParams> ("Reverse", p, { { "size", [] (ReverseParams& q, Context&) { q.size = rev1_1; } }, { "feedback", [] (ReverseParams& q, Context&) { q.feedback = 90; } }, { "mix", [] (ReverseParams& q, Context&) { q.mix = 100; } },
                                                    { "salto do DAW", [] (ReverseParams&, Context& c) { c.ppq += 0.77; } }, { "parar", [] (ReverseParams&, Context& c) { c.playing = false; } }, { "bpm", [] (ReverseParams&, Context& c) { c.bpm = 71; } } }, steady (fs, 220, 0.3, 2.0), o);
}

// Tempo para cair 60 dB, por regressão da queda de -5 a -35 dB na curva integrada.
double decayTime (const Signal& x, double fs, double lo, double hi)
{
    const auto b = band (x, fs, lo, hi);
    std::vector<double> e (b.size() + 1, 0.0);
    for (std::size_t i = b.size(); i-- > 0;) e[i] = e[i + 1] + static_cast<double> (b[i]) * b[i];
    std::size_t i5 = 0, i35 = 0;
    for (std::size_t i = 0; i < b.size(); ++i)
    {
        const double d = 10 * std::log10 (e[i] / e[0] + 1e-30);
        if (d > -5) i5 = i;
        if (d > -35) i35 = i;
    }
    return 2.0 * static_cast<double> (i35 - i5) / fs;
}

void testHalo()
{
    using namespace coro;
    const double fs = 48000;
    HaloParams p;
    p.mix = 100;
    p.shimmer = 0;
    for (float seconds : { 0.5f, 2.0f, 4.0f, 15.0f })
        for (float size : { 10.0f, 90.0f })
        {
            if (seconds > 10 && size > 50) continue;
            if (seconds > 1 && seconds < 3 && size < 50) continue;
            p.decay = seconds;
            p.size = size;
            Signal in (at (fs, seconds * 1.5 + 0.5), 0.0f);
            const auto burst = white (fs, 0.5, 0.03);
            std::copy (burst.begin(), burst.end(), in.begin());
            const double t = decayTime (run<Halo> (p, in).l, fs, 350, 700);
            // Sala grande e tempo curto: as poucas voltas limitam a precisão.
            check (std::abs (t / seconds - 1) < (seconds < 1 ? 0.35 : 0.15), "Halo: decay " + num (seconds, "%.1f") + " s, size " + num (size, "%.0f") + " -> medido " + num (t) + " s");
        }

    // Brilho: um tom de 440 Hz ganha 880 (Octave) ou 660 (Fifth). Dark, nada.
    const auto tone = [&] { auto s = sine (fs, 440, 0.3, 5.0); for (std::size_t i = at (fs, 2); i < s.size(); ++i) s[i] = 0; return s; }();
    p = {};
    p.mix = 100;
    p.shimmer = 100;
    double r880[3] {}, r660[3] {};
    for (int mode = 0; mode < 3; ++mode)
    {
        p.mode = mode;
        const auto y = slice (run<Halo> (p, tone).l, at (fs, 1), at (fs, 4));
        const double ref = narrow (y, fs, 440, 15);
        r880[mode] = toDb (narrow (y, fs, 880, 20) / ref);
        r660[mode] = toDb (narrow (y, fs, 660, 15) / ref);
    }
    check (r880[haloOctave] > -10 && r880[haloOctave] < 3 && r880[haloOctave] > r880[haloDark] + 12, "Halo Octave: 880 Hz a " + num (r880[0], "%.1f") + " dB do tom de 440 (Dark: " + num (r880[2], "%.1f") + ")");
    check (r660[haloFifth] > -10 && r660[haloFifth] > r660[haloOctave] + 10, "Halo Fifth: 660 Hz a " + num (r660[1], "%.1f") + " dB (Octave: " + num (r660[0], "%.1f") + ")");

    // Pior caso: 15 s, brilho 100, ruído forte por 16 s. Tem de parar de crescer.
    for (int mode : { static_cast<int> (haloOctave), static_cast<int> (haloFifth) })
    {
        p.mode = mode;
        p.decay = 15;
        p.tone = 10;
        p.size = 0;
        Options o;
        o.fs = 44100;
        auto in = white (o.fs, 0.5, 24.0);
        for (std::size_t i = at (o.fs, 16); i < in.size(); ++i) in[i] = 0;
        const auto y = run<Halo> (p, in, o).l;
        const double a = rms (slice (y, at (o.fs, 8), at (o.fs, 11))), b = rms (slice (y, at (o.fs, 13), at (o.fs, 16))), c = rms (slice (y, at (o.fs, 22), at (o.fs, 24)));
        check (b < 1.3 * a && c < 0.4 * b, std::string ("Halo ") + (mode == haloOctave ? "Octave" : "Fifth") + ": 15 s com brilho 100 estabiliza (" + num (a) + " -> " + num (b) + ") e decai (" + num (c) + ")");
    }

    // Freeze: a cauda fica e a voz nova não entra.
    p = {};
    p.mix = 100;
    p.shimmer = 60;
    auto v = voice (fs, 200, 14.0);
    const auto held = run<Halo, HaloParams> (p, v, v, {}, [] (HaloParams& q, Context&, double t) { q.freeze = t > 2.0; });
    double low = 1e9, high = 0;
    for (double t = 3; t < 12.5; t += 1) { const double r = rms (slice (held.l, at (fs, t), at (fs, t + 1))) + rms (slice (held.r, at (fs, t), at (fs, t + 1))); low = std::min (low, r); high = std::max (high, r); }
    check (toDb (high / low) < 2.0 && toDb (low) > -40, "Halo: Freeze constante por 10 s (variação " + num (toDb (high / low)) + " dB)");
    for (std::size_t i = at (fs, 2.2); i < v.size(); ++i) v[i] = 0;
    const auto alone = run<Halo, HaloParams> (p, v, v, {}, [] (HaloParams& q, Context&, double t) { q.freeze = t > 2.0; });
    check (maxDiff (held, alone) < 1e-3, "Halo: em Freeze a voz nova não entra na cauda (" + num (maxDiff (held, alone), "%.1e") + ")");
    const auto freed = run<Halo, HaloParams> (p, v, v, {}, [] (HaloParams& q, Context&, double t) { q.freeze = t > 2.0 && t < 6.0; });
    check (rms (slice (freed.l, at (fs, 11), at (fs, 13))) < 0.1 * rms (slice (freed.l, at (fs, 4), at (fs, 6))), "Halo: ao soltar o Freeze a cauda decai");

    // Metálico = poucas raias fortes na cauda. Compara o espectro da cauda com ruído puro
    // (relação pico/média de 400 a 2400 Hz) e a densidade de ecos com a de um ruído gaussiano.
    const auto crest = [&] (const Signal& x)
    {
        // Cada raia contra a média da vizinhança (150 Hz): a inclinação do espectro não conta.
        std::vector<double> e;
        for (double f = 400; f < 2400; f += 1.5) { const double a = amplitudeAt (x, fs, f); e.push_back (a * a); }
        double top = 0;
        for (std::size_t i = 50; i + 50 < e.size(); ++i)
        {
            double sum = 0;
            for (std::size_t k = i - 50; k <= i + 50; ++k) sum += e[k];
            top = std::max (top, 101.0 * e[i] / sum);
        }
        return 10 * std::log10 (top);
    };
    const auto dense = [&] (const Signal& x)
    {
        const double sd = rms (x);
        double outside = 0;
        for (float s : x) outside += std::abs (static_cast<double> (s)) > sd ? 1 : 0;
        return outside / static_cast<double> (x.size()) / 0.3173;
    };
    p.shimmer = 0;
    p.decay = 6;
    const double natural = crest (slice (white (fs, 0.3, 1.0), 0, at (fs, 0.7)));
    double metallic = 0, density = 9;
    for (float size : { 0.0f, 50.0f, 100.0f })
    {
        p.size = size;
        Signal in (at (fs, 2.5), 0.0f);
        in[0] = 1.0f;
        const auto y = run<Halo> (p, in).l;
        const double c = crest (slice (y, at (fs, 1.5), at (fs, 2.2)));
        std::printf ("        size %.0f: %.1f dB\n", static_cast<double> (size), c);
        metallic = std::max (metallic, c);
        density = std::min (density, dense (slice (y, at (fs, 0.25), at (fs, 0.30))));
    }
    check (metallic < natural + 3.5, "Halo: cauda sem raias metálicas (pico/média " + num (metallic, "%.1f") + " dB; ruído puro " + num (natural, "%.1f") + ")");
    check (density > 0.8, "Halo: ecos densos em 250 ms (" + num (density) + " da densidade de um ruído)");

    p = {};
    p.mix = 100;
    const auto speech = voice (fs, 180, 6.0);
    const auto y = run<Halo> (p, speech);
    const double level = toDb (rms (y.l) / rms (speech));
    check (level > -8 && level < 3, "Halo: cauda sozinha a " + num (level, "%+.1f") + " dB da voz no ajuste padrão");
    double lr = 0;
    for (std::size_t i = 0; i < y.l.size(); ++i) lr += static_cast<double> (y.l[i]) * y.r[i];
    lr /= static_cast<double> (y.l.size()) * rms (y.l) * rms (y.r);
    check (std::abs (lr) < 0.3, "Halo: amplo no estéreo mesmo com voz mono (correlação " + num (lr) + ")");

    p = {};
    common<Halo, HaloParams> ("Halo", p, { { "15 s", [] (HaloParams& q) { q.decay = 15; q.shimmer = 100; q.mix = 100; q.size = 100; q.tone = 10; } }, { "freeze", [] (HaloParams& q) { q.freeze = true; q.mix = 100; } },
                                           { "dark", [] (HaloParams& q) { q.mode = haloDark; q.decay = 0.5f; q.tone = 0; } } }, true);
    clicks<Halo, HaloParams> ("Halo", p, { { "modo", [] (HaloParams& q, Context&) { q.mode = haloFifth; } }, { "dark", [] (HaloParams& q, Context&) { q.mode = haloDark; } }, { "size", [] (HaloParams& q, Context&) { q.size = 5; } },
                                           { "decay", [] (HaloParams& q, Context&) { q.decay = 0.5f; } }, { "tone", [] (HaloParams& q, Context&) { q.tone = 0; } }, { "shimmer", [] (HaloParams& q, Context&) { q.shimmer = 100; } },
                                           { "freeze", [] (HaloParams& q, Context&) { q.freeze = true; } }, { "mix", [] (HaloParams& q, Context&) { q.mix = 100; } } }, steady (fs, 220, 0.3, 2.0), {});
}

template <typename Engine, typename P>
void cost (const char* name, const P& p)
{
    Options o;
    o.context.playing = true;
    const auto in = voice (o.fs, 180, 2.0);
    const auto begin = std::chrono::steady_clock::now();
    const auto out = run<Engine> (p, in, o);
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - begin).count();
    std::printf ("        CPU %-8s %.2f %% de um núcleo a 48 kHz\n", name, 100.0 * s / 2.0);
}
} // namespace

int main()
{
    testVocoder();
    testGrit();
    testRadio();
    testChop();
    testReverse();
    testHalo();
    // Só informativo: depende da máquina e da otimização.
    cost<coro::Vocoder> ("Vocoder", coro::VocoderParams {});
    cost<coro::Grit> ("Grit", coro::GritParams {});
    cost<coro::Radio> ("Radio", coro::RadioParams {});
    cost<coro::Chop> ("Chop", coro::ChopParams {});
    cost<coro::Reverse> ("Reverse", coro::ReverseParams {});
    cost<coro::Halo> ("Halo", coro::HaloParams {});
    std::printf (failures == 0 ? "\nTudo certo.\n" : "\n%d falha(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
