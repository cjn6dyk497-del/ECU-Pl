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

// Só no Rig 2 (precisam de prepare com "longLine"):
//   Ping-Pong : as repetições pulam de um lado para o outro.
//   Heads     : fita com três cabeças; cada volta toca três vezes.
//   Reverse   : devolve o que foi tocado de trás para a frente.
enum Mode { tape = 0, analog = 1, digital = 2, pingPong = 3, heads = 4, reverse = 5 };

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

    void prepare (double sampleRate, bool longLine = false, int channelIndex = 0)
    {
        fs = sampleRate;
        channel = channelIndex;
        line.prepare (static_cast<std::size_t> (fs * (kMaxMs * (longLine ? 2.0 : 1.0) + 60.0) / 1000.0));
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
        wowPhase = flutterPhase = chunk = 0.0;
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
        const double amount = feedback.next();

        // O que volta para a linha: filtrado (e saturado, conforme o modo).
        double fb = wet * amount;
        if (params.mode == pingPong)
        {
            // O laço tem duas viagens: a primeira sai na esquerda, a segunda na direita.
            const double second = line.read (2.0 * d) * amount;
            fb = second * amount;
            if (channel == 1)
                wet = second;
        }
        else if (params.mode == heads)
            wet = 0.62 * line.read (d / 3.0) + 0.66 * line.read (d / 1.5) + 0.8 * wet;
        else if (params.mode == reverse)
        {
            // Dois leitores andando para trás, trocados onde cada um está mudo.
            chunk += 1.0 / d;
            chunk -= std::floor (chunk);
            const double other = chunk < 0.5 ? chunk + 0.5 : chunk - 0.5, g = std::sin (dsp::kPi * chunk);
            wet = 1.15 * (g * g * line.read (2.0 + 2.0 * chunk * d) + (1.0 - g * g) * line.read (2.0 + 2.0 * other * d));
            fb = 0.8 * wet * amount;
        }
        fb = loopLp.process (fb);
        if (params.mode != digital && params.mode != reverse)
            fb = loopLp2.process (fb);
        fb = loopHp.process (fb);
        const bool taped = params.mode == tape || params.mode == heads;
        if (taped)
            fb = std::tanh (fb * 1.3) / 1.3;
        else if (params.mode == analog)
            fb = fb / (1.0 + std::fabs (fb) * 0.4);

        double toLine = input + fb;
        if (taped)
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
                case heads:
                case tape:    loopLp.lowPass (fs, 1800.0 * std::pow (4.0, tone)); loopLp2.lowPass (fs, 9000.0, 0.6); break;
                case analog:  loopLp.lowPass (fs, 1200.0 * std::pow (3.0, tone)); loopLp2.lowPass (fs, 3500.0 * std::pow (1.7, tone)); break;
                case pingPong: loopLp.lowPass (fs, 3000.0 * std::pow (4.5, tone)); loopLp2.lowPass (fs, 11000.0); break;
                default:      loopLp.lowPass (fs, 4000.0 * std::pow (4.5, tone)); break;
            }
        }
        applied = params;

        switch (params.mode)
        {
            case heads:
            case tape:   wowRate = 0.55; flutterRate = 6.5; wowDepthMs = 1.6; flutterDepthMs = 0.12; break;
            case analog: wowRate = 0.9;  flutterRate = 0.0; wowDepthMs = 0.9; flutterDepthMs = 0.0;  break;
            default:     wowRate = 0.4;  flutterRate = 0.0; wowDepthMs = 0.5; flutterDepthMs = 0.0;  break;
        }

        // Fita desliza devagar ao mudar o tempo; os outros mudam mais rápido.
        delaySamples.prepare (fs, params.mode == tape || params.mode == heads ? 0.35 : 0.06);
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
    int channel = 0;
    double wowPhase = 0, flutterPhase = 0, chunk = 0;
    double wowRate = 0.5, flutterRate = 0, wowDepthMs = 0, flutterDepthMs = 0;
};

} // namespace eco
