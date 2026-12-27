#pragma once

// Uma voz sintetizada por TD-PSOLA: grãos de cerca de dois ciclos, cortados em torno
// das marcas da voz e recolocados com outro espaçamento. O espaçamento define a nota; a
// velocidade de leitura dentro do grão define os formantes, à parte.
//
// Trecho sem altura (s, f, respiração, ruído): grãos lidos no próprio lugar, com janelas
// que somam 1. O som passa intacto, sem robotizar e com todo o brilho.

#include "PitchDetector.h"

namespace coro
{
// Interpolador sinc de 16 pontos. As tabelas mais fechadas evitam rebatimento
// de agudos quando o grão é lido mais depressa (formante para cima).
class GrainReader
{
public:
    static constexpr int taps = 16, phases = 512, numCutoffs = 4;

    GrainReader()
    {
        for (int c = 0; c < numCutoffs; ++c)
        {
            const double cut = std::pow (2.0, -c / 3.0);
            for (int p = 0; p < phases; ++p)
            {
                double sum = 0.0;
                std::array<double, taps> k {};
                for (int i = 0; i < taps; ++i)
                {
                    const double x = i - (taps / 2 - 1) - static_cast<double> (p) / phases;
                    const double s = std::abs (x) < 1.0e-9 ? cut : std::sin (dsp::kPi * cut * x) / (dsp::kPi * x);
                    const double w = std::cos (0.5 * dsp::kPi * std::clamp (x / (taps / 2), -1.0, 1.0));
                    k[static_cast<std::size_t> (i)] = s * w;
                    sum += k[static_cast<std::size_t> (i)];
                }
                for (int i = 0; i < taps; ++i)
                    table[index (c, p) + static_cast<std::size_t> (i)] = static_cast<float> (k[static_cast<std::size_t> (i)] / sum);
            }
        }
        for (int i = 0; i <= windowSize + 1; ++i)
            hann[static_cast<std::size_t> (i)] = static_cast<float> (0.5 + 0.5 * std::cos (dsp::kPi * std::min (1.0, static_cast<double> (i) / windowSize)));
    }

    static int cutoffFor (double speed)
    {
        return speed <= 1.03 ? 0 : std::min (numCutoffs - 1, static_cast<int> (std::ceil (3.0 * std::log2 (speed) - 0.1)));
    }

    float read (const Tape& tape, double pos, int cutoff) const
    {
        const double floorPos = std::floor (pos);
        auto i = static_cast<std::int64_t> (floorPos);
        int phase = static_cast<int> ((pos - floorPos) * phases + 0.5);
        if (phase == phases)
        {
            phase = 0;
            ++i;
        }
        const float* k = table.data() + index (cutoff, phase);
        float acc[4] = {};
        i -= taps / 2 - 1;
        for (int t = 0; t < taps; t += 4)
            for (int j = 0; j < 4; ++j)
                acc[j] += k[t + j] * tape.at (i + t + j);
        return acc[0] + acc[1] + acc[2] + acc[3];
    }

    // Meia janela de Hann: x = 0 no centro, 1 na borda.
    float window (double x) const
    {
        const double p = std::clamp (x, 0.0, 1.0) * windowSize;
        const auto i = static_cast<std::size_t> (p);
        return hann[i] + static_cast<float> (p - static_cast<double> (i)) * (hann[i + 1] - hann[i]);
    }

private:
    static constexpr int windowSize = 1024;
    static std::size_t index (int c, int p) { return static_cast<std::size_t> ((c * phases + p) * taps); }

    std::array<float, static_cast<std::size_t> (numCutoffs * phases * taps)> table {};
    std::array<float, windowSize + 2> hann {};
};

class PsolaVoice
{
public:
    // O que o PitchBlock informa a cada grão novo.
    struct Request
    {
        bool voiced = false;
        double period = 0.0;    // da voz original, em amostras
        double semitones = 0.0; // mudança de tom
        double formant = 1.0;   // velocidade de leitura do grão
        double delay = 0.0;     // atraso extra desta voz, em amostras
    };

    void prepare (double sampleRate, int latencySamples)
    {
        fs = sampleRate;
        latency = latencySamples;
        plain = 0.004 * fs;
        envCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.050 * fs)));
        gainCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.020 * fs)));
        stop();
    }

    void stop() { running = false; }
    bool isRunning() const { return running; }

    void start (std::int64_t outPos)
    {
        for (auto& g : grains)
            g.active = false;
        nextSlot = 0;
        nextLeft = plain;
        nextCentre = static_cast<double> (outPos) + plain;
        envIn = envOut = 0.0f;
        level = 1.0f;
        lastDelay = 0;
        block1 = block2 = Dc();
        running = true;
    }

    // Escreve n amostras a partir da posição outPos. "ask (centro)" devolve um Request.
    template <typename Ask>
    void render (float* out, std::int64_t outPos, int n, const Tape& tape, const PitchDetector& detector,
                 const GrainReader& reader, Ask&& ask)
    {
        // Fatiado no início exato de cada grão: o tamanho do bloco não muda nada.
        const std::int64_t end = outPos + n;
        std::int64_t pos = outPos;
        while (pos < end)
        {
            const auto next = static_cast<std::int64_t> (std::ceil (nextCentre - nextLeft));
            if (next <= pos)
                spawn (detector, ask (nextCentre));
            else
            {
                const std::int64_t to = std::min (end, next);
                renderSlice (out + (pos - outPos), pos, to, tape, reader);
                pos = to;
            }
        }
    }

private:
    struct Grain
    {
        bool active = false, plain = false;
        std::int64_t end = 0, offset = 0;
        double centre = 0, source = 0, speed = 1, invLeft = 1, invRight = 1;
        int cutoff = 0;
    };

    // Grãos recortados podem criar nível contínuo.
    struct Dc
    {
        float x1 = 0, y1 = 0;
        float process (float x, float r)
        {
            y1 = x - x1 + r * y1 + 1.0e-15f;
            x1 = x;
            return y1;
        }
    };

    void renderSlice (float* out, std::int64_t from, std::int64_t to, const Tape& tape, const GrainReader& reader)
    {
        const auto n = static_cast<int> (to - from);
        std::fill (out, out + n, 0.0f);
        for (const auto& g : grains)
        {
            if (! g.active || g.end <= from)
                continue;
            const std::int64_t last = std::min (to, g.end);
            for (std::int64_t t = from; t < last; ++t)
            {
                const double x = static_cast<double> (t) - g.centre;
                const float w = reader.window (x < 0 ? -x * g.invLeft : x * g.invRight);
                const float s = g.plain ? tape.at (t + g.offset) : reader.read (tape, g.source + x * g.speed, g.cutoff);
                out[t - from] += w * s;
            }
        }

        // Volume: mudar o espaçamento dos grãos muda a energia. Iguala, devagar e com
        // limites, à energia da voz de origem.
        const float r = dcCoeff();
        for (int i = 0; i < n; ++i)
        {
            const float in = tape.at (from + i - lastDelay);
            const float y = block2.process (block1.process (out[i], r), r);
            envIn += envCoeff * (in * in - envIn) + 1.0e-15f;
            envOut += envCoeff * (y * y - envOut) + 1.0e-15f;
            const float wanted = envIn > 1.0e-8f ? std::sqrt (std::clamp (envIn / (envOut + 1.0e-9f), 0.25f, 8.0f)) : 1.0f;
            level += gainCoeff * (wanted - level);
            out[i] = y * level;
        }
    }

    float dcCoeff() const { return static_cast<float> (1.0 - 2 * dsp::kPi * 12.0 / fs); }

    void spawn (const PitchDetector& detector, const Request& r)
    {
        Grain g;
        g.active = true;
        g.centre = nextCentre;
        lastDelay = static_cast<std::int64_t> (std::llround (r.delay));

        double gap = plain, right = plain, mark = 0.0;
        g.plain = ! (r.voiced && detector.nearestMark (nextCentre - r.delay, r.period, mark));
        if (g.plain)
            g.offset = -lastDelay;
        else
        {
            const double ratio = std::pow (2.0, r.semitones / 12.0);
            gap = std::clamp (r.period / ratio, 0.0004 * fs, 0.040 * fs);
            // Voz grave: janela inteira (formantes nítidos). Voz aguda, com poucos
            // harmônicos: janela no espaçamento novo, senão a fundamental sumiria.
            const double shape = std::clamp (0.35 + 0.65 * (fs / r.period - 150.0) / 350.0, 0.35, 1.0);
            right = r.period * std::min (1.0, std::pow (gap / r.period, shape));
            right = std::min ({ right, r.period / std::max (1.0, r.formant), 3.0 * gap, gap + 0.9 * nextLeft });

            // Nunca lê além do que já chegou: recua ciclos inteiros se preciso.
            const double stretch = std::max ((r.formant - 1.0) * right, (1.0 - r.formant) * nextLeft);
            while (mark - nextCentre + stretch + GrainReader::taps > latency)
                mark -= r.period;
            g.source = mark;
            g.speed = r.formant;
            g.cutoff = GrainReader::cutoffFor (r.formant);
        }
        g.invLeft = 1.0 / nextLeft;
        g.invRight = 1.0 / right;
        g.end = static_cast<std::int64_t> (std::ceil (nextCentre + right));

        // Rodízio: há lugar de sobra para a sobreposição máxima, e a ordem da soma
        // não depende do tamanho do bloco.
        grains[nextSlot] = g;
        nextSlot = (nextSlot + 1) % grains.size();
        nextCentre += gap;
        nextLeft = right;
    }

    double fs = 48000.0, plain = 192.0, nextCentre = 0.0, nextLeft = 192.0;
    int latency = 0;
    std::int64_t lastDelay = 0;
    float envCoeff = 0.001f, gainCoeff = 0.001f, envIn = 0, envOut = 0, level = 1;
    Dc block1, block2;
    bool running = false;
    std::array<Grain, 16> grains;
    std::size_t nextSlot = 0;
};
} // namespace coro
