// Testes do motor do Rig 2, sem JUCE.

#include "../plugins/Rig2/Rig2Engine.h"

#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <random>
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

constexpr double fs = 48000.0 * 4;
constexpr int block = 512;
using Buffer = std::vector<float>;
struct Out { Buffer l, r; };

const char* headNames[] = { "Original", "American", "British", "Modern", "Boutique" };

// Notas de guitarra: um acorde e depois notas soltas (cordas simuladas).
Buffer guitar (double seconds, double peak = 0.3)
{
    Buffer out (static_cast<std::size_t> (fs * seconds));
    std::mt19937 random (3);
    std::uniform_real_distribution<double> noise (-1, 1);
    const double notes[] = { 82.4, 110, 146.8, 196, 246.9, 329.6, 164.8, 220 };
    const double soft = 1 - std::exp (-2 * dsp::kPi * 1100 / fs), loss = std::exp (-2 * dsp::kPi * 6000 / fs);
    int k = 0;
    for (double t = 0; t < seconds; t += 0.5, ++k)
        for (int q = 0; q < (k % 4 == 0 ? 4 : 1); ++q)
        {
            std::vector<double> string (static_cast<std::size_t> (fs / notes[(k + q) % 8]));
            double low = 0, last = 0;
            for (auto& v : string)
                v = low += soft * (noise (random) - low);
            const auto start = static_cast<std::size_t> (t * fs);
            for (std::size_t i = 0; i < static_cast<std::size_t> (1.5 * fs) && start + i < out.size(); ++i)
            {
                auto& s = string[i % string.size()];
                out[start + i] += static_cast<float> (s);
                s = last = 0.996 * ((1 - loss) * s + loss * last);
            }
        }
    float top = 0;
    for (float v : out)
        top = std::max (top, std::fabs (v));
    for (float& v : out)
        v *= static_cast<float> (peak / top);
    return out;
}

Buffer sine (double hz, double seconds, double level)
{
    Buffer out (static_cast<std::size_t> (fs * seconds));
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = static_cast<float> (level * std::sin (2 * dsp::kPi * hz * static_cast<double> (i) / fs));
    return out;
}

using Change = std::function<void (rig2::Rig2Engine&, rig2::Settings&, int)>;

Out run (rig2::Settings s, Buffer left, Buffer right, const Change& change = {})
{
    auto e = std::make_unique<rig2::Rig2Engine>();
    e->prepare (fs, block);
    e->setSettings (s);
    for (std::size_t i = 0; i + block <= left.size(); i += block)
    {
        if (change)
            change (*e, s, static_cast<int> (i / block));
        e->process (&left[i], &right[i], block);
    }
    left.resize (left.size() / block * block);
    right.resize (left.size());
    return { std::move (left), std::move (right) };
}

Out run (const rig2::Settings& s, const Buffer& in, const Change& change = {}) { return run (s, in, in, change); }

bool sane (const Buffer& x)
{
    for (float v : x)
        if (! std::isfinite (v) || std::fabs (v) > 4.0f)
            return false;
    return true;
}

double rmsDb (const Buffer& x, std::size_t from = 0, std::size_t to = 0)
{
    double e = 0;
    to = to == 0 ? x.size() : to;
    for (std::size_t i = from; i < to; ++i)
        e += static_cast<double> (x[i]) * x[i];
    return 10 * std::log10 (e / static_cast<double> (to - from) + 1e-20);
}

// Estalo: energia acima de 14 kHz em janelas curtas, a pior do trecho (o alto-falante não chega lá).
double worstClick (const Buffer& x)
{
    dsp::Biquad a, b;
    a.highPass (fs, 14000);
    b.highPass (fs, 14000);
    double worst = 0, e = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double y = b.process (a.process (x[i]));
        e += y * y;
        if (i % 256 == 255)
        {
            if (i > static_cast<std::size_t> (0.05 * fs))
                worst = std::max (worst, std::sqrt (e / 256));
            e = 0;
        }
    }
    return worst;
}

// Resposta em dB da caixa numa frequência, com sinal fraco (o cone não comprime).
double cabDb (const rig2::CabSettings& s, double hz)
{
    rig2::Cabinet c;
    c.prepare (fs);
    c.select (s);
    std::complex<double> sum = 0;
    const int total = static_cast<int> (0.4 * fs), from = total / 2;
    for (int i = 0; i < total; ++i)
    {
        const double w = 2 * dsp::kPi * hz * i / fs, y = c.process (0.001 * std::sin (w));
        if (i >= from)
            sum += y * std::polar (1.0, -w) * (0.5 - 0.5 * std::cos (2 * dsp::kPi * (i - from) / (total - from)));
    }
    return 20 * std::log10 (std::abs (sum) * 4 / (total - from) / 0.001 + 1e-12);
}

rig2::Settings only (std::initializer_list<int> units)
{
    rig2::Settings s;
    s.on = {};
    for (int u : units)
        s.on[static_cast<std::size_t> (u)] = true;
    return s;
}

void testChain()
{
    const auto in = guitar (2.0);
    const auto none = run (only ({}), in);
    double worst = 0;
    for (std::size_t i = 0; i < none.l.size(); ++i)
        worst = std::max (worst, static_cast<double> (std::fabs (none.l[i] - in[i])));
    check (worst < 1e-6, "tudo desligado: sinal passa intacto");

    auto all = only ({ 0, 1, 2, 3, 4, 5, 6 });
    all.gate = 3;
    const auto full = run (all, in);
    check (sane (full.l) && sane (full.r), "os sete blocos ligados: estavel");

    auto swapped = all;
    swapped.order = { 6, 5, 4, 3, 2, 1, 0 };
    const auto reversed = run (swapped, in);
    double d = 0;
    for (std::size_t i = 0; i < full.l.size(); ++i)
        d += std::fabs (full.l[i] - reversed.l[i]);
    check (d / static_cast<double> (full.l.size()) > 0.01, "mudar a ordem muda o som");
    auto bad = all;
    bad.order = { 0, 0, 1, 2, 3, 4, 5 };
    check (sane (run (bad, guitar (0.3)).l), "ordem invalida e corrigida");

    // Calcular um lado só não pode mudar o resultado: o lado direito difere só no fim.
    for (int u : { rig2::fuzz, rig2::drive, rig2::amp, rig2::echo })
    {
        auto other = in;
        for (std::size_t i = in.size() / 2; i < in.size(); ++i)
            other[i] *= 0.7f;
        const auto a = run (only ({ u }), in), b = run (only ({ u }), in, other), c = run (only ({ u }), other);
        check (a.l == a.r && a.l == b.l && c.l == b.r, "um lado so quando sao iguais, sem mudar o som: bloco " + std::to_string (u));
    }
}

void testSwitching()
{
    const auto in = guitar (2.0);
    const auto s = only ({ rig2::comp, rig2::drive, rig2::amp });
    // Referência: o pior trecho entre as opções fixas que a troca percorre.
    const auto compare = [&] (const char* what, int choices, const std::function<void (rig2::Settings&, int)>& set) {
        double steady = 0;
        for (int c = 0; c < choices; ++c)
        {
            auto fixed = s;
            set (fixed, c);
            steady = std::max (steady, worstClick (run (fixed, in).l));
        }
        auto start = s;
        set (start, 0);
        const auto moving = run (start, in, [&] (rig2::Rig2Engine& e, rig2::Settings& now, int b) {
            if (b % 37 == 20)
            {
                set (now, (b / 37) % choices);
                e.setSettings (now);
            }
        });
        const double clicks = worstClick (moving.l);
        char text[160];
        std::snprintf (text, sizeof text, "trocar %s com o som tocando: sem estalo (%.5f, parado %.5f)", what, clicks, steady);
        check (sane (moving.l) && clicks < steady * 1.5 + 2e-4, text);
    };
    compare ("cabecote", 5, [] (rig2::Settings& x, int c) { x.amp.head = c; });
    compare ("canal", 3, [] (rig2::Settings& x, int c) { x.amp.head = rig2::british; x.amp.channel = c; });
    compare ("caixa", 5, [] (rig2::Settings& x, int c) { x.amp.cab.model = c; });
    compare ("microfone", 4, [] (rig2::Settings& x, int c) { x.amp.cab.mic = c; });
    compare ("posicao e distancia", 3, [] (rig2::Settings& x, int c) { x.amp.cab.position = 0.5f * static_cast<float> (c); x.amp.cab.distance = 1.0f + 30.0f * static_cast<float> (c); });
    compare ("caixa ligada ou nao", 2, [] (rig2::Settings& x, int c) { x.amp.cabOn = c == 0; });
    compare ("amplificador ligado ou nao", 2, [] (rig2::Settings& x, int c) { x.on[rig2::amp] = c == 0; });
    compare ("tipo de compressor", 3, [] (rig2::Settings& x, int c) { x.comp.mode = c; });
}

void testHeads()
{
    const auto in = guitar (2.5);
    std::vector<Buffer> crunch;
    double low = 100, high = -100;
    for (int h = 0; h < rig2::numHeads; ++h)
        for (int c = 0; c < 3; ++c)
        {
            auto s = only ({ rig2::amp });
            s.amp.head = h;
            s.amp.channel = c;
            auto out = run (s, in).l;
            const double db = rmsDb (out);
            low = std::min (low, db);
            high = std::max (high, db);
            if (! sane (out))
                check (false, std::string ("estavel: ") + headNames[h]);
            if (c == 1)
                crunch.push_back (std::move (out));
        }
    std::printf ("     volume dos 15 canais: de %.1f a %.1f dB\n", low, high);
    check (high - low < 6.5, "cabecotes e canais em volume parecido (o Clean um pouco abaixo, com folga)");

    // Cada um com o seu timbre: diferença de energia por faixa, depois de igualar o volume.
    const auto bands = [] (const Buffer& x) {
        std::vector<double> e;
        for (double hz : { 120.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0 })
        {
            dsp::Biquad lo, hi;
            hi.highPass (fs, hz / 1.41);
            lo.lowPass (fs, hz * 1.41);
            Buffer y (x.size());
            for (std::size_t i = 0; i < x.size(); ++i)
                y[i] = static_cast<float> (lo.process (hi.process (x[i])));
            e.push_back (rmsDb (y) - rmsDb (x));
        }
        return e;
    };
    double closest = 100;
    for (std::size_t a = 0; a < crunch.size(); ++a)
        for (std::size_t b = 0; b < a; ++b)
        {
            const auto x = bands (crunch[a]), y = bands (crunch[b]);
            double most = 0;
            for (std::size_t i = 0; i < x.size(); ++i)
                most = std::max (most, std::fabs (x[i] - y[i]));
            closest = std::min (closest, most);
        }
    std::printf ("     menor diferenca entre dois cabecotes: %.1f dB em alguma faixa\n", closest);
    check (closest > 1.5, "nenhum cabecote repete o outro");

    // Mais ganho, menos dinâmica: o canal limpo acompanha a palheta, o Lead segura.
    for (int h = 1; h < rig2::numHeads; ++h)
    {
        const auto change = [&] (int channel) {
            auto s = only ({ rig2::amp });
            s.amp.head = h;
            s.amp.channel = channel;
            s.amp.knobs.gain = channel == 0 ? 3.0f : 6.0f;
            return rmsDb (run (s, sine (220, 0.4, 0.2)).l, 20000) - rmsDb (run (s, sine (220, 0.4, 0.02)).l, 20000);
        };
        const double clean = change (0), lead = change (2);
        check (clean > 14.0 && lead < 6.0, std::string (headNames[h]) + ": 20 dB a menos na palheta viram "
                                               + std::to_string (static_cast<int> (std::lround (clean))) + " no Clean e " + std::to_string (static_cast<int> (std::lround (lead))) + " no Lead");
    }

    // Os controles de tom são um circuito passivo: nunca aumentam, e o meio não é plano.
    auto stack = rig2::HeadCircuit::makeStack (rig2::american, fs, 5, 5, 5);
    const auto at = [&] (double hz) {
        stack.reset();
        double e = 0;
        for (int i = 0; i < 96000; ++i)
        {
            const double y = stack.process (std::sin (2 * dsp::kPi * hz * i / fs));
            if (i >= 48000)
                e += y * y;
        }
        return 10 * std::log10 (e / 24000);
    };
    const double b = at (80), m = at (450), t = at (5000);
    std::printf ("     controles de tom do American em 5: 80 Hz %.1f, 450 Hz %.1f, 5 kHz %.1f dB\n", b, m, t);
    check (b < 0 && t < 0 && m < b - 5 && m < t - 5, "controles de tom: medios recuados, como no circuito");
}

void testCabinet()
{
    rig2::CabSettings s;
    s.position = 0;
    const double centre = cabDb (s, 4000) - cabDb (s, 300);
    s.position = 1;
    const double edge = cabDb (s, 4000) - cabDb (s, 300);
    std::printf ("     4 kHz contra 300 Hz: centro %.1f dB, borda %.1f dB\n", centre, edge);
    check (centre - edge > 6.0, "microfone na borda do cone soa mais escuro");

    s = {};
    s.mic = rig2::ribbonClose;
    s.distance = 2;
    const double near = cabDb (s, 110) - cabDb (s, 700);
    s.distance = 60;
    const double far = cabDb (s, 110) - cabDb (s, 700);
    std::printf ("     graves da fita: a 2 cm %.1f dB, a 60 cm %.1f dB\n", near, far);
    check (near - far > 4.0, "de perto a fita ganha graves (proximidade)");

    for (int m = 0; m < rig2::numCabs; ++m)
    {
        s = {};
        s.model = m;
        const double body = cabDb (s, 1000);
        check (cabDb (s, 12000) < body - 18 && cabDb (s, 35) < body - 8, "caixa " + std::to_string (m) + ": corta graves fundos e agudos como um alto-falante");
    }
}

void testComp()
{
    for (int mode = 0; mode < 3; ++mode)
    {
        auto s = only ({ rig2::comp });
        s.comp.mode = mode;
        s.comp.sustain = 0.7f;
        const double loud = rmsDb (run (s, sine (220, 1.5, 0.5)).l, 200000), quiet = rmsDb (run (s, sine (220, 1.5, 0.05)).l, 200000);
        check (loud - quiet < 14.0 && loud - quiet > 0.5, "compressor " + std::to_string (mode) + ": 20 dB na entrada viram " + std::to_string (static_cast<int> (std::lround (loud - quiet))));
    }
}

void testGate()
{
    auto s = only ({ rig2::amp });
    s.amp.head = rig2::modern;
    s.amp.channel = 2;
    std::mt19937 random (5);
    std::normal_distribution<float> hiss (0.0f, 0.0002f);
    auto in = guitar (1.0);
    in.resize (static_cast<std::size_t> (2.0 * fs), 0.0f);
    for (float& v : in)
        v += hiss (random);
    const auto from = static_cast<std::size_t> (1.6 * fs);
    // O gate precisa de silêncio de verdade no fim: corta as cordas.
    for (std::size_t i = static_cast<std::size_t> (1.2 * fs); i < in.size(); ++i)
        in[i] = hiss (random);
    const double open = rmsDb (run (s, in).l, from);
    s.gate = 5;
    const auto gated = run (s, in).l;
    std::printf ("     chiado do Lead parado: %.0f dB sem gate, %.0f com gate\n", open, rmsDb (gated, from));
    check (rmsDb (gated, from) < open - 40, "gate cala o chiado");
    s.gate = 0;
    const auto free = run (s, in).l;
    check (std::fabs (rmsDb (gated, 0, static_cast<std::size_t> (fs)) - rmsDb (free, 0, static_cast<std::size_t> (fs))) < 0.3, "gate nao mexe nas notas");
}

// O cabeçote Original é o do Válvula: as três partes somadas têm de dar o mesmo som.
void testOriginal()
{
    valvula::AmpEngine whole, parts;
    whole.prepare (fs);
    parts.prepare (fs);
    bool same = true;
    for (float v : guitar (0.5))
    {
        const double x = parts.processHead (v);
        same = same && whole.process (v) == parts.finish (parts.processCabinet (x), x);
    }
    check (same, "Valvula em partes soa igual ao inteiro");
}

void testCpu()
{
    auto s = only ({ 0, 1, 2, 3, 4, 5, 6 });
    s.amp.head = rig2::modern;
    s.amp.channel = 2;
    const auto in = guitar (2.0);
    for (bool stereo : { false, true })
    {
        auto right = in;
        if (stereo)
            right[0] += 0.001f;
        const auto start = std::chrono::steady_clock::now();
        run (s, in, right);
        std::printf ("     tudo ligado, %s: %.1f%% do tempo real\n", stereo ? "estereo" : "mono", std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 2 * 100);
    }
}
} // namespace

int main()
{
    std::printf ("-- Rig 2 --\n");
    testChain();
    testSwitching();
    testHeads();
    testCabinet();
    testComp();
    testGate();
    testOriginal();
    testCpu();
    std::printf ("\n%s\n", failures == 0 ? "Tudo certo." : "Houve falhas.");
    return failures == 0 ? 0 : 1;
}
