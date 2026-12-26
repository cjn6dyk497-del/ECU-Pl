#pragma once

// Rig 2 - a cadeia inteira de guitarra: gate na entrada e sete blocos em qualquer ordem
// (Punho, Faísca, Brasa, amplificador com caixa e microfone, Dobra, Eco e Mola).
//
// - Ligar, desligar e trocar cabeçote, canal, caixa ou microfone passa sem estalo.
// - Bloco desligado e já calado não gasta processamento.
// - Com o mesmo som nos dois lados (guitarra mono), os blocos mono calculam um lado só.
// - Processa estéreo "in place", com sobreamostragem por fora. Sem dependência do JUCE.
// A sala vem depois, em Rig2Processor.

#include <array>
#include <vector>

#include "../Brasa/OverdriveEngine.h"
#include "../Dobra/DoublerEngine.h"
#include "../Eco/DelayEngine.h"
#include "../Faisca/FuzzEngine.h"
#include "../Mola/SpringEngine.h"
#include "../Valvula/AmpEngine.h"
#include "Cabinet.h"
#include "CompEngine.h"

namespace rig2
{

enum Unit { comp = 0, fuzz, drive, amp, doubler, echo, spring, numUnits };

using Order = std::array<int, numUnits>;

inline Order defaultOrder() { return { comp, fuzz, drive, amp, doubler, echo, spring }; }

inline bool isValidOrder (const Order& o)
{
    std::array<bool, numUnits> seen {};
    for (int u : o)
    {
        if (u < 0 || u >= numUnits || seen[static_cast<std::size_t> (u)])
            return false;
        seen[static_cast<std::size_t> (u)] = true;
    }
    return true;
}

struct AmpSettings
{
    int head = originalHead, channel = 1;
    HeadKnobs knobs;
    float levelDb = 0.0f;
    bool cabOn = true; // desligada: para usar um carregador de IR depois
    CabSettings cab;
};

struct Settings
{
    float inputDb = 0.0f;
    float gate = 0.0f; // 0..10, 0 = desligado
    punho::Params comp;
    faisca::Params fuzz;
    brasa::Params drive;
    AmpSettings amp;
    dobra::Params doubler;
    eco::Params echo;
    mola::Params spring;
    std::array<bool, numUnits> on { false, false, true, true, false, false, false };
    Order order = defaultOrder();
};

// Gate de entrada: age no som limpo, antes do ganho, então cala o chiado que o ganho traria.
class Gate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fall = std::exp (-1.0 / (0.015 * fs));
        open = 1.0 - std::exp (-1.0 / (0.0008 * fs));
        close = 1.0 - std::exp (-1.0 / (0.060 * fs));
        reset();
    }
    void reset() { level = 0.0; gain = 1.0; held = 0; }
    void setAmount (float knob)
    {
        active = knob > 0.05f;
        threshold = dsp::dbToGain (-78.0 + 4.6 * std::clamp (knob, 0.0f, 10.0f));
    }
    void process (float* left, float* right, int n)
    {
        if (! active && gain > 0.9999)
        {
            gain = 1.0;
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            level = std::max ({ static_cast<double> (std::fabs (left[i])), static_cast<double> (std::fabs (right[i])), level * fall });
            // Abre no limiar e só fecha 6 dB abaixo, depois de esperar um pouco: não gagueja no fim da nota.
            if (! active || level > threshold || (held > 0 && level > 0.5 * threshold))
                held = static_cast<int> (0.08 * fs);
            else if (held > 0)
                --held;
            gain += held > 0 ? open * (1.0 - gain) : -close * gain;
            left[i] = static_cast<float> (left[i] * gain);
            right[i] = static_cast<float> (right[i] * gain);
        }
    }
    double currentGain() const { return gain; }

private:
    double fs = 48000.0, fall = 0, open = 1, close = 1, level = 0, gain = 1, threshold = 0;
    int held = 0;
    bool active = false;
};

// Cabeçote, caixa e microfone de um canal. Cada parte tem dois lugares: o que toca e o que entra.
class AmpBlock
{
public:
    void prepare (double sampleRate)
    {
        for (auto& h : heads)
        {
            h.original.prepare (sampleRate);
            h.circuit.prepare (sampleRate);
        }
        for (auto& c : cabs)
            c.prepare (sampleRate);
        fadeStep = 1.0 / (0.025 * sampleRate);
        level.prepare (sampleRate);
        cabAmount.prepare (sampleRate);
        reset();
    }

    void reset()
    {
        headNow = cabNow = 0;
        headFade = cabFade = 1.0;
        mountHead (heads[0]);
        cabs[0].select (settings.cab);
        setLevels();
        level.snap();
        cabAmount.snap();
    }

    void setSettings (const AmpSettings& s)
    {
        settings = s;
        for (auto& h : heads)
            h.setKnobs (settings.knobs);
        for (auto& c : cabs)
        {
            auto moved = c.settings();
            moved.position = s.cab.position;
            moved.distance = s.cab.distance;
            c.setSettings (moved);
        }
        setLevels();
    }

    float process (float input)
    {
        if (headFade >= 1.0 && (heads[headNow].head != settings.head || heads[headNow].channel != settings.channel))
        {
            headNow ^= 1;
            mountHead (heads[headNow]);
            headFade = 0.0;
        }
        if (cabFade >= 1.0 && (cabs[cabNow].settings().model != settings.cab.model || cabs[cabNow].settings().mic != settings.cab.mic))
        {
            cabNow ^= 1;
            cabs[cabNow].select (settings.cab);
            cabFade = 0.0;
        }

        double x = heads[headNow].process (input);
        if (headFade < 1.0)
        {
            x = headFade * x + (1.0 - headFade) * heads[headNow ^ 1].process (input);
            headFade += fadeStep;
        }

        const double amount = cabAmount.next();
        if (amount > 1.0e-5)
        {
            double y = cabs[cabNow].process (x);
            if (cabFade < 1.0)
            {
                y = cabFade * y + (1.0 - cabFade) * cabs[cabNow ^ 1].process (x);
                cabFade += fadeStep;
            }
            x = amount * y + (1.0 - amount) * 0.5 * x; // sem caixa soa mais alto: compensa
        }
        else
            x *= 0.5;
        return static_cast<float> (x * level.next());
    }

private:
    struct HeadSlot
    {
        valvula::AmpEngine original;
        HeadCircuit circuit;
        int head = originalHead, channel = 1;
        double trim = 1.0;

        void setKnobs (const HeadKnobs& k)
        {
            if (head == originalHead)
                original.setParams (toOriginal (k, channel));
            else
                circuit.setKnobs (k);
        }
        double process (float x) { return trim * (head == originalHead ? original.processHead (x) : circuit.process (x)); }
        static valvula::Params toOriginal (const HeadKnobs& k, int channel)
        {
            valvula::Params p;
            p.channel = channel;
            p.gain = k.gain;
            p.bass = k.bass;
            p.mid = k.mid;
            p.treble = k.treble;
            p.presence = k.presence;
            p.master = k.master;
            return p;
        }
    };

    void mountHead (HeadSlot& h)
    {
        h.head = settings.head;
        h.channel = settings.channel;
        static constexpr double originalTrim[3] = { -0.2, -11.4, -15.0 }; // dB: todos no mesmo volume, com os botões em 5
        if (h.head == originalHead)
        {
            h.original.setParams (HeadSlot::toOriginal (settings.knobs, h.channel));
            h.original.resetHead();
            h.trim = dsp::dbToGain (originalTrim[std::clamp (h.channel, 0, 2)]);
        }
        else
        {
            h.circuit.select (h.head, h.channel, settings.knobs);
            h.trim = 1.0;
        }
    }

    void setLevels()
    {
        level.setTarget (dsp::dbToGain (settings.levelDb - 3.0)); // folga para os ataques
        cabAmount.setTarget (settings.cabOn ? 1.0 : 0.0);
    }

    AmpSettings settings;
    std::array<HeadSlot, 2> heads;
    std::array<Cabinet, 2> cabs;
    std::size_t headNow = 0, cabNow = 0;
    double headFade = 1.0, cabFade = 1.0, fadeStep = 0.001;
    dsp::Smoother level, cabAmount;
};

class Rig2Engine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        for (std::size_t c = 0; c < 2; ++c)
        {
            fuzzes[c].prepare (fs);
            drives[c].prepare (fs);
            amps[c].prepare (fs);
            echoes[c].prepare (fs);
            springs[c].prepare (fs, static_cast<int> (c));
        }
        compressor.prepare (fs);
        doublerEngine.prepare (fs);
        gate.prepare (fs);
        input.prepare (fs);
        for (auto& d : dry)
            d.assign (static_cast<std::size_t> (maxBlockSize), 0.0f);
        fadeStep = 1.0 / (0.01 * fs);
        reset();
    }

    void reset()
    {
        applySettings();
        for (std::size_t c = 0; c < 2; ++c)
        {
            fuzzes[c].reset();
            drives[c].reset();
            amps[c].reset();
            echoes[c].reset();
            springs[c].reset();
        }
        compressor.reset();
        doublerEngine.reset();
        gate.reset();
        input.snap();
        twin = { true, true, true, true, true, true, true };
        snapGains();
        snapNext = true;
    }

    void setSettings (const Settings& s)
    {
        settings = s;
        if (! isValidOrder (settings.order))
            settings.order = defaultOrder();
        if (snapNext) // o primeiro ajuste depois de zerar vale na hora
        {
            reset();
            snapNext = false;
            return;
        }
        applySettings();
    }

    const Settings& getSettings() const { return settings; }

    // n <= maxBlockSize
    void process (float* left, float* right, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const auto g = static_cast<float> (input.next());
            left[i] *= g;
            right[i] *= g;
        }
        gate.process (left, right, n);
        for (int u : settings.order)
            processUnit (u, left, right, n);
    }

    double takeReductionDb() { return settings.on[comp] ? compressor.takeReductionDb() : 0.0; }
    double gateGain() const { return gate.currentGain(); }

private:
    void snapGains()
    {
        for (std::size_t u = 0; u < numUnits; ++u)
            gain[u] = settings.on[u] ? 1.0 : 0.0;
    }

    void applySettings()
    {
        input.setTarget (dsp::dbToGain (settings.inputDb));
        gate.setAmount (settings.gate);
        compressor.setParams (settings.comp);
        for (auto& e : fuzzes) e.setParams (settings.fuzz);
        for (auto& e : drives) e.setParams (settings.drive);
        for (auto& e : amps) e.setSettings (settings.amp);
        for (auto& e : echoes) e.setParams (settings.echo);
        for (auto& e : springs) e.setParams (settings.spring);
        doublerEngine.setParams (settings.doubler);
    }

    template <typename Engine>
    void runMono (int unit, std::array<Engine, 2>& engines, float* left, float* right, int n)
    {
        // Os dois lados iguais desde o último reset: calcula um e copia.
        auto& same = twin[static_cast<std::size_t> (unit)];
        if (same && ! std::equal (left, left + n, right))
        {
            engines[1] = engines[0];
            same = false;
        }
        if (same)
        {
            for (int i = 0; i < n; ++i)
                left[i] = engines[0].process (left[i]);
            std::copy (left, left + n, right);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            left[i] = engines[0].process (left[i]);
            right[i] = engines[1].process (right[i]);
        }
    }

    void processUnit (int unit, float* left, float* right, int n)
    {
        const auto u = static_cast<std::size_t> (unit);
        const double target = settings.on[u] ? 1.0 : 0.0;
        double g = gain[u];
        if (g == 0.0 && target == 0.0)
            return;

        const bool fading = g != target;
        if (fading)
        {
            std::copy (left, left + n, dry[0].begin());
            std::copy (right, right + n, dry[1].begin());
        }

        switch (unit)
        {
            case comp:    compressor.process (left, right, n); break;
            case fuzz:    runMono (unit, fuzzes, left, right, n); break;
            case drive:   runMono (unit, drives, left, right, n); break;
            case amp:     runMono (unit, amps, left, right, n); break;
            case doubler: doublerEngine.process (left, right, left, right, n); break;
            case echo:    runMono (unit, echoes, left, right, n); break;
            case spring:
                for (int i = 0; i < n; ++i)
                {
                    left[i] = springs[0].process (left[i]);
                    right[i] = springs[1].process (right[i]);
                }
                break;
            default: break;
        }

        if (fading)
        {
            float* io[2] = { left, right };
            for (int i = 0; i < n; ++i)
            {
                g = std::clamp (g + (target > g ? fadeStep : -fadeStep), 0.0, 1.0);
                for (std::size_t c = 0; c < 2; ++c)
                {
                    const double d = dry[c][static_cast<std::size_t> (i)];
                    io[c][i] = static_cast<float> (d + g * (io[c][i] - d));
                }
            }
            gain[u] = g;
        }
    }

    Settings settings;
    double fs = 48000.0, fadeStep = 0.001;
    bool snapNext = true;

    punho::CompEngine compressor;
    std::array<faisca::FuzzEngine, 2> fuzzes;
    std::array<brasa::OverdriveEngine, 2> drives;
    std::array<AmpBlock, 2> amps;
    dobra::DoublerEngine doublerEngine;
    std::array<eco::DelayEngine, 2> echoes;
    std::array<mola::SpringEngine, 2> springs;
    Gate gate;
    dsp::Smoother input;

    std::array<double, numUnits> gain {};
    std::array<bool, numUnits> twin {};
    std::array<std::vector<float>, 2> dry;
};

} // namespace rig2
