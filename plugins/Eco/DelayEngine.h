#pragma once

// Eco - delay com três variações:
//
//   Fita      : repetições escurecem e saturam a cada volta, com "wow" e "flutter"
//               (oscilação lenta e rápida da velocidade da fita). Mudar o tempo faz
//               a afinação deslizar, como numa fita de verdade.
//   Analógico : timbre de chip "bucket brigade": corte de agudos forte, saturação
//               suave e um leve chorus nas repetições.
//   Digital   : repetições limpas e fiéis; o Tom só tira um pouco de agudo.
//
// Processa um canal. Não precisa de sobreamostragem.

#include "../../common/dsp/DelayLine.h"
#include "../../common/dsp/Filters.h"

namespace eco
{

enum Mode { tape = 0, analog = 1, digital = 2 };

struct Params
{
    int   mode       = tape;
    float timeMs     = 380.0f;  // 20..2000
    float feedback   = 0.35f;   // 0..1 (o motor limita a 0,95)
    float mix        = 0.25f;   // 0..1
    float tone       = 0.4f;    // 0 escuro .. 1 brilhante
    float modulation = 0.2f;    // 0..1
    float outputDb   = 0.0f;
};

class DelayEngine
{
public:
    static constexpr double kMaxMs = 2000.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare (static_cast<std::size_t> (fs * (kMaxMs + 60.0) / 1000.0));
        for (auto* s : { &feedback, &mix, &modDepth, &outGain })
            s->prepare (fs, 0.03);
        delaySamples.prepare (fs, 0.08);
        loopHp.highPass (fs, 60.0);
        dc.prepare (fs);
        applyParams (true);
        reset();
    }

    void reset()
    {
        line.reset();
        loopLp.reset();
        loopLp2.reset();
        loopHp.reset();
        dc.reset();
        wowPhase = flutterPhase = 0.0;
        for (auto* s : { &feedback, &mix, &modDepth, &outGain, &delaySamples })
            s->snap();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams (false);
    }

    float process (float input)
    {
        wowPhase += wowRate / fs;         if (wowPhase >= 1.0) wowPhase -= 1.0;
        flutterPhase += flutterRate / fs; if (flutterPhase >= 1.0) flutterPhase -= 1.0;

        const double depth = modDepth.next();
        const double modMs = depth * (wowDepthMs * std::sin (2 * dsp::kPi * wowPhase)
                                    + flutterDepthMs * std::sin (2 * dsp::kPi * flutterPhase));
        const double d = std::max (2.0, delaySamples.next() + modMs * fs / 1000.0);

        double wet = line.read (d);

        // O que volta para a linha: filtrado (e saturado, conforme o modo).
        double fb = wet * feedback.next();
        fb = loopLp.process (fb);
        if (params.mode != digital)
            fb = loopLp2.process (fb);
        fb = loopHp.process (fb);
        if (params.mode == tape)
            fb = std::tanh (fb * 1.3) / 1.3;
        else if (params.mode == analog)
            fb = fb / (1.0 + std::fabs (fb) * 0.4);

        double toLine = input + fb;
        if (params.mode == tape)
            toLine = std::tanh (toLine);
        else
            toLine = softLimit (toLine); // linear até 0,8: só segura excessos
        line.push (static_cast<float> (toLine));

        wet = dc.process (wet);
        const double m = mix.next();
        const double dryGain = std::cos (0.5 * dsp::kPi * m), wetGain = std::sin (0.5 * dsp::kPi * m);
        return static_cast<float> ((input * dryGain + wet * wetGain) * outGain.next());
    }

private:
    static double softLimit (double x)
    {
        const double a = std::fabs (x);
        if (a <= 0.8)
            return x;
        return std::copysign (0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2), x);
    }

    void applyParams (bool force)
    {
        const double tone = std::clamp (params.tone, 0.0f, 1.0f);
        if (force || params.tone != applied.tone || params.mode != applied.mode)
        {
            switch (params.mode)
            {
                case tape:    loopLp.lowPass (fs, 1800.0 * std::pow (4.0, tone)); loopLp2.lowPass (fs, 9000.0, 0.6); break;
                case analog:  loopLp.lowPass (fs, 1200.0 * std::pow (3.0, tone)); loopLp2.lowPass (fs, 3500.0 * std::pow (1.7, tone)); break;
                default:      loopLp.lowPass (fs, 4000.0 * std::pow (4.5, tone)); break;
            }
        }
        applied = params;

        switch (params.mode)
        {
            case tape:   wowRate = 0.55; flutterRate = 6.5; wowDepthMs = 1.6; flutterDepthMs = 0.12; break;
            case analog: wowRate = 0.9;  flutterRate = 0.0; wowDepthMs = 0.9; flutterDepthMs = 0.0;  break;
            default:     wowRate = 0.4;  flutterRate = 0.0; wowDepthMs = 0.5; flutterDepthMs = 0.0;  break;
        }

        // Fita desliza devagar ao mudar o tempo; os outros mudam mais rápido.
        delaySamples.prepare (fs, params.mode == tape ? 0.35 : 0.06);
        delaySamples.setTarget (std::clamp (static_cast<double> (params.timeMs), 20.0, kMaxMs) * fs / 1000.0);
        feedback.setTarget (0.95 * std::clamp (params.feedback, 0.0f, 1.0f));
        mix.setTarget (std::clamp (params.mix, 0.0f, 1.0f));
        modDepth.setTarget (std::clamp (params.modulation, 0.0f, 1.0f));
        outGain.setTarget (dsp::dbToGain (params.outputDb));
    }

    Params params, applied;
    double fs = 48000.0;
    dsp::DelayLine line;
    dsp::Biquad loopLp, loopLp2, loopHp;
    dsp::DcBlocker dc;
    dsp::Smoother feedback, mix, modDepth, outGain, delaySamples;
    double wowPhase = 0, flutterPhase = 0;
    double wowRate = 0.5, flutterRate = 0, wowDepthMs = 0, flutterDepthMs = 0;
};

} // namespace eco
