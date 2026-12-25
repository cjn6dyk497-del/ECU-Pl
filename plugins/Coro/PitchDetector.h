#pragma once

// Análise da voz: altura, vozeado ou não, e a posição de cada ciclo ("marca").
// Uma análise só serve a todas as vozes do PitchBlock.
//
//   voz -> filtro e decimação para ~12 kHz -> autocorrelação normalizada (NSDF)
//       -> escolha do período -> marcas de ciclo, seguidas por correlação
//
// A janela da autocorrelação é centrada no instante medido: vibrato e glissando
// não ficam atrasados em relação ao áudio. O custo por quadro é limitado.

#include "../../common/dsp/Filters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace coro
{
// Memória circular por posição absoluta (posições negativas valem zero depois do reset).
class Tape
{
public:
    void prepare (std::size_t minSize)
    {
        std::size_t size = 1;
        while (size < minSize)
            size <<= 1;
        data.assign (size, 0.0f);
        mask = size - 1;
    }

    void reset() { std::fill (data.begin(), data.end(), 0.0f); }
    void set (std::int64_t pos, float x) { data[static_cast<std::size_t> (pos) & mask] = x; }
    float at (std::int64_t pos) const { return data[static_cast<std::size_t> (pos) & mask]; }

private:
    std::vector<float> data;
    std::size_t mask = 0;
};

class PitchDetector
{
public:
    static constexpr double minHz = 62.0, maxHz = 1050.0;

    struct Frame
    {
        double time = 0.0;    // amostra de entrada no centro da janela
        double period = 0.0;  // amostras; vale só se voiced
        float clarity = 0.0f; // 0..1
        bool voiced = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        factor = std::max (1, static_cast<int> (std::floor (fs / 11000.0 + 0.01)));
        rate = fs / factor;
        minLag = std::max (3, static_cast<int> (std::floor (rate / maxHz)));
        maxLag = std::min (maxLags - 3, static_cast<int> (std::ceil (rate / minHz)));
        minWindow = static_cast<int> (0.010 * rate);
        maxWindow = std::min (static_cast<int> (0.015 * rate), maxSpan - maxLag);
        span = maxWindow + maxLag;

        // Passa-baixa simétrico: atraso conhecido, descontado nas posições.
        half = 8 * factor;
        fir.assign (static_cast<std::size_t> (half) + 1, 0.0f);
        const double fc = 2300.0 / fs;
        double sum = 0.0;
        for (int i = 0; i <= half; ++i)
        {
            const double s = i == 0 ? 2 * fc : std::sin (2 * dsp::kPi * fc * i) / (dsp::kPi * i);
            const double w = s * (0.54 + 0.46 * std::cos (dsp::kPi * i / half));
            fir[static_cast<std::size_t> (i)] = static_cast<float> (w);
            sum += i == 0 ? w : 2 * w;
        }
        for (auto& c : fir)
            c = static_cast<float> (c / sum);

        slow.prepare (2048);
        rumble.highPass (rate, 45.0);
        reset();
    }

    void reset()
    {
        slow.reset();
        rumble.reset();
        count = 0;
        numMarks = 0;
        tracking = false;
        last = Frame();
        heldFrames = 0;
        pending = 0;
        sinceVoiced = 1000;
    }

    int decimation() const { return factor; }

    // Chamar quando já houver "end" amostras em mid, a cada decimation() amostras.
    void push (const Tape& mid, std::int64_t end)
    {
        const std::int64_t centre = end - 1 - half;
        float acc = fir[0] * mid.at (centre);
        for (int i = 1; i <= half; ++i)
            acc += fir[static_cast<std::size_t> (i)] * (mid.at (centre - i) + mid.at (centre + i));
        // O deslocamento minúsculo mantém o filtro longe de números denormais.
        slow.set (count++, static_cast<float> (rumble.process (static_cast<double> (acc) + 1.0e-15)));
    }

    // Um quadro de análise com o que chegou até agora.
    const Frame& analyse()
    {
        // Cópia linear do trecho, com energia acumulada.
        const std::int64_t first = count - span;
        cumulative[0] = 0.0;
        for (int i = 0; i < span; ++i)
        {
            const float v = slow.at (first + i);
            buf[static_cast<std::size_t> (i)] = v;
            cumulative[static_cast<std::size_t> (i) + 1] = cumulative[static_cast<std::size_t> (i)] + static_cast<double> (v) * v;
        }

        Frame f;
        f.time = toInput (static_cast<double> (first) + 0.5 * (span - 1));
        const double meanSquare = cumulative[static_cast<std::size_t> (span)] / span;
        double lag = 0.0, clarity = 0.0;
        if (meanSquare > 1.0e-7) // -70 dBFS
            findPeriod (lag, clarity);

        // Histerese: mais exigente para começar do que para continuar.
        const bool wasVoiced = last.voiced;
        bool voiced = lag > 0.0 && clarity > (wasVoiced ? 0.60 : 0.78);
        if (voiced && ! wasVoiced)
        {
            // Dois quadros coerentes para começar (evita apitos em ruído).
            const bool agrees = pending > 0 && std::abs (lag - pendingLag) < 0.12 * lag;
            pendingLag = lag;
            pending = 1;
            voiced = agrees;
        }
        else if (! voiced)
            pending = 0;

        f.voiced = voiced;
        f.clarity = static_cast<float> (clarity);
        f.period = voiced ? lag * factor : 0.0;
        sinceVoiced = voiced ? 0 : std::min (sinceVoiced + 1, 1000);
        if (voiced)
            lastLag = lag;
        last = f;
        followMarks();
        return last;
    }

    // Marca mais próxima de "time" (extrapolada em até dois ciclos).
    bool nearestMark (double time, double period, double& mark) const
    {
        const int stored = static_cast<int> (std::min<std::int64_t> (numMarks, maxMarks));
        double best = 1.0e30;
        for (int i = 1; i <= stored; ++i)
        {
            const double m = marks[static_cast<std::size_t> ((numMarks - i) % maxMarks)];
            if (std::abs (m - time) < std::abs (best - time))
                best = m;
            else if (m < time - 4 * period)
                break;
        }
        if (std::abs (best - time) > 2.5 * period)
            return false;
        mark = best + period * std::round ((time - best) / period);
        return true;
    }

private:
    static constexpr int maxLags = 256, maxSpan = 512, maxMarks = 256;

    double toInput (double i) const { return (i + 1.0) * factor - 1.0 - half; }

    // Soma de produtos em oito parciais (o compilador consegue vetorizar).
    static float dot (const float* a, const float* b, int n)
    {
        float acc[8] = {};
        int i = 0;
        for (; i + 8 <= n; i += 8)
            for (int k = 0; k < 8; ++k)
                acc[k] += a[i + k] * b[i + k];
        float s = 0.0f;
        for (; i < n; ++i)
            s += a[i] * b[i];
        for (float v : acc)
            s += v;
        return s;
    }

    static double peakOffset (double a, double b, double c)
    {
        const double d = a - 2 * b + c;
        return d < -1.0e-12 ? std::clamp (0.5 * (a - c) / d, -0.5, 0.5) : 0.0;
    }

    // O melhor pico é um múltiplo do pico "first". É mesmo um período maior, ou só o acaso
    // entre ciclos parecidos (comum em notas agudas, com muitos ciclos na janela)? Se for
    // maior de verdade, todos os seus múltiplos ganham de todos os picos intermediários.
    static bool trulyLonger (const int* peaks, const float* heights, int numPeaks, int first, float best)
    {
        const double lag = peaks[first];
        int bestLag = 0;
        for (int i = first; i < numPeaks; ++i)
            if (heights[i] >= best)
                bestLag = peaks[i];
        const int k = static_cast<int> (std::lround (bestLag / lag));
        if (k < 2 || std::abs (bestLag / lag - k) > 0.2)
            return true; // não é múltiplo: não dá para comparar
        const int limit = std::max (6, 2 * k);
        float lowestLong = 2.0f, highestShort = 0.0f;
        int count = 0;
        for (int i = first; i < numPeaks; ++i)
        {
            const double at = peaks[i] / (bestLag / static_cast<double> (k));
            const int m = static_cast<int> (std::lround (at));
            if (m > limit || std::abs (at - m) > 0.3)
                continue;
            if (m % k == 0)
            {
                lowestLong = std::min (lowestLong, heights[i]);
                ++count;
            }
            else
                highestShort = std::max (highestShort, heights[i]);
        }
        return count < 2 || lowestLong > highestShort;
    }

    void findPeriod (double& lagOut, double& clarityOut)
    {
        for (int lag = 1; lag <= maxLag + 1; ++lag)
        {
            const int w = std::min ({ std::max (minWindow, lag + lag / 8), maxWindow, span - lag });
            const int start = (span - w - lag) / 2;
            const auto s = static_cast<std::size_t> (start), l = static_cast<std::size_t> (lag), n = static_cast<std::size_t> (w);
            const double energy = cumulative[s + n] - cumulative[s] + cumulative[s + l + n] - cumulative[s + l];
            nsdf[l] = energy > 1.0e-9 ? static_cast<float> (2.0 * static_cast<double> (dot (buf.data() + s, buf.data() + s + l, w)) / energy) : 0.0f;
        }

        // Um pico por lóbulo positivo, depois do primeiro cruzamento por zero.
        int lag = 1;
        while (lag <= maxLag && nsdf[static_cast<std::size_t> (lag)] > 0.0f)
            ++lag;
        int numPeaks = 0;
        std::array<int, 64> peaks {};
        std::array<float, 64> heights {};
        float best = 0.0f;
        for (lag = std::max (lag, minLag); lag <= maxLag; ++lag)
        {
            const auto l = static_cast<std::size_t> (lag);
            if (nsdf[l] > 0.0f && nsdf[l] >= nsdf[l - 1] && nsdf[l] > nsdf[l + 1] && numPeaks < 64)
            {
                // Altura real do pico, entre duas amostras.
                const double offset = peakOffset (nsdf[l - 1], nsdf[l], nsdf[l + 1]);
                const float height = nsdf[l] - static_cast<float> (0.25 * offset) * (nsdf[l - 1] - nsdf[l + 1]);
                heights[static_cast<std::size_t> (numPeaks)] = height;
                peaks[static_cast<std::size_t> (numPeaks++)] = lag;
                best = std::max (best, height);
            }
        }
        if (numPeaks == 0)
            return;

        // O primeiro pico quase tão bom quanto o melhor. A tolerância encolhe em som
        // limpo: aí um 2º harmônico forte (oitava acima) fica visivelmente pior.
        const float tolerance = 0.010f + 0.35f * std::max (0.0f, 1.0f - best);
        int chosen = 0;
        for (int i = 0; i < numPeaks && chosen == 0; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            if (heights[k] >= best - tolerance
                || (heights[k] >= best - 0.25f && ! trulyLonger (peaks.data(), heights.data(), numPeaks, i, best)))
                chosen = peaks[k];
        }

        // Um salto brusco só vale se durar: segura o período anterior por alguns quadros.
        if (sinceVoiced < 3 && std::abs (chosen - lastLag) > 0.18 * lastLag)
        {
            // Descer de oitava exige mais prova: se a nota anterior continua clara, espera mais.
            const bool down = chosen > lastLag;
            int near = 0, patience = 4;
            for (int i = 0; i < numPeaks; ++i)
            {
                const int p = peaks[static_cast<std::size_t> (i)];
                if (std::abs (p - lastLag) < 0.12 * lastLag && heights[static_cast<std::size_t> (i)] > best - 0.25f)
                {
                    near = p;
                    patience = down && heights[static_cast<std::size_t> (i)] > best - 0.10f ? 15 : 4;
                }
            }
            if (near > 0 && heldFrames < patience)
            {
                chosen = near;
                ++heldFrames;
            }
            else
                heldFrames = 0;
        }
        else
            heldFrames = 0;

        // Precisão: mede vários ciclos de uma vez quando cabem.
        const auto c = static_cast<std::size_t> (chosen);
        double period = chosen + peakOffset (nsdf[c - 1], nsdf[c], nsdf[c + 1]);
        for (int k = 2; k * period < maxLag - 1; ++k)
        {
            int p = static_cast<int> (std::lround (k * period));
            if (nsdf[static_cast<std::size_t> (p) + 1] > nsdf[static_cast<std::size_t> (p)]) ++p;
            else if (nsdf[static_cast<std::size_t> (p) - 1] > nsdf[static_cast<std::size_t> (p)]) --p;
            const auto q = static_cast<std::size_t> (p);
            if (p > maxLag || nsdf[q] < 0.9f * nsdf[c] || nsdf[q] < nsdf[q - 1] || nsdf[q] < nsdf[q + 1])
                break;
            period = (p + peakOffset (nsdf[q - 1], nsdf[q], nsdf[q + 1])) / k;
        }
        lagOut = period;
        clarityOut = std::min (1.0f, nsdf[c]);
    }

    // Onde a energia se concentra no ciclo em torno de "centre" (deslocamento e força 0..1).
    double energyCentre (double centre, double lag, double& strength) const
    {
        const auto mid = static_cast<std::int64_t> (std::llround (centre));
        const int h = std::max (2, static_cast<int> (std::lround (lag * 0.5)));
        double re = 0, im = 0, total = 1.0e-20;
        const double w = dsp::kPi / h, cw = std::cos (w), sw = std::sin (w);
        double cr = -1.0, ci = 0.0; // fase -pi
        for (int j = -h; j < h; ++j)
        {
            const double x = slow.at (mid + j), e = x * x;
            re += e * cr; im += e * ci; total += e;
            const double t = cr * cw - ci * sw;
            ci = cr * sw + ci * cw;
            cr = t;
        }
        strength = std::sqrt (re * re + im * im) / total;
        return std::atan2 (im, re) / w + static_cast<double> (mid) - centre;
    }

    // Estende as marcas até onde há som suficiente. Cada ciclo é achado por semelhança
    // com o anterior e puxado de leve para o centro da energia (o pulso da glote).
    void followMarks()
    {
        if (! last.voiced)
        {
            tracking = false;
            return;
        }
        const double lag = lastLag;
        const double limit = static_cast<double> (count - 2) - 0.5 * lag;
        if (! tracking)
        {
            markPos = (last.time + 1.0 + half) / factor - 1.0;
            double strength = 0;
            const double shift = energyCentre (markPos, lag, strength);
            if (strength > 0.05)
                markPos += shift;
            tracking = true;
            addMark();
        }
        // Teto de segurança; o normal é zero a três marcas por quadro.
        for (int guard = 0; guard < 32; ++guard)
        {
            const int reach = std::max (1, static_cast<int> (std::ceil (0.10 * lag)));
            if (markPos + lag + reach + 1 > limit)
                break;
            const int h = static_cast<int> (std::lround (lag * 0.5));
            const int n = 2 * h + 1;
            const auto from = static_cast<std::int64_t> (std::llround (markPos)) - h;
            const int base = static_cast<int> (std::lround (lag)) - reach;
            for (int i = 0; i < n; ++i)
                segA[static_cast<std::size_t> (i)] = slow.at (from + i);
            const int extent = n + 2 * reach + 2;
            for (int i = 0; i < extent; ++i)
                segB[static_cast<std::size_t> (i)] = slow.at (from + base - 1 + i);

            // Correlação normalizada pela energia do trecho comparado.
            double energy = 1.0e-12;
            for (int i = 0; i < n; ++i)
                energy += static_cast<double> (segB[static_cast<std::size_t> (i)]) * segB[static_cast<std::size_t> (i)];
            const int tries = 2 * reach + 3;
            int best = 1;
            for (int d = 0; d < tries; ++d)
            {
                score[static_cast<std::size_t> (d)] = static_cast<double> (dot (segA.data(), segB.data() + d, n)) / std::sqrt (energy);
                if (d + 1 < tries)
                {
                    const double gone = segB[static_cast<std::size_t> (d)], came = segB[static_cast<std::size_t> (d + n)];
                    energy = std::max (1.0e-12, energy + came * came - gone * gone);
                }
                if (d > 0 && d < tries - 1 && score[static_cast<std::size_t> (d)] > score[static_cast<std::size_t> (best)])
                    best = d;
            }
            const auto b = static_cast<std::size_t> (best);
            double step = lag;
            if (score[b] > 0 && score[b] >= score[b - 1] && score[b] >= score[b + 1])
                step = base - 1 + best + peakOffset (score[b - 1], score[b], score[b + 1]);
            markPos += step;

            double strength = 0;
            const double shift = energyCentre (markPos, lag, strength);
            markPos += std::clamp (0.15 * strength * shift, -0.02 * lag, 0.02 * lag);
            addMark();
        }
    }

    void addMark()
    {
        marks[static_cast<std::size_t> (numMarks % maxMarks)] = toInput (markPos);
        ++numMarks;
    }

    double fs = 48000.0, rate = 12000.0;
    int factor = 4, half = 32, minLag = 11, maxLag = 194, minWindow = 120, maxWindow = 180, span = 374;
    std::vector<float> fir;
    dsp::Biquad rumble;
    Tape slow;
    std::int64_t count = 0;

    std::array<float, maxSpan> buf {};
    std::array<double, maxSpan + 1> cumulative {};
    std::array<float, maxLags> nsdf {};
    std::array<float, maxSpan> segA {}, segB {};
    std::array<double, 128> score {};

    Frame last;
    double lastLag = 0.0, pendingLag = 0.0;
    int heldFrames = 0, pending = 0, sinceVoiced = 1000;

    std::array<double, maxMarks> marks {};
    std::int64_t numMarks = 0;
    double markPos = 0.0;
    bool tracking = false;
};
} // namespace coro
