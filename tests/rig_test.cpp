// Testes da cadeia do Rig, sem JUCE.

#include "../plugins/Rig/RigEngine.h"

#include <cmath>
#include <cstdio>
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

struct Out
{
    std::vector<float> l, r;
};

// Roda o rig sobre uma nota de guitarra simulada; "change" é chamado a cada bloco.
template <typename Fn>
Out render (rig::Settings s, double seconds, Fn&& change)
{
    rig::RigEngine e;
    e.prepare (fs, block);
    e.reset();
    e.setSettings (s); // como no plugin: prepara, zera e aplica os ajustes
    const int total = static_cast<int> (seconds * fs);
    Out out;
    std::vector<float> l (block), r (block);
    long n = 0;
    for (int b = 0; b * block < total; ++b)
    {
        change (e, s, b);
        for (int i = 0; i < block; ++i, ++n)
        {
            const double t = static_cast<double> (n) / fs;
            l[static_cast<std::size_t> (i)] = r[static_cast<std::size_t> (i)] =
                static_cast<float> (0.3 * std::exp (-2.0 * std::fmod (t, 0.5)) * std::sin (2 * dsp::kPi * 110.0 * t));
        }
        e.process (l.data(), r.data(), block);
        out.l.insert (out.l.end(), l.begin(), l.end());
        out.r.insert (out.r.end(), r.begin(), r.end());
    }
    return out;
}

Out render (const rig::Settings& s, double seconds)
{
    return render (s, seconds, [] (rig::RigEngine&, rig::Settings&, int) {});
}

bool sane (const std::vector<float>& x)
{
    for (float v : x)
        if (! std::isfinite (v) || std::fabs (v) > 2.0f)
            return false;
    return true;
}

// Maior salto entre amostras vizinhas (detecta estalos).
float maxJump (const std::vector<float>& x)
{
    float m = 0;
    for (std::size_t i = 1; i < x.size(); ++i)
        m = std::max (m, std::fabs (x[i] - x[i - 1]));
    return m;
}

double difference (const Out& a, const Out& b)
{
    double d = 0;
    for (std::size_t i = 0; i < a.l.size(); ++i)
        d += std::fabs (a.l[i] - b.l[i]);
    return d / static_cast<double> (a.l.size());
}
} // namespace

int main()
{
    std::printf ("-- Rig --\n");

    rig::Settings all;
    all.on = { true, true, true, true, true, true };
    const auto full = render (all, 2.0);
    check (sane (full.l) && sane (full.r), "todos os pedais ligados: estável, sem NaN");

    rig::Settings none;
    none.on = { false, false, false, false, false, false };
    const auto bypass = render (none, 0.5);
    double maxDiff = 0;
    for (std::size_t i = 0; i < bypass.l.size(); ++i)
    {
        const double t = static_cast<double> (i) / fs;
        const double in = 0.3 * std::exp (-2.0 * std::fmod (t, 0.5)) * std::sin (2 * dsp::kPi * 110.0 * t);
        maxDiff = std::max (maxDiff, std::fabs (bypass.l[i] - in));
    }
    check (maxDiff < 1e-6, "tudo desligado: sinal passa intacto");

    rig::Settings swapped = all;
    swapped.order = { rig::mola, rig::eco, rig::dobra, rig::valvula, rig::brasa, rig::faisca };
    const auto reversed = render (swapped, 2.0);
    std::printf ("     diferença média entre ordem normal e invertida: %.4f\n", difference (full, reversed));
    check (difference (full, reversed) > 0.01, "mudar a ordem muda o som");

    rig::Settings bad = all;
    bad.order = { 0, 0, 1, 2, 3, 4 };
    check (sane (render (bad, 0.3).l), "ordem inválida é corrigida, sem travar");

    // Liga e desliga a Brasa várias vezes no meio da nota: sem estalos.
    rig::Settings drive;
    drive.on = { false, true, false, false, false, false };
    const auto toggled = render (drive, 1.0, [] (rig::RigEngine& e, rig::Settings& s, int b)
    {
        if (b % 40 == 20)
        {
            s.on[rig::brasa] = ! s.on[rig::brasa];
            e.setSettings (s);
        }
    });
    const auto steady = render (drive, 1.0);
    std::printf ("     maior salto entre amostras: alternando %.4f, fixo %.4f\n", maxJump (toggled.l), maxJump (steady.l));
    check (maxJump (toggled.l) < maxJump (steady.l) * 1.5 + 0.01, "ligar/desligar não estala");

    // Reordenar com o som rolando: estável.
    const auto moving = render (all, 1.0, [] (rig::RigEngine& e, rig::Settings& s, int b)
    {
        if (b % 50 == 25)
        {
            std::swap (s.order[1], s.order[2]);
            e.setSettings (s);
        }
    });
    check (sane (moving.l) && sane (moving.r), "reordenar durante a execução: estável");

    // Eco + Mola deixam o estéreo diferente nos dois lados.
    double lr = 0;
    for (std::size_t i = 0; i < full.l.size(); ++i)
        lr += std::fabs (full.l[i] - full.r[i]);
    check (lr > 1.0, "saída estéreo (lados diferentes) com Dobra e Mola");

    std::printf ("\n%s\n", failures == 0 ? "Todos os testes passaram." : "Houve falhas.");
    return failures == 0 ? 0 : 1;
}
