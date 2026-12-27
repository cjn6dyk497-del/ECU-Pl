#pragma once

// Dobra - motor de áudio do doubler estéreo para guitarra.
//
// Fluxo do sinal:
//   entrada (mono ou estéreo) -> soma mono -> corte de graves / agudos
//   -> duas vozes de "micro-pitch" (esquerda sobe, direita desce alguns cents,
//      cada uma com seu próprio atraso e um leve movimento lento)
//   -> largura (mid/side) -> mistura com o sinal seco -> ganho de saída
//
// Este arquivo não depende do JUCE, para poder ser testado sozinho.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "../../common/dsp/Filters.h"

namespace dobra
{

using dsp::kPi;

// Uma voz de pitch shift por linha de atraso: duas leituras cujo atraso varia
// em rampa (dente de serra), defasadas meio ciclo e trocadas com janela de Hann,
// de modo que o salto de cada leitura acontece quando o ganho dela é zero.
class PitchVoice
{
public:
    void prepare (double sampleRate, double maxDelaySeconds)
    {
        std::size_t size = 1;
        const auto needed = static_cast<std::size_t> (maxDelaySeconds * sampleRate) + 8;
        while (size < needed)
            size <<= 1;

        buffer.assign (size, 0.0f);
        mask = size - 1;
        writeIndex = 0;
        phase = 0.0;
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writeIndex = 0;
        phase = 0.0;
    }

    // ratio > 1 sobe a afinação, ratio < 1 desce.
    void setPitch (double ratio, double windowSamples)
    {
        window = std::max (windowSamples, 16.0);
        phaseIncrement = (1.0 - ratio) / window;
    }

    float process (float input, double baseDelaySamples)
    {
        buffer[writeIndex] = input;

        phase += phaseIncrement;
        phase -= std::floor (phase); // mantém em [0, 1)

        double phase2 = phase + 0.5;
        if (phase2 >= 1.0)
            phase2 -= 1.0;

        const double gain1 = std::sin (kPi * phase) * std::sin (kPi * phase);
        const double gain2 = 1.0 - gain1;

        const double base = std::max (baseDelaySamples, 3.0);
        const float out = static_cast<float> (gain1 * read (base + phase * window)
                                            + gain2 * read (base + phase2 * window));

        writeIndex = (writeIndex + 1) & mask;
        return out;
    }

private:
    // Leitura com interpolação de Hermite (4 pontos) a "delay" amostras atrás.
    double read (double delay) const
    {
        const double pos = static_cast<double> (writeIndex) - delay;
        const double floorPos = std::floor (pos);
        const double t = pos - floorPos;
        const auto i = static_cast<std::ptrdiff_t> (floorPos);

        const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    double at (std::ptrdiff_t i) const
    {
        return buffer[static_cast<std::size_t> (i) & mask];
    }

    std::vector<float> buffer;
    std::size_t mask = 0, writeIndex = 0;
    double phase = 0.0, phaseIncrement = 0.0, window = 1.0;
};

// Variações: Natural (dobra de estúdio), Largo (mais desafinação e atraso, bem
// aberto) e Coro (movimento mais rápido e fundo, puxando para chorus).
// Só no Rig 2: Tight (bem junto, quase sem desafinar), Loose (dois guitarristas que não ensaiaram) e Slap (a segunda chega bem depois).
enum Mode { natural = 0, wide = 1, chorus = 2, tight = 3, loose = 4, slap = 5 };

struct Params
{
    int   mode        = natural;
    float detuneCents = 7.0f;   // 0 .. 25
    float delayMs     = 15.0f;  // 0 .. 40
    float motion      = 0.3f;   // 0 .. 1
    float width       = 1.0f;   // 0 .. 1
    float lowCutHz    = 150.0f; // corte de graves só no sinal processado
    float highCutHz   = 9000.0f;
    float mix         = 0.5f;   // 0 = só seco, 1 = só processado
    float outputDb    = 0.0f;
};

class DoublerEngine
{
public:
    static constexpr double kMaxDelayMs      = 40.0;
    static constexpr double kRightDelayScale = 1.5;  // lado direito atrasa mais
    static constexpr double kMaxMotionMs     = 4.0;  // no modo Coro
    static constexpr double kWideDelayScale  = 1.4;
    static constexpr double kWindowMs        = 35.0;
    static constexpr double kMaxExtraMs      = 160.0; // folga para o Slap e o Loose

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        const double maxSeconds = (kMaxDelayMs * kWideDelayScale * kRightDelayScale + kMaxMotionMs + kWindowMs + kMaxExtraMs) / 1000.0 + 0.01;
        voiceUp.prepare (sampleRate, maxSeconds);
        voiceDown.prepare (sampleRate, maxSeconds);
        smoothingCoeff = 1.0 - std::exp (-1.0 / (0.02 * sampleRate)); // ~20 ms
        applyParams (true);
        reset();
    }

    void reset()
    {
        voiceUp.reset();
        voiceDown.reset();
        lowCut.reset();
        highCut.reset();
        lfoPhaseL = 0.0;
        lfoPhaseR = 0.25;
        snapSmoothers();
        snapOnNextParams = true;
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams (false);
        if (snapOnNextParams)
        {
            // primeiro ajuste depois de preparar/zerar vale na hora, sem deslizar
            snapSmoothers();
            snapOnNextParams = false;
        }
    }

    // Processa n amostras. inR pode ser nullptr (entrada mono).
    // Funciona "in place" (in e out podem ser o mesmo buffer).
    void process (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        // Hz, lentos e diferentes em cada lado (mais rápidos no modo Coro)
        const double lfoIncL = (params.mode == chorus ? 0.93 : (params.mode == loose ? 0.47 : 0.31)) / sampleRate;
        const double lfoIncR = (params.mode == chorus ? 0.71 : (params.mode == loose ? 0.61 : 0.23)) / sampleRate;
        const double msToSamples = sampleRate / 1000.0;

        for (int i = 0; i < n; ++i)
        {
            const float dryL = inL[i];
            const float dryR = inR != nullptr ? inR[i] : dryL;

            delayMs  += smoothingCoeff * (targetDelayMs  - delayMs);
            motionMs += smoothingCoeff * (targetMotionMs - motionMs);
            width    += smoothingCoeff * (targetWidth    - width);
            mix      += smoothingCoeff * (targetMix      - mix);
            outGain  += smoothingCoeff * (targetOutGain  - outGain);

            lfoPhaseL += lfoIncL; if (lfoPhaseL >= 1.0) lfoPhaseL -= 1.0;
            lfoPhaseR += lfoIncR; if (lfoPhaseR >= 1.0) lfoPhaseR -= 1.0;

            const double delayL = (delayMs + motionMs * (1.0 + std::sin (2.0 * kPi * lfoPhaseL))) * msToSamples;
            const double delayR = (delayMs * kRightDelayScale + motionMs * (1.0 + std::sin (2.0 * kPi * lfoPhaseR))) * msToSamples;

            const float source = static_cast<float> (highCut.process (lowCut.process (0.5 * (dryL + dryR))));
            const float wetL = voiceUp.process (source, delayL);
            const float wetR = voiceDown.process (source, delayR);

            const double mid  = 0.5 * (wetL + wetR);
            const double side = 0.5 * (wetL - wetR) * width;

            // Mistura de potência constante: o volume percebido não cai no meio.
            const double dryGain = std::cos (0.5 * kPi * mix);
            const double wetGain = std::sin (0.5 * kPi * mix);
            outL[i] = static_cast<float> ((dryL * dryGain + (mid + side) * wetGain) * outGain);
            outR[i] = static_cast<float> ((dryR * dryGain + (mid - side) * wetGain) * outGain);
        }
    }

private:
    void applyParams (bool force)
    {
        const double windowSamples = kWindowMs * sampleRate / 1000.0;
        static constexpr double detunes[] = { 1.0, 1.6, 0.8, 0.45, 1.3, 0.7 }, scales[] = { 1.0, kWideDelayScale, 1.0, 0.45, 1.5, 1.6 },
                                extras[] = { 0.0, 0.0, 0.0, 0.0, 6.0, 55.0 }, motions[] = { 1.5, 1.5, kMaxMotionMs, 0.5, 8.0, 1.5 };
        const int mode = std::clamp (params.mode, 0, 5);
        const double detuneScale = detunes[mode];
        const double cents = std::clamp (static_cast<double> (params.detuneCents) * detuneScale, 0.0, 50.0);
        voiceUp.setPitch (std::pow (2.0, cents / 1200.0), windowSamples);
        voiceDown.setPitch (std::pow (2.0, -cents / 1200.0), windowSamples);

        if (force || params.lowCutHz != appliedLowCut)
        {
            lowCut.highPass (sampleRate, params.lowCutHz);
            appliedLowCut = params.lowCutHz;
        }
        if (force || params.highCutHz != appliedHighCut)
        {
            highCut.lowPass (sampleRate, params.highCutHz);
            appliedHighCut = params.highCutHz;
        }

        const double delayScale = scales[mode], motionMax = motions[mode];
        targetDelayMs  = std::clamp (static_cast<double> (params.delayMs), 0.0, kMaxDelayMs) * delayScale + extras[mode];
        targetMotionMs = std::clamp (static_cast<double> (params.motion), 0.0, 1.0) * motionMax * 0.5;
        targetWidth    = std::clamp (static_cast<double> (params.width), 0.0, 1.0);
        targetMix      = std::clamp (static_cast<double> (params.mix), 0.0, 1.0);
        targetOutGain  = std::pow (10.0, params.outputDb / 20.0);
    }

    void snapSmoothers()
    {
        delayMs = targetDelayMs; motionMs = targetMotionMs; width = targetWidth;
        mix = targetMix; outGain = targetOutGain;
    }

    Params params;
    double sampleRate = 44100.0, smoothingCoeff = 1.0;
    PitchVoice voiceUp, voiceDown;
    dsp::Biquad lowCut, highCut;
    float appliedLowCut = -1.0f, appliedHighCut = -1.0f;
    double lfoPhaseL = 0.0, lfoPhaseR = 0.25;
    bool snapOnNextParams = true;

    double targetDelayMs = 0, targetMotionMs = 0, targetWidth = 1, targetMix = 0.5, targetOutGain = 1;
    double delayMs = 0, motionMs = 0, width = 1, mix = 0.5, outGain = 1;
};

} // namespace dobra
