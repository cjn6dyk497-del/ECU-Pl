#pragma once

// Coro - cadeia completa de efeitos de voz, sem dependência do JUCE:
// PitchBlock (Tune, Pitch, Harmony, Doubler) -> Vocoder -> Grit -> Radio ->
// Chop -> Reverse -> Halo -> mix geral -> volume de saída.
//
// - O PitchBlock roda sempre (a latência é fixa e a janela mostra a nota).
// - Os outros ligam e desligam em 10 ms; desligados não gastam processamento e
//   recomeçam limpos.
// - Processa em fatias alinhadas a uma grade fixa, então o resultado não depende
//   do tamanho do bloco do DAW.

#include "KeyFinder.h"
#include "PitchBlock.h"
#include "VoiceFx.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace coro
{
class CoroEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize)
    {
        fs = sampleRate;
        slice = std::max (1, std::min (maxBlockSize, grid));
        fadeStep = 1.0 / (0.010 * fs);
        smoothStep = 1.0 / (0.020 * fs);

        pitchBlock.prepare (fs, slice);
        keyFinder.prepare (grid / fs);
        vocoder.engine.prepare (fs, slice);
        grit.engine.prepare (fs, slice);
        radio.engine.prepare (fs, slice);
        chop.engine.prepare (fs, slice);
        reverse.engine.prepare (fs, slice);
        halo.engine.prepare (fs, slice);

        for (std::size_t c = 0; c < 2; ++c)
        {
            history[c].assign (static_cast<std::size_t> (std::max (0, pitchBlock.latencySamples())), 0.0f);
            dry[c].assign (static_cast<std::size_t> (slice), 0.0f);
            before[c].assign (static_cast<std::size_t> (slice), 0.0f);
        }
        reset();
    }

    void reset()
    {
        pitchBlock.reset();
        for (auto& h : history)
            std::fill (h.begin(), h.end(), 0.0f);
        historyPos = 0;
        gridPos = 0;
        heldHz = 0.0;
        vocoder.gain = grit.gain = radio.gain = chop.gain = reverse.gain = halo.gain = 0.0;
        vocoder.running = grit.running = radio.running = chop.running = reverse.running = halo.running = false;
        snapNext = true;
    }

    int latencySamples() const { return pitchBlock.latencySamples(); }
    double detectedHz() const { return pitchBlock.detectedHz(); }
    double targetHz() const { return pitchBlock.targetHz(); }
    KeyFinder& getKeyFinder() { return keyFinder; }

    // Uma vez por bloco do DAW; context.ppq é a posição da próxima amostra de entrada.
    void setSettings (const Settings& s)
    {
        settings = s;
        settings.context.detectedHz = heldHz;
        // O som chega ao Chop e ao Reverse com a latência do PitchBlock, que o DAW
        // compensa na saída: a posição deles é a do som que estão recebendo.
        settings.context.ppq -= latencySamples() * s.context.bpm / (60.0 * fs);
        pitchBlock.setParams (settings.context, settings.tune, settings.pitch, settings.harmony, settings.doubler);
        mixTarget = 0.01 * std::clamp (static_cast<double> (s.mix), 0.0, 100.0);
        outputTarget = std::pow (10.0, 0.05 * static_cast<double> (s.output));
        if (snapNext)
        {
            // Primeiro ajuste depois de preparar ou zerar: vale na hora.
            mixNow = mixTarget;
            outputNow = outputTarget;
        }
    }

    // Qualquer n; pode ser chamado várias vezes por setSettings().
    void process (float* left, float* right, int n)
    {
        for (int done = 0; done < n;)
        {
            const int len = std::min ({ n - done, slice, grid - gridPos });
            processSlice (left + done, right + done, len);
            done += len;
            gridPos = (gridPos + len) % grid;
            settings.context.ppq += static_cast<double> (len) * settings.context.bpm / (60.0 * fs);
        }
    }

private:
    static constexpr int grid = 64;

    template <typename Engine>
    struct Slot
    {
        Engine engine;
        double gain = 0.0;
        bool running = false;
    };

    void processSlice (float* left, float* right, int n)
    {
        delayDry (left, right, n);

        // A altura é lida só nos pontos da grade, sempre depois do mesmo número de amostras.
        if (gridPos == 0)
        {
            heldHz = pitchBlock.detectedHz();
            keyFinder.push (heldHz);
        }
        settings.context.detectedHz = heldHz;

        pitchBlock.process (left, right, n);
        run (vocoder, settings.vocoder, left, right, n);
        run (grit, settings.grit, left, right, n);
        run (radio, settings.radio, left, right, n);
        run (chop, settings.chop, left, right, n);
        run (reverse, settings.reverse, left, right, n);
        run (halo, settings.halo, left, right, n);
        snapNext = false;

        for (int i = 0; i < n; ++i)
        {
            mixNow = approach (mixNow, mixTarget, smoothStep);
            outputNow = approach (outputNow, outputTarget, smoothStep * std::max (1.0, outputTarget));
            const auto k = static_cast<std::size_t> (i);
            left[i]  = static_cast<float> (outputNow * (dry[0][k] + mixNow * (left[i] - dry[0][k])));
            right[i] = static_cast<float> (outputNow * (dry[1][k] + mixNow * (right[i] - dry[1][k])));
        }
    }

    static double approach (double now, double target, double step)
    {
        return now < target ? std::min (target, now + step) : std::max (target, now - step);
    }

    // Voz original atrasada para casar com a latência do PitchBlock.
    void delayDry (const float* left, const float* right, int n)
    {
        const float* in[2] { left, right };
        const std::size_t size = history[0].size();
        std::size_t pos = historyPos;
        for (std::size_t c = 0; c < 2; ++c)
        {
            pos = historyPos;
            for (std::size_t i = 0; i < static_cast<std::size_t> (n); ++i)
            {
                dry[c][i] = in[c][i];
                if (size > 0)
                {
                    std::swap (dry[c][i], history[c][pos]);
                    pos = pos + 1 == size ? 0 : pos + 1;
                }
            }
        }
        historyPos = pos;
    }

    template <typename Engine, typename Params>
    void run (Slot<Engine>& slot, Params params, float* left, float* right, int n)
    {
        const double target = params.on ? 1.0 : 0.0;
        if (snapNext)
            slot.gain = target;
        if (slot.gain <= 0.0 && ! params.on)
        {
            slot.running = false;
            return;
        }
        if (! slot.running)
        {
            slot.engine.reset();
            slot.running = true;
        }

        params.on = true; // a passagem é feita aqui, o motor segue tocando enquanto some
        slot.engine.setParams (settings.context, params);

        const bool fading = slot.gain < 1.0 || target < 1.0;
        if (fading)
        {
            std::copy (left, left + n, before[0].begin());
            std::copy (right, right + n, before[1].begin());
        }
        slot.engine.process (left, right, n);
        if (! fading)
            return;

        for (int i = 0; i < n; ++i)
        {
            slot.gain = approach (slot.gain, target, fadeStep);
            const auto k = static_cast<std::size_t> (i);
            left[i]  = static_cast<float> (before[0][k] + slot.gain * (left[i] - before[0][k]));
            right[i] = static_cast<float> (before[1][k] + slot.gain * (right[i] - before[1][k]));
        }
    }

    Settings settings;
    PitchBlock pitchBlock;
    KeyFinder keyFinder;
    Slot<Vocoder> vocoder;
    Slot<Grit> grit;
    Slot<Radio> radio;
    Slot<Chop> chop;
    Slot<Reverse> reverse;
    Slot<Halo> halo;

    double fs = 48000.0, fadeStep = 0.002, smoothStep = 0.001;
    double mixNow = 1.0, mixTarget = 1.0, outputNow = 1.0, outputTarget = 1.0, heldHz = 0.0;
    int slice = grid, gridPos = 0;
    bool snapNext = true;

    std::vector<float> history[2], dry[2], before[2];
    std::size_t historyPos = 0;
};
} // namespace coro
