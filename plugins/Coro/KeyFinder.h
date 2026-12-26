#pragma once

// Descobre o tom da música ouvindo a voz: soma quanto tempo cada nota foi sustentada e
// compara com o perfil dos 24 tons (12 maiores e 12 menores naturais).
//
// push() roda no áudio, sem alocar nem travar; o resto é da janela. Só notas firmes contam:
// deslizes, vibrato aberto e consoantes ficam de fora.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>

#include "CoroParams.h"

namespace coro
{
class KeyFinder
{
public:
    struct Guess { int key = 0, scale = majorScale; double score = -1.0; };

    static constexpr double secondsNeeded = 8.0; // de notas firmes

    void prepare (double secondsBetweenCalls)
    {
        step = secondsBetweenCalls;
        restart();
    }

    // Janela: começa a ouvir do zero.
    void start()
    {
        wanted.store (true);
        listening.store (true);
        heard.store (0.0f);
    }
    void stop() { listening.store (false); }
    bool isListening() const { return listening.load(); }
    double progress() const { return std::min (1.0, static_cast<double> (heard.load()) / secondsNeeded); }

    // Áudio: altura da voz em Hz (0 = sem nota), a intervalos fixos.
    void push (double hz)
    {
        if (wanted.exchange (false))
            restart();
        if (! listening.load (std::memory_order_relaxed))
            return;
        if (hz <= 0.0)
        {
            centre = -1000.0;
            return;
        }
        const double note = 69.0 + 12.0 * std::log2 (hz / 440.0);
        // Média curta: a voz conta quando fica perto dela por pelo menos 60 ms.
        if (std::abs (note - centre) > 0.45)
        {
            centre = note;
            steady = 0.0;
            return;
        }
        centre += std::min (1.0, step / 0.050) * (note - centre);
        steady += step;
        if (steady < 0.060)
            return;
        const double nearest = std::round (centre);
        const double weight = step * std::max (0.0, 1.0 - 2.0 * std::abs (centre - nearest));
        const int pc = ((static_cast<int> (nearest) % 12) + 12) % 12;
        auto& bin = time[static_cast<std::size_t> (pc)];
        bin.store (bin.load (std::memory_order_relaxed) + static_cast<float> (weight), std::memory_order_relaxed);
        heard.store (heard.load (std::memory_order_relaxed) + static_cast<float> (step), std::memory_order_relaxed);
    }

    // Janela: os tons mais prováveis, do melhor para o pior.
    std::array<Guess, 24> guesses() const
    {
        // Peso de cada grau: tônica, quinta e terça na frente; notas de fora do tom contam contra.
        static constexpr double major[12] = { 1.00, -0.60, 0.62, -0.60, 0.86, 0.55, -0.45, 0.90, -0.60, 0.55, -0.45, 0.42 };
        static constexpr double minor[12] = { 1.00, -0.60, 0.62, 0.86, -0.60, 0.55, -0.60, 0.90, 0.48, -0.45, 0.55, -0.20 };
        std::array<double, 12> amount {};
        double sum = 0.0;
        for (std::size_t i = 0; i < 12; ++i)
        {
            amount[i] = std::sqrt (std::max (0.0, static_cast<double> (time[i].load())));
            sum += amount[i];
        }
        std::array<Guess, 24> all {};
        for (std::size_t g = 0; g < all.size(); ++g)
        {
            const int k = static_cast<int> (g % 12);
            const bool isMinor = g >= 12;
            double score = 0.0;
            for (int degree = 0; degree < 12; ++degree)
                score += amount[static_cast<std::size_t> ((k + degree) % 12)] * (isMinor ? minor : major)[degree];
            all[g] = { k, isMinor ? static_cast<int> (minorScale) : static_cast<int> (majorScale), sum > 0.0 ? score / sum : -1.0 };
        }
        std::stable_sort (all.begin(), all.end(), [] (const Guess& a, const Guess& b) { return a.score > b.score; });
        return all;
    }

private:
    void restart()
    {
        for (auto& t : time)
            t.store (0.0f);
        heard.store (0.0f);
        centre = -1000.0;
        steady = 0.0;
    }

    double step = 0.0013, centre = -1000.0, steady = 0.0;
    std::array<std::atomic<float>, 12> time {};
    std::atomic<float> heard { 0.0f };
    std::atomic<bool> listening { false }, wanted { false };
};
} // namespace coro
