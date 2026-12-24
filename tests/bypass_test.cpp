// Bypass dos pedais avulsos: sem clique, e alinhado com a latência do efeito.
#include "../common/dsp/BypassMixer.h"

#include <cstdio>

int main()
{
    int failures = 0;
    auto check = [&] (bool ok, const char* what) {
        std::printf ("%s %s\n", ok ? "OK    " : "FALHOU", what);
        failures += ok ? 0 : 1;
    };

    constexpr int block = 64, latency = 4;
    dsp::BypassMixer mixer;
    mixer.prepare (48000.0, block, latency);

    // "Efeito" de teste: o próprio sinal com o dobro do volume e 4 amostras de atraso.
    auto dry = [] (int n) { return n < 0 ? 0.0f : 0.3f * std::sin (0.03f * static_cast<float> (n)); };
    bool onExact = true, offExact = true;
    float maxJump = 0.0f, last = 0.0f;
    for (int b = 0; b < 90; ++b)
    {
        const bool bypassed = b >= 30 && b < 60;
        float buf[2][block];
        float* data[] { buf[0], buf[1] };
        for (int i = 0; i < block; ++i)
            buf[0][i] = buf[1][i] = dry (b * block + i);
        mixer.capture (data, 2, block);
        for (int i = 0; i < block; ++i)
            buf[0][i] = buf[1][i] = 2.0f * dry (b * block + i - latency);
        mixer.mix (data, 2, block, bypassed);

        for (int i = 0; i < block; ++i)
        {
            const float d = dry (b * block + i - latency);
            if (b < 30 || b >= 80) onExact = onExact && buf[0][i] == 2.0f * d;
            if (b >= 50 && b < 60) offExact = offExact && buf[0][i] == d && buf[1][i] == d;
            maxJump = std::max (maxJump, std::abs (buf[0][i] - last));
            last = buf[0][i];
        }
    }
    std::printf ("maior salto entre amostras: %.4f\n", static_cast<double> (maxJump));
    check (onExact, "ligado: o efeito passa intacto");
    check (offExact, "bypass: sinal seco alinhado com a latencia");
    check (maxJump < 0.021f, "ligar e desligar nao da clique"); // o proprio sinal salta 0.018
    return failures == 0 ? 0 : 1;
}
