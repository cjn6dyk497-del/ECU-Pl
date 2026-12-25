#pragma once

// Rig - cadeia de pedais completa num só processador, em qualquer ordem:
// Faísca, Brasa, Válvula (amp), Dobra, Eco e Mola.
//
// - A ordem é uma permutação dos 6 pedais e pode mudar a qualquer momento.
// - Ligar/desligar um pedal faz uma transição de 10 ms (sem estalo).
// - Pedal desligado e já silenciado não gasta processamento.
// - Processa estéreo "in place". Sem dependência do JUCE.

#include <array>
#include <vector>

#include "../Brasa/OverdriveEngine.h"
#include "../Dobra/DoublerEngine.h"
#include "../Eco/DelayEngine.h"
#include "../Faisca/FuzzEngine.h"
#include "../Mola/SpringEngine.h"
#include "../Valvula/AmpEngine.h"

namespace rig
{

enum Pedal { faisca = 0, brasa, valvula, dobra, eco, mola, numPedals };

using Order = std::array<int, numPedals>;

inline Order defaultOrder() { return { faisca, brasa, valvula, dobra, eco, mola }; }

inline bool isValidOrder (const Order& o)
{
    std::array<bool, numPedals> seen {};
    for (int p : o)
    {
        if (p < 0 || p >= numPedals || seen[static_cast<std::size_t> (p)])
            return false;
        seen[static_cast<std::size_t> (p)] = true;
    }
    return true;
}

struct Settings
{
    faisca::Params faisca;
    brasa::Params brasa;
    valvula::Params valvula;
    dobra::Params dobra;
    eco::Params eco;
    mola::Params mola;
    std::array<bool, numPedals> on { false, true, true, false, true, true };
    Order order = defaultOrder();
};

class RigEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        maxBlock = maxBlockSize;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto c = static_cast<std::size_t> (ch);
            fuzz[c].prepare (fs);
            drive[c].prepare (fs);
            amp[c].prepare (fs);
            delay[c].prepare (fs);
            spring[c].prepare (fs, ch);
        }
        doubler.prepare (fs);
        for (auto& d : dryL) d.assign (static_cast<std::size_t> (maxBlock), 0.0f);
        for (auto& d : dryR) d.assign (static_cast<std::size_t> (maxBlock), 0.0f);
        fadeStep = 1.0 / (0.01 * fs);
        applySettings();
        snapGains();
        snapOnNextSettings = true;
    }

    void reset()
    {
        for (auto& e : fuzz) e.reset();
        for (auto& e : drive) e.reset();
        for (auto& e : amp) e.reset();
        for (auto& e : delay) e.reset();
        for (auto& e : spring) e.reset();
        doubler.reset();
        applySettings();
        snapGains();
        snapOnNextSettings = true;
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        if (! isValidOrder (settings.order))
            settings.order = defaultOrder();
        applySettings();
        if (snapOnNextSettings)
        {
            // primeiro ajuste depois de preparar/zerar vale na hora, sem transição
            snapGains();
            snapOnNextSettings = false;
        }
    }

    const Settings& getSettings() const { return settings; }

    // n <= maxBlock
    void process (float* left, float* right, int n)
    {
        for (int p : settings.order)
            processPedal (p, left, right, n);
    }

private:
    void snapGains()
    {
        for (std::size_t p = 0; p < numPedals; ++p)
            gain[p] = settings.on[p] ? 1.0 : 0.0;
    }

    void applySettings()
    {
        for (auto& e : fuzz) e.setParams (settings.faisca);
        for (auto& e : drive) e.setParams (settings.brasa);
        for (auto& e : amp) e.setParams (settings.valvula);
        for (auto& e : delay) e.setParams (settings.eco);
        for (auto& e : spring) e.setParams (settings.mola);
        doubler.setParams (settings.dobra);
    }

    template <typename Engine>
    static void runMono (std::array<Engine, 2>& engines, float* left, float* right, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            left[i] = engines[0].process (left[i]);
            right[i] = engines[1].process (right[i]);
        }
    }

    void processPedal (int pedal, float* left, float* right, int n)
    {
        const auto p = static_cast<std::size_t> (pedal);
        const double target = settings.on[p] ? 1.0 : 0.0;
        double g = gain[p];

        if (g == 0.0 && target == 0.0)
            return; // desligado e silenciado: não processa

        const bool fading = g != target;
        if (fading)
        {
            std::copy (left, left + n, dryL[0].begin());
            std::copy (right, right + n, dryR[0].begin());
        }

        switch (pedal)
        {
            case faisca:  runMono (fuzz, left, right, n); break;
            case brasa:   runMono (drive, left, right, n); break;
            case valvula: runMono (amp, left, right, n); break;
            case eco:     runMono (delay, left, right, n); break;
            case mola:    runMono (spring, left, right, n); break;
            case dobra:   doubler.process (left, right, left, right, n); break;
            default: break;
        }

        if (fading)
        {
            for (int i = 0; i < n; ++i)
            {
                g += target > g ? fadeStep : -fadeStep;
                g = std::clamp (g, 0.0, 1.0);
                const auto k = static_cast<std::size_t> (i);
                left[i]  = static_cast<float> (dryL[0][k] + g * (left[i] - dryL[0][k]));
                right[i] = static_cast<float> (dryR[0][k] + g * (right[i] - dryR[0][k]));
            }
            gain[p] = g;
        }
    }

    Settings settings;
    double fs = 48000.0, fadeStep = 0.001;
    int maxBlock = 512;
    bool snapOnNextSettings = true;

    std::array<faisca::FuzzEngine, 2> fuzz;
    std::array<brasa::OverdriveEngine, 2> drive;
    std::array<valvula::AmpEngine, 2> amp;
    std::array<eco::DelayEngine, 2> delay;
    std::array<mola::SpringEngine, 2> spring;
    dobra::DoublerEngine doubler;

    std::array<double, numPedals> gain {};
    std::array<std::vector<float>, 1> dryL, dryR;
};

} // namespace rig
