// Testes do motor do Dobra, sem JUCE.
// Compila com: c++ -std=c++17 -O2 -I src tests/engine_test.cpp -o engine_test

#include "DoublerEngine.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK  " : "FALHOU", what);
    if (! ok)
        ++failures;
}

// Frequência média pela fase: demodula em torno de uma referência, acompanha
// a fase bloco a bloco (desembrulhada) e mede quanto ela andou no total.
// Mais confiável que contar cruzamentos de zero quando a amplitude oscila.
double measureFrequency (const std::vector<float>& x, double sampleRate, double reference)
{
    const int blockLen = static_cast<int> (sampleRate / reference); // ~1 período
    double previous = 0.0, unwrapped = 0.0, firstPhase = 0.0;
    bool started = false;
    int blocks = 0;
    for (std::size_t start = 0; start + blockLen <= x.size(); start += blockLen, ++blocks)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < blockLen; ++i)
        {
            const double n = static_cast<double> (start + i);
            const double w = 2.0 * dobra::kPi * reference * n / sampleRate;
            re += x[start + i] * std::cos (w);
            im -= x[start + i] * std::sin (w);
        }
        const double ph = std::atan2 (im, re);
        if (! started) { firstPhase = unwrapped = previous = ph; started = true; continue; }
        double d = ph - previous;
        while (d > dobra::kPi)  d -= 2.0 * dobra::kPi;
        while (d < -dobra::kPi) d += 2.0 * dobra::kPi;
        unwrapped += d;
        previous = ph;
    }
    const double seconds = static_cast<double> ((blocks - 1) * blockLen) / sampleRate;
    return reference + (unwrapped - firstPhase) / (2.0 * dobra::kPi * seconds);
}

struct Result
{
    std::vector<float> left, right;
};

Result run (const dobra::Params& p, double sampleRate, double freq, double seconds, bool monoInput)
{
    dobra::DoublerEngine engine;
    engine.prepare (sampleRate);
    engine.setParams (p);

    const int total = static_cast<int> (seconds * sampleRate);
    const int block = 256;
    std::vector<float> inL (block), inR (block), outL (block), outR (block);
    Result r;
    long n = 0;
    for (int start = 0; start < total; start += block)
    {
        for (int i = 0; i < block; ++i, ++n)
            inL[i] = inR[i] = 0.5f * static_cast<float> (std::sin (2.0 * dobra::kPi * freq * n / sampleRate));
        engine.process (inL.data(), monoInput ? nullptr : inR.data(), outL.data(), outR.data(), block);
        r.left.insert (r.left.end(), outL.begin(), outL.end());
        r.right.insert (r.right.end(), outR.begin(), outR.end());
    }
    return r;
}

std::vector<float> tail (const std::vector<float>& x, double sampleRate, double skipSeconds)
{
    return { x.begin() + static_cast<long> (skipSeconds * sampleRate), x.end() };
}

bool allFinite (const std::vector<float>& x, float limit)
{
    for (float v : x)
        if (! std::isfinite (v) || std::fabs (v) > limit)
            return false;
    return true;
}
} // namespace

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("\n-- taxa de amostragem %.0f Hz --\n", sr);

        dobra::Params wetOnly;
        wetOnly.detuneCents = 10.0f;
        wetOnly.motion = 0.0f;
        wetOnly.mix = 1.0f;
        wetOnly.lowCutHz = 20.0f;
        wetOnly.highCutHz = 20000.0f;

        // A troca entre as duas leituras se repete a cada janela / (razão - 1).
        // Mede-se um número inteiro desses ciclos para a média ser exata.
        const double windowSec = dobra::DoublerEngine::kWindowMs / 1000.0;
        const double ratioUp = std::pow (2.0, 10.0 / 1200.0);
        const double cycle = windowSec / (ratioUp - 1.0);

        // 1) Frequência em que cada salto de leitura é um número inteiro de
        //    períodos (8 períodos por janela): aqui o deslocamento é exato.
        {
            const double f = 8.0 / windowSec;
            auto r = run (wetOnly, sr, f, 1.0 + 2.0 * cycle, true);
            const double fl = measureFrequency (tail (r.left, sr, 1.0), sr, f);
            const double fr = measureFrequency (tail (r.right, sr, 1.0), sr, f);
            std::printf ("     %.2f Hz -> esquerda %.4f (esperado %.4f), direita %.4f (esperado %.4f)\n",
                         f, fl, f * ratioUp, fr, f / ratioUp);
            check (std::fabs (fl - f * ratioUp) < 0.005, "esquerda sobe exatamente 10 cents");
            check (std::fabs (fr - f / ratioUp) < 0.005, "direita desce exatamente 10 cents");
        }

        // 2) Nota qualquer (Lá, 220 Hz): o salto fracionário de fase em cada
        //    troca desvia a média no máximo (razão - 1) / janela Hz.
        const double f = 220.0;
        auto r = run (wetOnly, sr, f, 1.0 + 2.0 * cycle, true);
        const double fl = measureFrequency (tail (r.left, sr, 1.0), sr, f);
        const double fr = measureFrequency (tail (r.right, sr, 1.0), sr, f);
        const double bound = (ratioUp - 1.0) / windowSec;
        std::printf ("     %.2f Hz -> esquerda %.3f (ideal %.3f), direita %.3f (ideal %.3f), limite +-%.3f Hz\n",
                     f, fl, f * ratioUp, fr, f / ratioUp, bound);
        check (std::fabs (fl - f * ratioUp) <= bound, "esquerda sobe ~10 cents (dentro do limite teórico)");
        check (std::fabs (fr - f / ratioUp) <= bound, "direita desce ~10 cents (dentro do limite teórico)");
        check (allFinite (r.left, 1.0f) && allFinite (r.right, 1.0f), "sem NaN e sem picos acima de 0 dBFS");

        dobra::Params dry = wetOnly;
        dry.mix = 0.0f;
        auto d = run (dry, sr, 440.0, 1.0, false);
        float maxDiff = 0.0f;
        for (std::size_t i = 0; i < d.left.size(); ++i)
        {
            const float in = 0.5f * static_cast<float> (std::sin (2.0 * dobra::kPi * 440.0 * i / sr));
            maxDiff = std::max ({ maxDiff, std::fabs (d.left[i] - in), std::fabs (d.right[i] - in) });
        }
        check (maxDiff < 1e-5f, "mix 0% devolve o sinal original intacto");

        dobra::Params mono = wetOnly;
        mono.width = 0.0f;
        auto m = run (mono, sr, 330.0, 2.0, true);
        float sideMax = 0.0f;
        for (std::size_t i = 0; i < m.left.size(); ++i)
            sideMax = std::max (sideMax, std::fabs (m.left[i] - m.right[i]));
        check (sideMax < 1e-5f, "largura 0% fica mono");

        dobra::Params moving = wetOnly;
        moving.motion = 1.0f;
        moving.delayMs = 40.0f;
        moving.detuneCents = 25.0f;
        auto mv = run (moving, sr, 82.4, 4.0, true); // Mi grave
        check (allFinite (mv.left, 1.0f) && allFinite (mv.right, 1.0f), "valores extremos (atraso e movimento no máximo) estáveis");
    }

    std::printf ("\n%s\n", failures == 0 ? "Todos os testes passaram." : "Houve falhas.");
    return failures == 0 ? 0 : 1;
}
