// Testes da Sala: modelo da sala, reflexões, cauda, delay, transições e custo.

#include "../plugins/Sala/RoomEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <functional>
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

std::string num (double v, int digits = 2)
{
    char text[40];
    std::snprintf (text, sizeof (text), "%.*f", digits, v);
    return text;
}

using Signal = std::vector<float>;
struct Stereo { Signal l, r; };

std::size_t at (double fs, double seconds) { return static_cast<std::size_t> (fs * seconds + 0.5); }

Stereo silence (double fs, double seconds) { return { Signal (at (fs, seconds), 0.0f), Signal (at (fs, seconds), 0.0f) }; }

Stereo impulse (double fs, double seconds)
{
    auto s = silence (fs, seconds);
    s.l[0] = s.r[0] = 1.0f;
    return s;
}

Stereo noise (double fs, double seconds, double amp)
{
    auto s = silence (fs, seconds);
    std::uint32_t seed = 12345;
    for (auto& v : s.l)
    {
        seed = seed * 1664525u + 1013904223u;
        v = static_cast<float> (amp * (static_cast<double> (seed) / 2147483648.0 - 1.0));
    }
    s.r = s.l;
    return s;
}

Stereo sine (double fs, double seconds, double f, double amp)
{
    auto s = silence (fs, seconds);
    for (std::size_t i = 0; i < s.l.size(); ++i)
        s.l[i] = s.r[i] = static_cast<float> (amp * std::sin (2 * dsp::kPi * f * static_cast<double> (i) / fs));
    return s;
}

// "automate" recebe o tempo em segundos e muda os parâmetros antes de cada bloco.
using Automation = std::function<void (double, sala::Params&)>;

Stereo run (sala::Params p, Stereo s, double fs, int block = 256, const Automation& automate = {}, sala::RoomEngine* external = nullptr)
{
    std::unique_ptr<sala::RoomEngine> own;
    if (external == nullptr)
    {
        own = std::make_unique<sala::RoomEngine>();
        external = own.get();
        external->prepare (fs, block);
    }
    const int total = static_cast<int> (s.l.size());
    for (int i = 0; i < total; i += block)
    {
        if (automate)
            automate (i / fs, p);
        external->setParams (p);
        external->process (s.l.data() + i, s.r.data() + i, std::min (block, total - i));
    }
    return s;
}

double energy (const Signal& x, std::size_t from, std::size_t to)
{
    double sum = 0;
    for (std::size_t i = from; i < std::min (to, x.size()); ++i)
        sum += static_cast<double> (x[i]) * x[i];
    return sum;
}

double rms (const Signal& x, std::size_t from, std::size_t to) { return std::sqrt (energy (x, from, to) / static_cast<double> (to - from)); }

double peak (const Signal& x)
{
    double m = 0;
    for (float v : x)
        m = std::isfinite (v) ? std::max (m, std::fabs (static_cast<double> (v))) : 1.0e9;
    return m;
}

double toDb (double x) { return 20.0 * std::log10 (std::max (x, 1.0e-12)); }

// Só o efeito, sem cortes; cada teste liga o que quer medir.
sala::Params wetOnly()
{
    sala::Params p;
    p.mix = 100; p.lowCut = 20; p.highCut = 20000; p.motion = 0;
    return p;
}

sala::Params smallRoom()  { auto p = wetOnly(); p.width = 3; p.length = 3; p.height = 2.5f; return p; }
sala::Params cathedral()
{
    auto p = wetOnly();
    p.width = 40; p.length = 60; p.height = 20;
    p.walls = p.ceiling = sala::brick; p.floor = sala::tile;
    return p;
}

// Queda de 60 dB em torno de uma frequência: integral de Schroeder, reta entre -5 e -25 dB.
double measureRt (const Signal& x, double fs, double centre, double range = 20.0)
{
    // Faixa estreita: as bandas vizinhas, mais vivas, não podem vazar para dentro da medida.
    dsp::Biquad hp[3], lp[3];
    for (int k = 0; k < 3; ++k) { hp[k].highPass (fs, centre / 1.1, 1.5); lp[k].lowPass (fs, centre * 1.1, 1.5); }
    std::vector<double> e (x.size());
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        double v = x[i];
        for (int k = 0; k < 3; ++k)
            v = lp[k].process (hp[k].process (v));
        e[i] = v * v;
    }
    for (std::size_t i = e.size() - 1; i > 0; --i)
        e[i - 1] += e[i];
    double n = 0, st = 0, sy = 0, stt = 0, sty = 0;
    for (std::size_t i = 0; i < e.size(); i += 16)
    {
        const double y = 10.0 * std::log10 (std::max (e[i] / e[0], 1.0e-30)), t = static_cast<double> (i) / fs;
        if (y > -5.0) continue;
        if (y < -5.0 - range) break;
        n += 1; st += t; sy += y; stt += t * t; sty += t * y;
    }
    return -60.0 * (n * stt - st * st) / (n * sty - st * sy);
}

void fft (std::vector<std::complex<double>>& a)
{
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const auto w = std::polar (1.0, -2 * dsp::kPi / static_cast<double> (len));
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<double> f = 1.0;
            for (std::size_t j = 0; j < len / 2; ++j, f *= w)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * f;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
            }
        }
    }
}

// Quanto o maior pico do espectro (300 Hz a 6 kHz) passa da média em volta, em dB. Ruído puro dá uns 9 a 11.
double spectralPeak (const Signal& x, double fs, std::size_t from, std::size_t size)
{
    std::vector<std::complex<double>> a (size);
    for (std::size_t i = 0; i < size; ++i)
        a[i] = x[from + i] * (0.5 - 0.5 * std::cos (2 * dsp::kPi * static_cast<double> (i) / static_cast<double> (size)));
    fft (a);
    std::vector<double> sum (size / 2 + 1, 0.0);
    for (std::size_t i = 0; i < size / 2; ++i)
        sum[i + 1] = sum[i] + std::norm (a[i]);
    const auto bin = [&] (double f) { return static_cast<std::size_t> (f / fs * static_cast<double> (size)); };
    const std::size_t half = bin (150.0);
    double worst = 0;
    for (std::size_t i = bin (300.0); i < bin (6000.0); ++i)
        worst = std::max (worst, std::norm (a[i]) / ((sum[i + half] - sum[i - half]) / static_cast<double> (2 * half)));
    return 10.0 * std::log10 (worst);
}

// Densidade de ecos (Abel e Huang): 1 = tão densa quanto ruído gaussiano. Janela de 20 ms.
double echoDensity (const Signal& x, double fs, double time)
{
    const std::size_t n = at (fs, 0.02), from = at (fs, time);
    const double sigma = rms (x, from, from + n);
    if (sigma < 1.0e-7) return 0; // ainda em silêncio
    std::size_t outside = 0;
    for (std::size_t i = from; i < from + n; ++i)
        outside += std::fabs (x[i]) > sigma ? 1 : 0;
    return static_cast<double> (outside) / static_cast<double> (n) / 0.3173;
}

// Maior autocorrelação da cauda (atrasos de 1 a 60 ms), após tirar graves: acusa zumbido e "flutter".
double repetition (const Signal& x, double fs, double from, double seconds)
{
    dsp::Biquad hp;
    hp.highPass (fs, 500.0);
    std::vector<double> y;
    for (std::size_t i = at (fs, from); i < at (fs, from + seconds); ++i)
        y.push_back (hp.process (x[i]));
    double worst = 0;
    const std::size_t longest = at (fs, 0.06), n = y.size() - longest;
    double e0 = 0;
    for (std::size_t i = 0; i < n; ++i) e0 += y[i] * y[i];
    const double* base = y.data();
    for (std::size_t lag = at (fs, 0.001); lag < longest; ++lag)
    {
        double c = 0;
        for (std::size_t i = 0; i < n; ++i) c += base[i] * base[i + lag];
        worst = std::max (worst, std::fabs (c) / e0);
    }
    return worst;
}

// Estalo: maior salto da segunda diferença do sinal.
double roughness (const Signal& x, std::size_t from, std::size_t to)
{
    double m = 0;
    for (std::size_t i = from + 2; i < to; ++i)
        m = std::max (m, std::fabs (static_cast<double> (x[i]) - 2.0 * x[i - 1] + x[i - 2]));
    return m;
}

void testModel()
{
    std::puts ("\nModelo da sala");
    sala::Params p;
    p.sourceX = 0.2f;
    const auto list = sala::computeReflections (p);
    check (static_cast<int> (list.size()) == sala::reflectionCount (3) && list.size() == 63, "63 fontes-imagem com até 3 batidas");
    bool sorted = true, bounded = true;
    for (std::size_t i = 1; i < list.size(); ++i)
    {
        sorted = sorted && (i == 1 || list[i].delay >= list[i - 1].delay) && list[i].delay >= list[0].delay;
        bounded = bounded && list[i].gain > 0 && list[i].gain < 1;
    }
    check (sorted && list[0].order == 0 && list[0].gain == 1.0, "ordenadas por atraso, com o som direto primeiro");
    check (bounded, "reflexões mais fracas que o som direto");
    check (list[0].azimuth < 0, "fonte à esquerda tem azimute negativo");

    // Teto do padrão (4 m): sobe de 1,5 m, volta; Pitágoras com 5,16 m na horizontal e 5 m na vertical.
    const auto s = sala::sourcePosition (p), e = sala::listenerPosition (p);
    const double flat = std::hypot (s.x - e.x, s.y - e.y), expected = std::hypot (flat, 5.0) / 343.0;
    bool found = false;
    for (const auto& r : list)
        found = found || (r.order == 1 && r.z > 4.0 && std::fabs (r.delay - expected) < 1.0e-9);
    check (found, "reflexão do teto no tempo calculado à mão (" + num (expected * 1000) + " ms)");

    // Sabine à mão, quase igual a Eyring com pouca absorção: 8x12x4 m de concreto em 500 Hz.
    p.walls = p.floor = p.ceiling = sala::concrete;
    const double hand = 0.161 * 384 / (352 * 0.03 + 4 * 0.00063 * 384);
    const double t = sala::computeRt60 (p)[2];
    check (std::fabs (t / hand - 1) < 0.03, "RT60 perto da conta de Sabine (" + num (t) + " s, " + num (hand) + " s)");
    auto q = p;
    q.damping = 100;
    check (sala::computeRt60 (q)[5] < 0.5 * sala::computeRt60 (p)[5] && std::fabs (sala::computeRt60 (q)[0] - sala::computeRt60 (p)[0]) < 1.0e-9, "damping só encurta os agudos");
}

void testEarly()
{
    std::puts ("\nReflexões iniciais");
    const double rates[] = { 44100, 48000, 96000, 192000 };
    for (double fs : rates)
    {
        auto p = wetOnly();
        p.late = -36; p.preDelay = 12; p.diffusion = 0; // sem espalhar: cada reflexão num ponto só
        const auto out = run (p, impulse (fs, 0.15), fs);
        const auto list = sala::computeReflections (p);
        // Forma de uma reflexão sozinha depois do corte de agudos em 20 kHz; a posição sai da correlação.
        std::array<double, 8> shape {};
        dsp::Biquad cut;
        cut.lowPass (fs, 20000);
        for (std::size_t i = 0; i < shape.size(); ++i) shape[i] = cut.process (i == 0 ? 1.0 : i == 1 ? -1.0 : 0.0);
        const auto match = [&shape] (const Signal& x, std::size_t n)
        {
            double sum = 0, norm = 0;
            for (std::size_t i = 0; i < shape.size(); ++i)
            {
                sum += shape[i] * (static_cast<double> (x[n + i]) - x[n + i - 1]);
                norm += shape[i] * shape[i];
            }
            return sum / norm; // ganho da reflexão
        };
        int right = 0, tested = 0;
        for (std::size_t i = 1; i < 13; ++i)
        {
            const auto n = static_cast<std::size_t> (std::lround ((list[i].delay - list[0].delay + 0.012) * fs));
            // O ouvido do lado da fonte-imagem recebe na hora exata; antes dela, só o que veio das anteriores.
            const auto& ear = list[i].azimuth > 0.01 && list[i].azimuth < 3.1 ? out.r : out.l;
            ++tested;
            std::size_t best = n - 6;
            for (std::size_t k = n - 6; k <= n + 6; ++k)
                if (match (ear, k) > match (ear, best)) best = k;
            right += best == n && match (ear, n) > 0.02 ? 1 : 0;
        }
        const auto first = static_cast<std::size_t> (std::lround ((list[1].delay - list[0].delay + 0.012) * fs));
        check (right == tested && energy (out.l, 0, first) < 1.0e-12, num (fs, 0) + " Hz: " + std::to_string (right) + "/" + std::to_string (tested) + " primeiras reflexões na amostra exata, silêncio antes");
    }

    const double fs = 48000;
    auto p = wetOnly();
    const auto middle = run (p, impulse (fs, 2.0), fs);
    check (std::fabs (toDb (rms (middle.l, 0, 96000) / rms (middle.r, 0, 96000))) < 0.7, "fonte no centro: lados com a mesma energia ("
           + num (toDb (rms (middle.l, 0, 96000) / rms (middle.r, 0, 96000))) + " dB)");
    p.late = -36;
    const auto centre = run (p, impulse (fs, 0.3), fs);
    double difference = 0;
    for (std::size_t i = 0; i < centre.l.size(); ++i)
        difference = std::max (difference, std::fabs (static_cast<double> (centre.l[i] - centre.r[i])));
    check (difference < 1.0e-5, "reflexões idênticas nos dois lados com tudo no centro");
    p.sourceX = 0.1f;
    const auto left = run (p, impulse (fs, 0.3), fs);
    p.sourceX = 0.9f;
    const auto right = run (p, impulse (fs, 0.3), fs);
    const double tilt = toDb (rms (left.l, 0, 14400) / rms (left.r, 0, 14400));
    double mirror = 0;
    for (std::size_t i = 0; i < left.l.size(); ++i)
        mirror = std::max (mirror, std::fabs (static_cast<double> (left.l[i] - right.r[i])));
    check (tilt > 1.0, "fonte à esquerda soa à esquerda (" + num (tilt) + " dB)");
    check (mirror < 1.0e-5, "fonte espelhada = canais trocados");

    p.sourceX = 0.5f;
    p.walls = p.floor = p.ceiling = sala::carpet;
    const auto soft = run (p, impulse (fs, 0.3), fs).l;
    const auto lowBand = [&] (const Signal& x, bool high)
    {
        dsp::Biquad f;
        if (high) f.highPass (fs, 2500); else f.lowPass (fs, 200);
        double sum = 0;
        for (float v : x) { const double y = f.process (v); sum += y * y; }
        return sum;
    };
    check (lowBand (soft, true) / lowBand (soft, false) < 0.4 * lowBand (centre.l, true) / lowBand (centre.l, false), "carpete escurece as reflexões");
}

// Ao ar livre: o som vai embora e, bem depois, volta das encostas.
void testOpenAir()
{
    std::puts ("\nAr livre");
    const double fs = 48000;
    auto p = wetOnly();
    p.width = 38; p.length = 58; p.height = 20;
    p.walls = p.ceiling = sala::glass; p.floor = sala::tile;
    const auto closed = run (p, impulse (fs, 4.0), fs);
    p.openAir = true;
    const auto open = run (p, impulse (fs, 4.0), fs);

    const auto list = sala::computeReflections (p);
    check (static_cast<int> (list.size()) == sala::openAirCount && list[0].order == 0, "direto, chão, margens e " + std::to_string (sala::openAirCount - 6) + " ecos");
    const sala::Reflection* front = nullptr;
    for (const auto& r : list)
        if (r.echo && r.order == 2 && std::fabs (r.azimuth) < 0.3 && (front == nullptr || r.gain > front->gain))
            front = &r;
    const double gap = front == nullptr ? 0 : front->delay - list[0].delay;
    check (gap > 0.35 && gap < 1.5, "a encosta da frente responde depois de " + num (gap) + " s");

    // Nível em trechos de 40 ms, em dB sobre o começo.
    const auto level = [&] (const Stereo& x, double t) { return 10 * std::log10 ((energy (x.l, at (fs, t), at (fs, t + 0.04)) + energy (x.r, at (fs, t), at (fs, t + 0.04))) / (energy (x.l, 0, at (fs, 0.04)) + energy (x.r, 0, at (fs, 0.04)))); };
    double before = 0;
    for (double t = gap - 0.13; t < gap - 0.05; t += 0.02)
        before = std::min (before, level (open, t));
    check (level (open, gap) > before + 8, "eco destacado: " + num (level (open, gap), 1) + " dB, contra " + num (before, 1) + " dB pouco antes");
    check (level (open, 0.15) < level (closed, 0.15) - 12, "entre o som e o eco, silêncio: " + num (level (open, 0.15), 1) + " dB (sala fechada: " + num (level (closed, 0.15), 1) + ")");

    p.decay = 300;
    const auto many = run (p, impulse (fs, 4.0), fs);
    // Quanto sobra depois de 1,5 s, em relação ao que chegou até ali.
    const auto rest = [&] (const Stereo& x) { return 10 * std::log10 (energy (x.l, at (fs, 1.5), at (fs, 4.0)) / energy (x.l, at (fs, 0.3), at (fs, 1.5))); };
    check (rest (many) > rest (open) + 4, "decay alto traz mais ecos (" + num (rest (many), 1) + " dB depois de 1,5 s, contra " + num (rest (open), 1) + ")");
    p.decay = 100;
    p.late = -36;
    const auto field = run (p, impulse (fs, 4.0), fs);
    check (energy (field.l, at (fs, 0.1), at (fs, 4.0)) < 1.0e-9, "late no mínimo: campo aberto, sem eco nenhum");

    // Trocar tocando não estala.
    auto q = wetOnly();
    q.motion = 20;
    const auto in = sine (fs, 2.0, 220, 0.4);
    const auto still = run (q, in, fs, 128);
    const auto out = run (q, in, fs, 128, [] (double t, sala::Params& x) { x.openAir = std::fmod (t, 0.6) > 0.3; });
    check (roughness (out.l, at (fs, 0.5), at (fs, 2.0)) < roughness (still.l, at (fs, 0.5), at (fs, 2.0)) + 0.006, "abrir e fechar tocando: sem estalo");
}

void testDecay()
{
    std::puts ("\nTempo de queda por banda (medido / modelo, em s)");
    struct Case { std::string name; sala::Params p; double fs; };
    std::vector<Case> cases;
    cases.push_back ({ "quarto 3x3x2,5 de reboco", smallRoom(), 48000 });
    cases.push_back ({ "sala padrão 44,1 kHz", wetOnly(), 44100 });
    cases.push_back ({ "sala padrão 96 kHz", wetOnly(), 96000 });
    auto dead = wetOnly();
    dead.floor = sala::carpet; dead.walls = sala::curtain;
    cases.push_back ({ "sala com carpete e cortinas", dead, 48000 });
    auto glass = wetOnly();
    glass.walls = glass.ceiling = sala::glass; glass.damping = 80; glass.decay = 60;
    cases.push_back ({ "vidro, damping 80, decay 60", glass, 48000 });
    auto big = cathedral();
    big.decay = 40;
    cases.push_back ({ "catedral 40x60x20, decay 40", big, 48000 });
    auto moving = smallRoom();
    moving.motion = 100;
    cases.push_back ({ "quarto com motion 100", moving, 48000 });

    for (auto& c : cases)
    {
        c.p.early = -36;
        const auto want = sala::computeRt60 (c.p);
        const double longest = *std::max_element (want.begin(), want.end());
        const auto out = run (c.p, impulse (c.fs, std::max (0.6, longest * 0.6)), c.fs);
        double worst = 0;
        std::string line;
        for (int b = 0; b < sala::numBands; ++b)
        {
            // Média dos dois canais: em graves de sala pequena há poucos modos por oitava.
            const double f = 125.0 * std::pow (2.0, b), t = 0.5 * (measureRt (out.l, c.fs, f) + measureRt (out.r, c.fs, f));
            const double w = want[static_cast<std::size_t> (b)];
            worst = std::max (worst, std::fabs (t / w - 1));
            line += " " + num (t) + "/" + num (w);
        }
        // Bandas vizinhas com quedas muito diferentes vazam uma na outra na medida.
        check (worst < 0.22, c.name + ":" + line + "  (erro máx. " + num (100 * worst, 0) + "%)");
    }
}

void testCharacter()
{
    std::puts ("\nCaráter da cauda");
    const double fs = 48000;
    struct Case { std::string name; sala::Params p; double dense; };
    std::vector<Case> cases = { { "quarto", smallRoom(), 0.08 }, { "sala padrão", wetOnly(), 0.12 }, { "catedral", cathedral(), 0.45 } };
    for (auto& c : cases)
    {
        c.p.motion = 20;
        const auto rt = sala::computeRt60 (c.p);
        c.p.early = -36;
        const auto out = run (c.p, impulse (fs, 4.0), fs);
        c.p.early = 0;
        double reached = 0;
        while (reached < 2.0 && 0.25 * (echoDensity (out.l, fs, reached) + echoDensity (out.l, fs, reached + 0.01) + echoDensity (out.r, fs, reached) + echoDensity (out.r, fs, reached + 0.01)) < 0.85)
            reached += 0.005;
        const double start = std::min (1.0, 0.25 * rt[3]);
        const double tone = spectralPeak (out.l, fs, at (fs, start), 32768), loop = repetition (out.l, fs, start, 0.3);
        check (reached < c.dense, c.name + ": densa como ruído após " + num (reached * 1000, 0) + " ms");
        check (tone < 14.0 && loop < 0.3, c.name + ": sem ressonância metálica (pico " + num (tone, 1) + " dB sobre a média, repetição " + num (loop) + ")");
        // Dois microfones a um palmo um do outro: num campo difuso, concordam nos graves e em mais nada.
        const auto agree = [&] (bool lows)
        {
            std::array<dsp::Biquad, 4> f;
            for (std::size_t i = 0; i < 4; ++i)
                if (lows) f[i].lowPass (fs, 150); else f[i].highPass (fs, 1000);
            double both = 0, l = 0, r = 0;
            for (std::size_t i = 0; i < at (fs, start + 1.0); ++i)
            {
                const double x = f[1].process (f[0].process (out.l[i])), y = f[3].process (f[2].process (out.r[i]));
                if (i >= at (fs, start)) { both += x * y; l += x * x; r += y * y; }
            }
            return both / std::sqrt (l * r);
        };
        check (std::fabs (agree (false)) < 0.2 && agree (true) > 0.75, c.name + ": lados iguais nos graves (" + num (agree (true)) + ") e independentes no resto (" + num (agree (false)) + ")");
    }

    // Distâncias parecidas, salas opostas: quando chega a energia e quanto dura.
    const auto centreTime = [&] (const sala::Params& p)
    {
        const auto x = run (p, impulse (fs, 4.0), fs).l;
        double sum = 0, weighted = 0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double e = static_cast<double> (x[i]) * x[i];
            sum += e;
            weighted += e * static_cast<double> (i) / fs;
        }
        return weighted / sum;
    };
    const double little = centreTime (smallRoom()), huge = centreTime (cathedral());
    check (huge > 5 * little, "quarto e catedral bem diferentes (centro da energia: " + num (little * 1000, 0) + " e " + num (huge * 1000, 0) + " ms)");

    // Emenda entre reflexões e cauda: a energia cai sem buraco nem degrau.
    for (auto& c : cases)
    {
        const auto x = run (c.p, impulse (fs, 1.5), fs);
        const double step = c.name == "catedral" ? 0.06 : 0.02;
        double worst = 0, previous = 0;
        for (int k = 0; k < 14; ++k)
        {
            const auto a = at (fs, k * step), b = at (fs, (k + 1) * step);
            const double e = 10 * std::log10 (energy (x.l, a, b) + energy (x.r, a, b) + 1.0e-12);
            if (k > 1) worst = std::max (worst, std::fabs (e - previous));
            previous = e;
        }
        check (worst < 6.0, c.name + ": reflexões emendam na cauda (maior degrau " + num (worst, 1) + " dB)");
    }
}

void testFreeze()
{
    std::puts ("\nFreeze");
    const double fs = 48000;
    for (float motion : { 0.0f, 100.0f })
    {
        auto p = smallRoom();
        p.motion = motion; p.early = -36;
        auto in = noise (fs, 12.0, 0.2);
        for (std::size_t i = at (fs, 1.0); i < at (fs, 8.0); ++i) in.l[i] = in.r[i] = 0.0f; // volta a tocar por cima no fim
        const auto out = run (p, in, fs, 256, [] (double t, sala::Params& q) { q.freeze = t > 0.9 && t < 10.0; if (t > 5) { q.width = 12; q.damping = 100; } });
        const double early = rms (out.l, at (fs, 1.6), at (fs, 2.6)), later = rms (out.l, at (fs, 3.9), at (fs, 4.9)), busy = rms (out.l, at (fs, 8.9), at (fs, 9.9));
        check (std::fabs (toDb (later / early)) < 0.3 && early > 1.0e-3, "motion " + num (motion, 0) + ": nível constante (" + num (toDb (later / early)) + " dB em 2,3 s)");
        // Mudar a sala muda o nível geral, mas a cauda presa não cresce com o que entra.
        const double held = rms (out.l, at (fs, 6.5), at (fs, 7.5));
        check (std::fabs (toDb (busy / held)) < 0.3, "entrada nova não soma na cauda presa (" + num (toDb (busy / held)) + " dB)");
        check (rms (out.l, at (fs, 11.5), at (fs, 12.0)) < 4.0 && peak (out.l) < 8.0, "solta sem disparar");
    }
}

void testDelay()
{
    std::puts ("\nDelay");
    const double fs = 48000;
    auto p = wetOnly();
    p.early = p.late = -36; p.delayOn = true; p.delayTime = 200; p.feedback = 50; p.delayLevel = 0; p.delayTone = 10; p.delayToRoom = 0;
    const auto peakAt = [&] (const Signal& x, double from, double to)
    {
        std::size_t best = at (fs, from);
        for (std::size_t i = best; i < at (fs, to); ++i)
            if (std::fabs (x[i]) > std::fabs (x[best])) best = i;
        return best;
    };
    const auto near = [] (std::size_t a, double b) { return std::fabs (static_cast<double> (a) - b) <= 3.0; };

    p.pingPong = false;
    auto out = run (p, impulse (fs, 1.0), fs);
    const auto one = peakAt (out.l, 0.05, 0.3), two = peakAt (out.l, 0.3, 0.5);
    check (near (one, 9600) && near (two, 19200), "repetições em " + std::to_string (one) + " e " + std::to_string (two) + " amostras (9600 e 19200)");
    const double fall = std::sqrt (energy (out.l, 19000, 21000) / energy (out.l, 9400, 11400));
    check (fall > 0.4 && fall < 0.52, "feedback 50%: segunda repetição a " + num (fall) + " da primeira");

    p.pingPong = true;
    out = run (p, impulse (fs, 1.0), fs);
    const auto side = [&] (std::size_t a) { return 10 * std::log10 ((energy (out.l, a, a + 2000) + 1.0e-12) / (energy (out.r, a, a + 2000) + 1.0e-12)); };
    check (side (9500) > 40 && side (19100) < -40 && side (28700) > 40, "ping-pong alterna esquerda, direita, esquerda");

    const double beats[] = { 2, 1, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
    int good = 0;
    p.pingPong = false; p.feedback = 0;
    for (int k = 1; k <= 7; ++k)
    {
        p.delaySync = k; p.bpm = 97;
        const auto x = run (p, impulse (fs, 1.6), fs).l;
        good += near (peakAt (x, 0.05, 1.5), beats[k - 1] * 60.0 / 97.0 * fs) ? 1 : 0;
    }
    check (good == 7, "sincronizado a 97 bpm: " + std::to_string (good) + "/7 figuras certas");
    p.delaySync = 1; p.bpm = 20;
    check (near (peakAt (run (p, impulse (fs, 4.0), fs).l, 0.1, 3.9), 3 * fs), "6 s não cabem na linha: cai na metade (3 s)");

    p.delaySync = 0; p.delayTime = 100; p.feedback = 95; p.pingPong = true; p.delayTone = 10; p.delayLevel = 6; p.delayToRoom = 100; p.early = p.late = 0;
    out = run (p, noise (fs, 6.0, 1.0), fs);
    const double hot = std::max (peak (out.l), peak (out.r)), a = rms (out.l, at (fs, 4), at (fs, 5)), b = rms (out.l, at (fs, 5), at (fs, 6));
    check (hot < 60 && std::fabs (toDb (b / a)) < 1.0, "95% de feedback com ruído a 0 dB: estável (" + num (toDb (b / a)) + " dB entre 5 e 6 s)");

    // Desvio para a sala: com o nível direto do delay igual, só a sala muda.
    p = wetOnly();
    p.delayOn = true; p.delayTime = 1000; p.feedback = 0; p.delayLevel = 0; p.decay = 25; p.delayTone = 10; p.delayToRoom = 0; p.pingPong = false;
    const auto without = run (p, impulse (fs, 1.4), fs);
    p.delayToRoom = 100;
    const auto with = run (p, impulse (fs, 1.4), fs);
    const double base = rms (without.l, at (fs, 1.02), at (fs, 1.2)), sent = rms (with.l, at (fs, 1.02), at (fs, 1.2)), first = rms (with.l, at (fs, 0.02), at (fs, 0.2));
    check (sent > 3 * base && std::fabs (toDb (sent / first)) < 1.5, "delayToRoom leva a repetição para a sala (" + num (toDb (sent / first)) + " dB do original)");
}

void testMix()
{
    std::puts ("\nMix, cortes e largura");
    const double fs = 48000;
    auto in = noise (fs, 1.0, 0.5);
    for (std::size_t i = 0; i < in.r.size(); ++i) in.r[i] = in.r[in.r.size() - 1 - i] * 0.3f;
    sala::Params p;
    p.mix = 0; p.delayOn = true;
    const auto same = run (p, in, fs);
    check (same.l == in.l && same.r == in.r, "mix 0: saída igual à entrada, bit a bit");

    // Ao voltar de outro valor, chega ao mesmo lugar.
    const auto back = run (p, in, fs, 64, [] (double t, sala::Params& q) { q.mix = t < 0.3 ? 50.0f : 0.0f; });
    bool exact = true;
    for (std::size_t i = at (fs, 0.8); i < in.l.size(); ++i) exact = exact && back.l[i] == in.l[i];
    check (exact, "mix de volta a 0: de novo intacta");

    p.mix = 100; p.lowCut = 1000; p.delayOn = false;
    const auto thin = run (p, sine (fs, 2.0, 125, 0.5), fs).l;
    p.lowCut = 20;
    const auto full = run (p, sine (fs, 2.0, 125, 0.5), fs).l;
    check (toDb (rms (thin, 48000, 96000) / rms (full, 48000, 96000)) < -30, "low cut limpa os graves do efeito");

    p = wetOnly();
    p.stereo = 0;
    const auto mono = run (p, in, fs);
    double side = 0;
    for (std::size_t i = 0; i < mono.l.size(); ++i) side = std::max (side, std::fabs (static_cast<double> (mono.l[i] - mono.r[i])));
    check (side < 1.0e-6, "stereo 0: efeito em mono");

    double lowest = 1.0e9, highest = -1.0e9;
    for (const auto& room : { smallRoom(), wetOnly(), cathedral() })
    {
        const double level = toDb (rms (run (room, noise (fs, 3.0, 0.3), fs).l, 96000, 144000) / rms (noise (fs, 1.0, 0.3).l, 0, 48000));
        lowest = std::min (lowest, level);
        highest = std::max (highest, level);
    }
    check (lowest > -8 && highest < 8, "volume do efeito parecido em salas opostas (" + num (lowest, 1) + " a " + num (highest, 1) + " dB sobre a entrada)");
}

void testMoving()
{
    std::puts ("\nMudanças tocando");
    const double fs = 48000;
    auto base = wetOnly();
    base.motion = 20; base.delayOn = true;
    const auto in = sine (fs, 2.0, 220, 0.4);
    const auto still = run (base, in, fs, 128);
    const double calm = roughness (still.l, at (fs, 0.8), at (fs, 2.0));

    const auto wave = [] (double t, double f) { return static_cast<float> (0.5 + 0.4 * std::sin (2 * dsp::kPi * f * t)); };
    struct Case { std::string name; Automation change; };
    const std::vector<Case> cases = {
        { "arrastar a fonte", [&] (double t, sala::Params& p) { if (t > 0.8) { p.sourceX = wave (t, 0.7); p.sourceY = wave (t, 0.5); } } },
        { "arrastar o microfone 1", [&] (double t, sala::Params& p) { if (t > 0.8) p.listenerX = wave (t, 1.0); } },
        { "arrastar as dimensões", [&] (double t, sala::Params& p) { if (t > 0.8) { p.width = 40 * wave (t, 0.6); p.length = 60 * wave (t, 0.4); p.height = 2 + 18 * wave (t, 0.3); } } },
        { "trocar materiais", [] (double t, sala::Params& p) { p.walls = static_cast<int> (t * 9) % sala::numMaterials; p.floor = static_cast<int> (t * 5) % sala::numMaterials; } },
        { "preDelay e decay", [&] (double t, sala::Params& p) { if (t > 0.8) { p.preDelay = 200 * wave (t, 1); p.decay = 25 + 300 * wave (t, 2); } } },
        { "diffusion", [&] (double t, sala::Params& p) { if (t > 0.8) p.diffusion = 100 * wave (t, 1); } },
        { "low cut", [&] (double t, sala::Params& p) { if (t > 0.8) p.lowCut = 500 * wave (t, 1); } },
        { "high cut", [&] (double t, sala::Params& p) { if (t > 0.8) p.highCut = 15000 * wave (t, 2); } },
        { "tempo do delay e ping-pong", [&] (double t, sala::Params& p) { if (t > 0.8) { p.delayTime = 1000 * wave (t, 1); p.pingPong = std::fmod (t, 0.4) < 0.2; } } },
        { "ligar/desligar delay e freeze", [] (double t, sala::Params& p) { p.delayOn = std::fmod (t, 0.5) < 0.25; p.freeze = std::fmod (t, 0.8) > 0.4; } },
        { "níveis, mix e largura aos saltos", [] (double t, sala::Params& p) { const bool a = std::fmod (t, 0.3) < 0.15; p.early = a ? 6.0f : -36.0f; p.late = a ? -36.0f : 6.0f; p.mix = a ? 100.0f : 20.0f; p.stereo = a ? 150.0f : 0.0f; } },
    };
    for (const auto& c : cases)
    {
        const auto out = run (base, in, fs, 128, c.change);
        const double rough = std::max (roughness (out.l, at (fs, 0.8), at (fs, 2.0)), roughness (out.r, at (fs, 0.8), at (fs, 2.0)));
        // Um seno de 220 Hz tem segunda diferença minúscula; um estalo de 0,01 já apareceria.
        check (rough < calm + 0.006 && peak (out.l) < 4.0, c.name + ": sem estalo (salto " + num (rough, 4) + ", parado " + num (calm, 4) + ")");
    }

    // Arrastar as dimensões não pode apagar a cauda nem fazê-la crescer.
    auto p = wetOnly();
    p.early = -36; p.lowCut = 80;
    auto burst = noise (fs, 2.3, 0.3);
    for (std::size_t i = at (fs, 1.0); i < burst.l.size(); ++i) burst.l[i] = burst.r[i] = 0.0f;
    const auto quiet = run (p, burst, fs, 128);
    const auto dragged = run (p, burst, fs, 128, [] (double t, sala::Params& q) { if (t > 1) q.width = static_cast<float> (8.0 + 0.6 * std::sin (9 * t)); });
    const double drift = toDb (rms (dragged.l, at (fs, 1.8), at (fs, 2.2)) / rms (quiet.l, at (fs, 1.8), at (fs, 2.2)));
    check (std::fabs (drift) < 4.0, "arrastando a largura, a cauda mantém o nível (" + num (drift, 1) + " dB)");
}

void testMics()
{
    std::puts ("\nMicrofones");
    const double fs = 48000;
    namespace mic = sala::mic;
    const auto& ribbon = sala::micInfo (sala::ribbonMic);
    const auto& condenser = sala::micInfo (sala::condenserMic);
    check (std::fabs (mic::pickup (ribbon, 2, 0.0, 2, false)) < 1.0e-9 && std::fabs (mic::pickup (ribbon, 2, -1.0, 2, false) + 1) < 1.0e-9, "fita: surda dos lados, ouve atrás com a fase trocada");
    check (std::fabs (mic::pickup (condenser, 2, 1.0, 2, false) - 1) < 1.0e-9 && std::fabs (mic::pickup (condenser, 2, -1.0, 2, false)) < 0.05, "condensador: ouve a frente e ignora as costas");
    const double near = toDb (mic::pickup (condenser, 0, 1.0, 0.1, true)), far = toDb (mic::pickup (condenser, 0, 1.0, 2.0, true));
    check (near > 6 && near < 14 && far < 0.5, "proximidade em 125 Hz: +" + num (near, 1) + " dB a 10 cm, +" + num (far, 1) + " dB a 2 m");

    // Sem Mic Sound, o seco passa intacto com qualquer microfone; com ele, muda o timbre e nada mais.
    const auto in = noise (fs, 0.6, 0.2);
    double most = 0;
    bool coloured = true, sane = true;
    std::string highs;
    for (int m = 0; m < sala::numMicModels; ++m)
    {
        sala::Params p;
        p.mix = 0; p.micModel = m;
        const auto plain = run (p, in, fs);
        for (std::size_t i = 0; i < in.l.size(); ++i) most = std::max (most, std::fabs (static_cast<double> (plain.l[i]) - in.l[i]));
        p.micSound = true;
        const auto tone = [&] (double f) { return toDb (rms (run (p, sine (fs, 0.4, f, 0.2), fs).l, at (fs, 0.2), at (fs, 0.4)) / (0.2 / std::sqrt (2.0))); };
        const double middle = tone (1000), top = tone (12000), low = tone (60);
        coloured = coloured && (m == sala::omniMic) != (std::max (std::fabs (top - middle), std::fabs (low - middle)) > 0.4);
        sane = sane && std::fabs (middle) < 2 && std::fabs (top) < 15 && std::fabs (low) < 12;
        highs += std::string (highs.empty() ? "" : ", ") + sala::micInfo (m).key + " " + num (low, 1) + "/" + num (middle, 1) + "/" + num (top, 1);
    }
    check (most < 1.0e-7, "Mic Sound desligado: o som direto passa igual com os oito modelos");
    check (coloured && sane, "Mic Sound ligado: cada modelo tem o seu timbre, menos o omni, que é neutro (60 Hz/1 kHz/12 kHz em dB: " + highs + ")");

    // Dois microfones: o mais longe ouve depois; Align junta os dois.
    auto p = wetOnly();
    p.late = -36; p.early = -36; p.lowCut = 20; p.width = 30; p.length = 40; p.height = 15; p.walls = p.floor = p.ceiling = sala::foam;
    p.sourceX = 0.5f; p.sourceY = 0.2f; p.listenerX = 0.5f; p.listenerY = 0.25f;
    p.micModel = sala::omniMic; p.micPan = -100;
    p.more[0] = { true, sala::omniMic, 0.5f, 0.45f, 0, 100 };
    const auto first = [] (const Signal& x) { std::size_t best = 0; for (std::size_t i = 0; i < x.size(); ++i) if (std::fabs (x[i]) > std::fabs (x[best])) best = i; return best; };
    const auto apart = run (p, impulse (fs, 0.2), fs);
    const double wanted = (sala::detail::distance (sala::sourcePosition (p), sala::micPosition (p, 1)) - sala::detail::distance (sala::sourcePosition (p), sala::micPosition (p, 0))) / 343.0;
    const double got = (static_cast<double> (first (apart.r)) - static_cast<double> (first (apart.l))) / fs;
    check (std::fabs (got - wanted) < 3.0e-5, "o microfone longe ouve " + num (got * 1000, 2) + " ms depois (conta: " + num (wanted * 1000, 2) + ")");
    p.micAlign = true;
    const auto together = run (p, impulse (fs, 0.2), fs);
    check (first (together.r) == first (together.l), "Align: os dois ouvem juntos");
    check (peak (apart.l) > 0.1 && peak (apart.r) > 0.1, "cada um no seu lado do pan");

    // Nível: mudo cala; acrescentar microfones não faz o volume disparar.
    auto loud = wetOnly();
    const double one = rms (run (loud, noise (fs, 1.2, 0.2), fs).l, at (fs, 0.6), at (fs, 1.2));
    loud.more[0].on = true;
    const double two = rms (run (loud, noise (fs, 1.2, 0.2), fs).l, at (fs, 0.6), at (fs, 1.2));
    loud.more[1].on = true;
    const double three = rms (run (loud, noise (fs, 1.2, 0.2), fs).l, at (fs, 0.6), at (fs, 1.2));
    check (std::fabs (toDb (two / one)) < 4 && std::fabs (toDb (three / one)) < 4, "2 e 3 microfones: volume parecido (" + num (toDb (two / one), 1) + " e " + num (toDb (three / one), 1) + " dB)");
    loud.micLevel = loud.more[0].level = loud.more[1].level = -36;
    check (peak (run (loud, noise (fs, 0.4, 0.2), fs).l) < 1.0e-9, "todos no mínimo: silêncio");

    // Mexer tocando.
    auto base = wetOnly();
    base.motion = 20;
    const auto note = sine (fs, 1.6, 220, 0.4);
    const auto still = run (base, note, fs, 128);
    const double calm = roughness (still.l, at (fs, 0.6), at (fs, 1.6));
    struct Case { std::string name; Automation change; };
    const std::vector<Case> cases = {
        { "ligar e desligar microfones", [] (double t, sala::Params& q) { q.more[0].on = std::fmod (t, 0.4) < 0.2; q.more[1].on = std::fmod (t, 0.6) < 0.3; } },
        { "trocar de modelo", [] (double t, sala::Params& q) { q.more[0].on = q.micSound = true; q.micModel = static_cast<int> (t * 9) % sala::numMicModels; q.more[0].model = static_cast<int> (t * 7) % sala::numMicModels; } },
        { "Mic Sound e Align", [] (double t, sala::Params& q) { q.more[0].on = true; q.micModel = sala::ribbonMic; q.micSound = std::fmod (t, 0.3) < 0.15; q.micAlign = std::fmod (t, 0.5) < 0.25; } },
        { "arrastar, nível e pan", [] (double t, sala::Params& q) { q.more[0].on = q.more[1].on = true; q.more[0].x = static_cast<float> (0.5 + 0.4 * std::sin (5 * t)); q.more[1].pan = static_cast<float> (100 * std::sin (7 * t)); q.more[1].level = static_cast<float> (-12 + 12 * std::sin (9 * t)); } },
    };
    for (const auto& c : cases)
    {
        const auto out = run (base, note, fs, 128, c.change);
        const double rough = std::max (roughness (out.l, at (fs, 0.6), at (fs, 1.6)), roughness (out.r, at (fs, 0.6), at (fs, 1.6)));
        check (rough < calm + 0.008 && peak (out.l) < 4.0, c.name + ": sem estalo (salto " + num (rough, 4) + ", parado " + num (calm, 4) + ")");
    }

    // Blocos de qualquer tamanho e reset, também com tudo ligado.
    sala::Params full;
    full.mix = 60; full.micSound = true; full.delayOn = true; full.micModel = sala::tubeMic;
    full.more[0].on = full.more[1].on = true;
    const auto source = noise (fs, 0.6, 0.3);
    const auto whole = run (full, source, fs, 512), small = run (full, source, fs, 37);
    double worst = 0;
    for (std::size_t i = 0; i < source.l.size(); ++i) worst = std::max (worst, std::fabs (static_cast<double> (whole.l[i]) - small.l[i]));
    check (worst < 1.0e-5, "três microfones: mesmo resultado com qualquer bloco (" + num (worst * 1.0e6, 2) + "e-6)");
    sala::RoomEngine engine;
    engine.prepare (fs, 256);
    run (full, source, fs, 256, {}, &engine);
    engine.reset();
    check (run (full, source, fs, 256, {}, &engine).l == run (full, source, fs, 256).l, "reset volta ao começo exato");
    engine.reset();
    check (peak (run (full, silence (fs, 0.5), fs, 256, {}, &engine).l) < 1.0e-15, "silêncio entra, silêncio sai");
}

void testRobust()
{
    std::puts ("\nRobustez");
    const double fs = 48000;
    sala::Params p;
    p.delayOn = true; p.feedback = 70; p.motion = 60; p.mix = 60;
    const auto in = noise (fs, 0.9, 0.4);
    const auto change = [] (double t, sala::Params& q) { if (t >= 0.64) q.sourceX = 0.2f; };
    const auto reference = run (p, in, fs, 512);
    double worst = 0;
    for (int block : { 1, 17, 64, 333, 1024 })
    {
        const auto out = run (p, in, fs, block);
        for (std::size_t i = 0; i < in.l.size(); ++i)
            worst = std::max (worst, std::fabs (static_cast<double> (out.l[i] - reference.l[i])));
    }
    const auto a = run (p, in, fs, 512, change), b = run (p, in, fs, 32, change);
    for (std::size_t i = 0; i < in.l.size(); ++i)
        worst = std::max (worst, std::fabs (static_cast<double> (a.l[i] - b.l[i])));
    check (worst < 1.0e-5, "mesmo resultado com blocos de 1 a 1024 (diferença " + num (worst * 1.0e6, 2) + "e-6)");

    // Todos os materiais, nos extremos de tamanho, com queda máxima e modulação.
    bool stable = true;
    double loudest = 0;
    for (double rate : { 44100.0, 192000.0 })
        for (int m = rate > 50000 ? 5 : 0; m < sala::numMaterials; ++m)
        {
            auto q = wetOnly();
            q.walls = q.ceiling = m; q.floor = (m * 4 + 1) % sala::numMaterials;
            q.decay = 400; q.damping = 0; q.motion = 100; q.diffusion = 100; q.early = q.late = 6;
            if (m % 2 == 0) { q.width = 40; q.length = 60; q.height = 20; } else { q.width = q.length = q.height = 2; }
            q.sourceX = q.sourceY = q.listenerX = q.listenerY = m % 3 == 0 ? 0.0f : 0.5f;
            auto s = noise (rate, 0.6, 1.0);
            for (std::size_t i = at (rate, 0.2); i < s.l.size(); ++i) s.l[i] = s.r[i] = 0.0f;
            const auto out = run (q, s, rate, 480);
            loudest = std::max (loudest, peak (out.l));
            const double early = rms (out.l, at (rate, 0.3), at (rate, 0.45)), late = rms (out.l, at (rate, 0.45), at (rate, 0.6));
            stable = stable && late <= early * 1.15 + 1.0e-6;
        }
    check (stable && loudest < 60, "extremos de tamanho, material e queda: sempre decai (pico " + num (loudest, 1) + ")");

    auto bad = noise (fs, 0.5, 0.3);
    bad.l[1000] = std::nanf (""); bad.r[2000] = HUGE_VALF;
    check (peak (run (p, bad, fs).l) < 10 && peak (run (p, bad, fs).r) < 10, "NaN e infinito na entrada não contaminam");

    sala::RoomEngine engine;
    engine.prepare (fs, 256);
    run (p, in, fs, 256, {}, &engine);
    engine.reset();
    const auto again = run (p, in, fs, 256, {}, &engine);
    const auto fresh = run (p, in, fs, 256);
    check (again.l == fresh.l && again.r == fresh.r, "reset volta ao começo exato");
    engine.reset();
    check (peak (run (p, silence (fs, 1.0), fs, 256, {}, &engine).l) < 1.0e-15, "silêncio entra, silêncio sai");
}

void testTelemetry()
{
    std::puts ("\nMedidores");
    const double fs = 48000;
    sala::Params p;
    p.delayOn = true; p.delayTime = 100;
    auto in = silence (fs, 2.4);
    for (int hit = 0; hit < 4; ++hit)
        for (std::size_t i = 0; i < 4800; ++i)
            in.l[at (fs, 0.2 + 0.5 * hit) + i] = in.r[at (fs, 0.2 + 0.5 * hit) + i] = static_cast<float> (0.5 * std::exp (-static_cast<double> (i) / 1200.0) * std::sin (0.05 * static_cast<double> (i)));
    sala::RoomEngine engine;
    engine.prepare (fs, 256);
    run (p, in, fs, 256, {}, &engine);
    const auto& t = engine.telemetry();
    check (t.onsets.load() == 4 && t.onsetLevel.load() > 0.35f && t.onsetLevel.load() < 0.5f, "quatro ataques contados (" + std::to_string (t.onsets.load()) + "), nível " + num (t.onsetLevel.load()));
    engine.reset();
    const unsigned before = t.onsets.load();
    run (p, sine (fs, 2.0, 110, 0.5), fs, 256, {}, &engine);
    check (t.onsets.load() - before == 1, "nota longa conta uma vez só");
    check (std::fabs (t.input.load() - 0.3536f) < 0.02f && t.early.load() > 0.01f && t.late.load() > 0.01f && t.delay.load() > 0.01f,
           "RMS: entrada " + num (t.input.load()) + ", early " + num (t.early.load()) + ", late " + num (t.late.load()) + ", delay " + num (t.delay.load()));
}

void reportCpu()
{
    std::puts ("\nCusto (um núcleo desta máquina; só informativo)");
    for (double fs : { 48000.0, 192000.0 })
        for (int mode = 0; mode < 4; ++mode)
        {
            sala::Params p;
            p.delayOn = true;
            p.micSound = p.more[0].on = p.more[1].on = mode == 3;
            const auto in = mode == 2 ? silence (fs, 0.5) : noise (fs, 0.5, 0.3);
            const auto start = std::chrono::steady_clock::now();
            run (p, in, fs, 256, mode == 1 ? Automation ([] (double t, sala::Params& q) { q.width = static_cast<float> (10 + 5 * std::sin (3 * t)); }) : Automation());
            const double used = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
            std::printf ("      %6.0f Hz, %s: %.1f%% do tempo real\n", fs, mode == 0 ? "parada" : mode == 1 ? "arrastando" : mode == 2 ? "silêncio" : "três microfones com timbre", 100 * used / 0.5);
        }
}
}

int main()
{
    testModel();
    testEarly();
    testOpenAir();
    testDecay();
    testCharacter();
    testFreeze();
    testDelay();
    testMix();
    testMoving();
    testMics();
    testRobust();
    testTelemetry();
    reportCpu();
    std::printf ("\n%s\n", failures == 0 ? "Tudo certo." : (std::to_string (failures) + " falha(s).").c_str());
    return failures == 0 ? 0 : 1;
}
