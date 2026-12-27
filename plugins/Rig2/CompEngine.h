#pragma once

// Punho - compressor de guitarra com cinco tipos:
//
//   Opto  : lento e macio. A volta tem duas partes, uma rápida e outra que demora mais
//           quanto mais tempo o som ficou comprimido (como uma célula de luz).
//   FET   : pega o ataque em fração de milissegundo, razão alta e um pouco de sujeira
//           que cresce com a compressão.
//   Pedal : o "squeeze" clássico: limiar baixo, razão muito alta, satura de leve e
//           escurece um pouco enquanto aperta.
//   Vari-Mu : a válvula cede aos poucos, joelho enorme: cola sem aparecer.
//   Limiter : teto firme, só segura os picos.
//
//   entrada ─┬─► corte de graves ► detector ► curva ► ataque/volta ─┐ (redução em dB)
//            ├──────────────────────────────────► ganho ◄───────────┘► timbre ─► Blend ► Level
//            └───────────────────────── som direto ────────────────────────────┘
//
// Estéreo "in place", com um só detector para os dois lados. Sem latência.

#include <array>

#include "../../common/dsp/Filters.h"

namespace punho
{

enum Mode { opto = 0, fet = 1, squeeze = 2, variMu = 3, limiter = 4 };

struct Params
{
    int   mode    = opto;
    float sustain = 0.5f;  // 0..1: quanto comprime (o volume é compensado)
    float attack  = 0.5f;  // 0..1: rápido .. lento
    float release = 0.5f;  // 0..1: rápido .. lento
    float blend   = 1.0f;  // 0..1: som direto .. comprimido
    float levelDb = 0.0f;  // -24..+12
};

class CompEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        // A curva é calculada a ~24 kHz; entre um cálculo e outro o ganho anda em linha reta.
        step = std::max (1, static_cast<int> (std::lround (fs / 24000.0)));
        for (auto* s : { &blend, &level })
            s->prepare (fs);
        for (auto* s : { &threshold, &makeup })
            s->prepare (fs / step, 0.03);
        colourCoeff = 1.0 - std::exp (-static_cast<double> (step) / (0.005 * fs));
        keyCoeff = 1.0 - std::exp (-2 * dsp::kPi * 110.0 / fs);
        toneCoeff = 1.0 - std::exp (-2 * dsp::kPi * 2800.0 / fs);
        peakFall = std::exp (-1.0 / (0.012 * fs));
        power = 1.0 - std::exp (-1.0 / (0.010 * fs));
        applyParams();
        reset();
    }

    void reset()
    {
        for (auto& c : channels)
            c = {};
        peak = meanSquare = 0.0;
        fastPart = slowPart = reduction = 0.0;
        phase = 0;
        for (auto* s : { &blend, &level, &threshold, &makeup })
            s->snap();
        gain = targetGain();
        gainStep = 0.0;
        loudest = 0.0;
        brightness = 1.0;
        dirt = 0.0;
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams();
    }

    void process (float* left, float* right, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double in[2] = { left[i], right[i] };

            // Detector: o lado mais alto manda; os graves pesam menos.
            double key = 0.0;
            for (std::size_t c = 0; c < 2; ++c)
            {
                channels[c].keyLow += keyCoeff * (in[c] - channels[c].keyLow);
                key = std::max (key, std::fabs (in[c] - 0.7 * channels[c].keyLow));
            }
            peak = std::max (key, peak * peakFall);
            meanSquare += power * (key * key - meanSquare);

            if (phase == 0)
                tick();
            phase = phase + 1 == step ? 0 : phase + 1;
            gain += gainStep;

            const double b = blend.next(), out = level.next();
            float* io[2] = { left + i, right + i };
            for (std::size_t c = 0; c < 2; ++c)
            {
                double x = in[c] * gain;
                channels[c].tone += toneCoeff * (x - channels[c].tone);
                x = channels[c].tone + (x - channels[c].tone) * brightness; // o Pedal escurece ao apertar
                x = x / std::sqrt (1.0 + dirt * x * x);
                *io[c] = static_cast<float> ((in[c] + b * (x - in[c])) * out);
            }
        }
    }

    // Redução de ganho agora, em dB (0 = nada).
    double reductionDb() const { return reduction; }

    // Maior redução desde a última chamada: para o medidor da janela.
    double takeReductionDb()
    {
        const double r = std::max (loudest, reduction);
        loudest = 0.0;
        return r;
    }

private:
    struct Channel { double keyLow = 0, tone = 0; };

    // Curva com joelho suave: quantos dB tirar para um nível de entrada.
    double curve (double levelDb, double thresholdDb) const
    {
        const double over = levelDb - thresholdDb, half = 0.5 * knee;
        if (over <= -half)
            return 0.0;
        if (over >= half)
            return over * slope;
        const double k = over + half;
        return slope * k * k / (2.0 * knee);
    }

    double targetGain() const { return dsp::dbToGain (makeup.current() - reduction); } // makeup em dB

    void tick()
    {
        const double thresholdDb = threshold.next();
        const double e = params.mode == opto ? 2.0 * meanSquare : peak * peak;
        const double wanted = curve (10.0 * std::log10 (e + 1.0e-12), thresholdDb);

        if (params.mode == opto)
        {
            // Memória: a parte lenta só enche com o som comprimido por um bom tempo.
            fastPart += (wanted > fastPart ? attackCoeff : releaseCoeff) * (wanted - fastPart);
            slowPart += (wanted > slowPart ? slowFill : slowDrain) * (wanted - slowPart);
            reduction = std::max (fastPart, 0.75 * slowPart);
        }
        else
        {
            reduction += (wanted > reduction ? attackCoeff : releaseCoeff) * (wanted - reduction);
            fastPart = reduction;
            slowPart = 0.0;
        }
        if (reduction < 1.0e-6)
            reduction = 0.0;
        loudest = std::max (loudest, reduction);

        makeup.next();
        gainStep = (targetGain() - gain) / step;
        const double squeezed = std::min (1.0, reduction / 18.0);
        colour (params.mode == squeeze ? 1.0 - 0.4 * squeezed : 1.0,
                params.mode == squeeze ? 0.35 : params.mode == fet ? 1.2 * squeezed : params.mode == variMu ? 0.25 + 0.8 * squeezed : 0.0);
    }

    // Timbre e sujeira andam aos poucos, para trocar de tipo sem estalo.
    void colour (double wantedBrightness, double wantedDirt)
    {
        brightness += colourCoeff * (wantedBrightness - brightness);
        dirt += colourCoeff * (wantedDirt - dirt);
    }

    void applyParams()
    {
        const auto knob = [] (float v) { return std::clamp (static_cast<double> (v), 0.0, 1.0); };
        const int m = std::clamp (params.mode, 0, 4);
        const double sustain = knob (params.sustain);

        //                                       Opto    FET     Pedal   Vari-Mu Limiter
        static constexpr double top[]        = { -10.0,  -8.0,  -14.0,  -12.0,  -4.0 }, // limiar com Sustain em 0
                                range[]      = { 26.0,   26.0,   30.0,   28.0,   22.0 },
                                ratio[]      = { 3.5,    7.0,    14.0,   2.2,    40.0 },
                                knees[]      = { 14.0,   4.0,    9.0,    24.0,   2.0 },
                                attackMin[]  = { 4.0,    0.04,   1.5,    8.0,    0.05 },  attackSpan[]  = { 20.0, 100.0, 24.0, 12.0, 40.0 }, // ms
                                releaseMin[] = { 60.0,   35.0,   60.0,   120.0,  25.0 }, releaseSpan[] = { 12.0, 25.0,  20.0, 14.0, 20.0 };
        slope = 1.0 - 1.0 / ratio[m];
        knee = knees[m];
        const double thresholdDb = top[m] - range[m] * sustain;
        threshold.setTarget (thresholdDb);
        // Compensa quase todo o volume de uma nota de guitarra comum (picos perto de -14 dBFS).
        makeup.setTarget (0.9 * curve (-14.0, thresholdDb));

        const double rate = fs / step;
        const auto coeff = [rate] (double ms) { return 1.0 - std::exp (-1000.0 / (ms * rate)); };
        attackCoeff = coeff (attackMin[m] * std::pow (attackSpan[m], knob (params.attack)));
        const double release = releaseMin[m] * std::pow (releaseSpan[m], knob (params.release));
        releaseCoeff = coeff (release);
        slowFill = coeff (900.0);
        slowDrain = coeff (5.0 * release);

        blend.setTarget (knob (params.blend));
        level.setTarget (dsp::dbToGain (std::clamp (static_cast<double> (params.levelDb), -60.0, 24.0)));
    }

    Params params;
    double fs = 48000.0;
    int step = 1, phase = 0;
    std::array<Channel, 2> channels;
    double keyCoeff = 0, toneCoeff = 0, peakFall = 0, power = 0, peak = 0, meanSquare = 0;
    double slope = 0.7, knee = 6, attackCoeff = 1, releaseCoeff = 1, slowFill = 0, slowDrain = 0;
    double fastPart = 0, slowPart = 0, reduction = 0, loudest = 0;
    double gain = 1, gainStep = 0, brightness = 1, dirt = 0, colourCoeff = 1;
    dsp::Smoother blend, level, threshold, makeup;
};

} // namespace punho
