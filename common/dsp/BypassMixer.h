#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace dsp
{
// Liga/desliga sem clique: guarda o sinal seco (atrasado para casar com a
// latência do efeito) e faz a passagem gradual em 10 ms.
//   capture() antes do efeito, mix() depois. Até maxBlock amostras por vez.
class BypassMixer
{
public:
    void prepare (double sampleRate, int maxBlock, int latencySamples)
    {
        latency = static_cast<std::size_t> (std::max (0, latencySamples));
        step = static_cast<float> (1.0 / std::max (1.0, 0.010 * sampleRate));
        for (auto& c : channels)
        {
            c.dry.assign (static_cast<std::size_t> (std::max (1, maxBlock)), 0.0f);
            c.history.assign (latency, 0.0f);
        }
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
        {
            std::fill (c.history.begin(), c.history.end(), 0.0f);
            c.pos = 0;
        }
        snapNext = true;
    }

    void capture (const float* const* in, int numChannels, int n)
    {
        for (int ch = 0; ch < std::min (numChannels, 2); ++ch)
        {
            auto& c = channels[static_cast<std::size_t> (ch)];
            for (std::size_t i = 0; i < static_cast<std::size_t> (n); ++i)
            {
                c.dry[i] = in[ch][i];
                if (latency > 0)
                {
                    std::swap (c.dry[i], c.history[c.pos]);
                    c.pos = (c.pos + 1) % latency;
                }
            }
        }
    }

    void mix (float* const* out, int numChannels, int n, bool bypassed)
    {
        const float target = bypassed ? 0.0f : 1.0f;
        if (snapNext)
        {
            wet = target;
            snapNext = false;
        }
        if (! bypassed && wet >= 1.0f)
            return; // efeito ligado: sai exatamente como o motor gerou

        for (std::size_t i = 0; i < static_cast<std::size_t> (n); ++i)
        {
            wet = bypassed ? std::max (0.0f, wet - step) : std::min (1.0f, wet + step);
            for (int ch = 0; ch < std::min (numChannels, 2); ++ch)
            {
                const float dry = channels[static_cast<std::size_t> (ch)].dry[i];
                out[ch][i] = wet <= 0.0f ? dry : dry + wet * (out[ch][i] - dry);
            }
        }
    }

private:
    struct Channel
    {
        std::vector<float> dry, history;
        std::size_t pos = 0;
    };

    std::array<Channel, 2> channels;
    std::size_t latency = 0;
    float wet = 1.0f, step = 0.002f;
    bool snapNext = true;
};
} // namespace dsp
