#pragma once
#include "../../common/dsp/Filters.h"
#include "RoomModel.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// Peças do RoomEngine: linha circular lida em trechos, parâmetro suavizado que chega ao alvo,
// ajuste da absorção por banda e a cauda (FDN de 16 linhas). Sem alocar fora de prepare().
namespace sala
{
constexpr int chunkSize = 32; // o motor trabalha em trechos de até 32 amostras
constexpr int numLines = 16;

// Buffer circular com as primeiras amostras repetidas no fim, para ler um trecho contínuo.
class ChunkLine
{
public:
    void prepare (int maxDelay)
    {
        int size = 64;
        while (size < maxDelay + chunkSize + 8)
            size *= 2;
        mask = size - 1;
        data.assign (static_cast<std::size_t> (size + guard), 0.0f);
    }

    void reset() { std::fill (data.begin(), data.end(), 0.0f); }
    int length() const { return mask + 1; }

    // "position" = nº da amostra escrita; lê-se com position - atraso.
    void write (std::int64_t position, const float* in, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const int k = static_cast<int> ((position + i) & mask);
            data[static_cast<std::size_t> (k)] = in[i];
            if (k < guard)
                data[static_cast<std::size_t> (k + mask + 1)] = in[i];
        }
    }

    const float* at (std::int64_t position) const { return data.data() + (position & mask); }

private:
    static constexpr int guard = chunkSize + 8;
    std::vector<float> data;
    int mask = 0;
};

// Suavizador de primeira ordem que termina exatamente no alvo.
class Glide
{
public:
    void prepare (double rate, double seconds) { coeff = 1.0 - std::exp (-1.0 / (seconds * rate)); }
    void setTarget (double t) { target = t; }
    void snap() { value = target; }
    bool moving() const { return value != target; }
    float current() const { return static_cast<float> (value); }
    float next()
    {
        const double diff = target - value;
        value = std::fabs (diff) <= 1.0e-5 ? target : value + coeff * diff;
        return static_cast<float> (value);
    }

private:
    double coeff = 1, target = 0, value = 0;
};

// Filtro de variável de estado (integração trapezoidal): o corte pode deslizar sem estalar.
class SweepFilter
{
public:
    void set (double sampleRate, double f, double q = 0.7071)
    {
        const double g = std::tan (dsp::kPi * std::clamp (f, 5.0, sampleRate * 0.45) / sampleRate);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() { s1 = s2 = 0; }

    double low (double x) { return run (x).low; }
    double high (double x) { const auto o = run (x); return x - k * o.band - o.low; }

private:
    struct Out { double band, low; };

    Out run (double x)
    {
        const double v3 = x - s2, band = a1 * s1 + a2 * v3, lowOut = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0 * band - s1;
        s2 = 2.0 * lowOut - s2;
        return { band, lowOut };
    }

    double k = 1.4142, a1 = 1, a2 = 0, a3 = 0, s1 = 0, s2 = 0;
};

// Queda por segundo da cauda, em dB, como um ganho geral mais seis degraus de agudos. Os seis
// filtros de primeira ordem ficam entre as bandas de oitava; os degraus saem por mínimos quadrados.
class DecayFit
{
public:
    static constexpr int steps = detail::numInternalBands - 1, terms = steps + 1;
    using Curve = std::array<double, terms>; // [0] = geral, depois os degraus (dB/s)

    void prepare (double sampleRate)
    {
        for (int k = 0; k < steps; ++k)
            corner[idx (k)] = std::tan (dsp::kPi * std::min (125.0 * std::pow (2.0, k + 0.5), sampleRate * 0.4) / sampleRate);

        std::array<std::array<double, terms>, terms> m {}, a {}; // m: resposta em cada banda; a: equações normais
        for (int b = 0; b < terms; ++b)
        {
            m[idx (b)][0] = 1.0;
            for (int k = 0; k < steps; ++k)
                m[idx (b)][idx (k + 1)] = stepShape (k, 125.0 * std::pow (2.0, b), sampleRate);
        }
        for (int i = 0; i < terms; ++i)
            for (int j = 0; j < terms; ++j)
            {
                for (int b = 0; b < terms; ++b)
                    a[idx (i)][idx (j)] += m[idx (b)][idx (i)] * m[idx (b)][idx (j)];
                if (i == j && i > 0)
                    a[idx (i)][idx (j)] += 0.002; // segura degraus exagerados
                solver[idx (i)][idx (j)] = m[idx (j)][idx (i)];
            }

        // Gauss-Jordan: solver passa a ser inversa (a) * transposta (m).
        for (int i = 0; i < terms; ++i)
        {
            int pivot = i;
            for (int r = i + 1; r < terms; ++r)
                if (std::fabs (a[idx (r)][idx (i)]) > std::fabs (a[idx (pivot)][idx (i)]))
                    pivot = r;
            std::swap (a[idx (i)], a[idx (pivot)]);
            std::swap (solver[idx (i)], solver[idx (pivot)]);
            const double inv = 1.0 / a[idx (i)][idx (i)];
            for (int j = 0; j < terms; ++j) { a[idx (i)][idx (j)] *= inv; solver[idx (i)][idx (j)] *= inv; }
            for (int r = 0; r < terms; ++r)
            {
                const double f = r == i ? 0.0 : a[idx (r)][idx (i)];
                for (int j = 0; j < terms; ++j) { a[idx (r)][idx (j)] -= f * a[idx (i)][idx (j)]; solver[idx (r)][idx (j)] -= f * solver[idx (i)][idx (j)]; }
            }
        }

        for (int g = 0; g < gridSize; ++g)
            grid[idx (g)] = std::tan (dsp::kPi * std::min (30.0 * std::pow (2.0, 0.33 * g), 0.49 * sampleRate) / sampleRate);
        for (int b = 0; b < terms; ++b)
            bandWarp[idx (b)] = std::tan (dsp::kPi * 125.0 * std::pow (2.0, b) / sampleRate);
    }

    // Para uma linha de "seconds". Degraus grandes se espalham mais que os pequenos, então a
    // solução linear é corrigida com a resposta exata dos filtros; vale a melhor tentativa.
    Curve fit (const Params& p, double seconds) const
    {
        std::array<double, terms> missing {};
        for (int b = 0; b < terms; ++b)
            missing[idx (b)] = -60.0 / detail::rt60 (p, b);
        // Filtros de primeira ordem não fazem degraus íngremes: acima de 4 kHz, no máximo 3 dB a mais por volta.
        missing[idx (terms - 1)] = std::max (missing[idx (terms - 1)], missing[idx (terms - 2)] - 3.0 / seconds);
        const auto wanted = missing;
        Curve c {}, best {};
        double bestError = 1.0e30;
        for (int pass = 0; pass < 6; ++pass)
        {
            for (int i = 0; i < terms; ++i)
                for (int b = 0; b < terms; ++b)
                    c[idx (i)] += solver[idx (i)][idx (b)] * missing[idx (b)];
            for (int b = 0; b < terms; ++b)
                missing[idx (b)] = wanted[idx (b)] - response (c, bandWarp[idx (b)], seconds);
            double error = 0;
            for (int b = 0; b < numBands; ++b)
                error = std::max (error, std::fabs (missing[idx (b)] / wanted[idx (b)]));
            if (error >= bestError)
                break;
            bestError = error;
            best = c;
        }
        c = best;

        // Nenhuma frequência pode crescer: a pior ainda cai 60 dB em 70 s.
        double peak = c[0];
        for (double w : grid)
            peak = std::max (peak, response (c, w, seconds));
        c[0] -= std::max (0.0, peak + 60.0 / 70.0);
        return c;
    }

    // Queda em dB/s numa linha de "seconds", para w = tan (pi f / fs).
    double response (const Curve& c, double w, double seconds) const
    {
        double ratio = 1.0;
        for (int k = 0; k < steps; ++k)
        {
            const double g = dsp::dbToGain (c[idx (k + 1)] * seconds), w2 = w * w, c2 = corner[idx (k)] * corner[idx (k)];
            ratio *= (g * w2 + c2) / (w2 / g + c2);
        }
        return c[0] + 10.0 * std::log10 (ratio) / seconds;
    }

    double cornerOf (int k) const { return corner[idx (k)]; }

private:
    static constexpr int gridSize = 29; // 30 Hz a 18 kHz
    static constexpr std::size_t idx (int i) { return static_cast<std::size_t> (i); }

    // Parte de um degrau pequeno (em dB) já presente na frequência f.
    double stepShape (int k, double f, double sampleRate) const
    {
        const double w = std::tan (dsp::kPi * f / sampleRate), c = corner[idx (k)];
        return w * w / (w * w + c * c);
    }

    std::array<double, steps> corner {};
    std::array<std::array<double, terms>, terms> solver {};
    std::array<double, gridSize> grid {};
    std::array<double, terms> bandWarp {};
};

// Cauda: 16 linhas de atraso realimentadas por uma matriz de Hadamard (não ganha nem perde
// energia). Toda a queda vem dos filtros de absorção de cada linha.
class TailNetwork
{
public:
    static constexpr double maxModulation = 0.0006; // segundos

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines)
            l.prepare (static_cast<int> (0.16 * fs));
        fit.prepare (fs);
        fadeLength = std::max (1, static_cast<int> (0.01 * fs / chunkSize)) * chunkSize;
        slew = 1.0 - std::exp (-chunkSize / (0.05 * fs));
        for (auto* g : { &hold, &depth })
            g->prepare (fs / chunkSize, 0.03);
        snapped = false;
    }

    void reset()
    {
        for (auto& l : lines)
            l.reset();
        for (auto& s : shelfState)
            s.fill (0.0f);
        for (int i = 0; i < numLines; ++i)
        {
            phase[u (i)] = 0.618034 * i - std::floor (0.618034 * i);
            offset[u (i)] = 0;
        }
        snapped = false;
    }

    // Tempo médio das linhas: segue o livre caminho médio da sala, mas nunca tão curto que a cauda soe metálica.
    static double meanDelay (const Params& p)
    {
        const double t = detail::dimensions (p).meanFreePath() / speedOfSound;
        return std::sqrt (t * t + 0.017 * 0.017);
    }

    void setRoom (const Params& p)
    {
        static constexpr double ratio[numLines] = { 1.000, 0.527, 1.363, 0.713, 1.571, 0.613, 1.171, 0.811, 1.473, 0.569, 0.921, 1.267, 0.661, 1.687, 0.763, 1.087 };
        const auto d = detail::dimensions (p);
        const double axis[3] = { d.w, d.l, d.h }, middle = std::cbrt (d.volume());
        for (int i = 0; i < numLines; ++i)
        {
            // Cada linha puxa um pouco para uma das três dimensões.
            const double shape = std::clamp (std::pow (axis[i % 3] / middle, 0.25), 0.75, 1.35);
            const double time = std::clamp (meanDelay (p) * ratio[i] * shape, 0.005, 0.15);
            wantedLength[u (i)] = nextPrime (static_cast<int> (time * fs));
        }
        
        // Dois ajustes, para a linha mais curta e a mais longa; as outras ficam entre eles.
        const auto range = std::minmax_element (wantedLength.begin(), wantedLength.end());
        for (std::size_t e = 0; e < 2; ++e)
        {
            wantedEnds[e] = (e == 0 ? *range.first : *range.second) / fs;
            wantedCurves[e] = fit.fit (p, wantedEnds[e]);
        }
    }

    void setFreeze (bool on) { frozen = on; hold.setTarget (on ? 1.0 : 0.0); }
    void setMotion (double amount) { motion = amount; }

    // Média real das linhas, em segundos: dá o nível da cauda.
    double wantedMean() const
    {
        double sum = 0;
        for (int n : wantedLength)
            sum += n;
        return sum / (numLines * fs);
    }

    // Uma vez a cada trecho inteiro.
    void tick()
    {
        // Congelada, a cauda fica sem modulação: a leitura fracionária comeria os agudos.
        depth.setTarget (frozen ? 0.0 : motion);
        if (! snapped)
        {
            length = nextLength = wantedLength;
            for (int i = 0; i < numLines; ++i)
                seconds[u (i)] = wantedLength[u (i)] / fs;
            curves = wantedCurves;
            ends = wantedEnds;
            hold.snap();
            depth.snap();
            fadingLine = -1;
            fadePause = lastFaded = 0;
            snapped = true;
            updateFilters();
        }
        else
        {
            const float before = hold.current();
            bool changed = hold.next() != before;
            for (std::size_t e = 0; e < 2; ++e)
            {
                changed = approach (ends[e], wantedEnds[e], 1.0e-7) || changed;
                for (int k = 0; k < DecayFit::terms; ++k)
                    changed = approach (curves[e][u (k)], wantedCurves[e][u (k)], 1.0e-4) || changed;
            }
            for (int i = 0; i < numLines; ++i)
                changed = approach (seconds[u (i)], nextLength[u (i)] / fs, 1.0e-7) || changed;
            if (changed)
                updateFilters();
        }

        // Tamanho novo: uma linha por vez, com passagem cruzada e uma pausa igual entre elas. Não
        // desliza a afinação, e a pequena perda de cada passagem não chega a apagar a cauda.
        if (fadingLine >= 0 && fadePosition >= fadeLength)
        {
            length[u (fadingLine)] = nextLength[u (fadingLine)];
            fadingLine = -1;
            fadePause = fadeLength;
        }
        else if (fadePause > 0)
            fadePause -= chunkSize;
        if (fadingLine < 0 && fadePause <= 0 && ! frozen)
            for (int k = 0; k < numLines && fadingLine < 0; ++k)
            {
                lastFaded = (lastFaded + 5) % numLines;
                if (wantedLength[u (lastFaded)] != length[u (lastFaded)])
                {
                    fadingLine = lastFaded;
                    nextLength[u (fadingLine)] = wantedLength[u (fadingLine)];
                    fadePosition = 0;
                }
            }

        const double swing = depth.next() * maxModulation * fs;
        for (int i = 0; i < numLines; ++i)
        {
            auto& ph = phase[u (i)];
            ph += (0.31 + 0.053 * i) * chunkSize / fs;
            ph -= std::floor (ph);
            const double target = swing * std::sin (2 * dsp::kPi * ph);
            offsetStep[u (i)] = (target - offset[u (i)]) / chunkSize;
        }
    }

    static constexpr int maxPairs = 3;

    // inL/inR entram; cada par de "out" recebe a cauda de um microfone (substituindo): a mesma sala,
    // com ondas que chegam em outra ordem.
    void process (std::int64_t position, const float* inL, const float* inR, float (*out)[2][chunkSize], int pairs, int n)
    {
        float bus[chunkSize][numLines];
        for (int i = 0; i < numLines; ++i)
        {
            readLine (i, position, length[u (i)], n, bus, false);
            if (i == fadingLine)
                readLine (i, position, nextLength[u (i)], n, bus, true);
            offset[u (i)] += offsetStep[u (i)] * n;
        }
        if (fadingLine >= 0)
            fadePosition += n;

        for (int s = 0; s < n; ++s)
        {
            float* x = bus[s];
            for (int k = 0; k < DecayFit::steps; ++k)
            {
                float* z = shelfState[u (k)].data();
                const auto& c = shelf[u (k)];
                for (int i = 0; i < numLines; ++i)
                {
                    const float y = c.b0[u (i)] * x[i] + z[i];
                    z[i] = c.b1[u (i)] * x[i] - c.a1[u (i)] * y + 1.0e-24f; // evita denormais
                    x[i] = y;
                }
            }
            for (int i = 0; i < numLines; ++i)
                x[i] *= lineGain[u (i)];

            for (int k = 0; k < pairs; ++k)
            {
                float l = 0, r = 0;
                for (int i = 0; i < numLines; ++i)
                {
                    l += leftSign[k][i] * x[i];
                    r += rightSign[k][i] * x[i];
                }
                out[k][0][s] = l;
                out[k][1][s] = r;
            }

            hadamard (x);
            const float a = 0.25f * inL[s], b = 0.25f * inR[s];
            for (int i = 0; i < numLines; ++i)
                x[i] = 0.25f * x[i] + inputSign[i] * (i % 2 == 0 ? a : b);
        }

        float column[chunkSize];
        for (int i = 0; i < numLines; ++i)
        {
            // A saída i volta para a linha i + 5: sem isso a matriz desfaria a si mesma a cada duas voltas.
            const int to = (i + 5) % numLines;
            for (int s = 0; s < n; ++s)
                column[s] = bus[s][i];
            lines[u (to)].write (position, column, n);
        }
    }

private:
    static constexpr std::size_t u (int i) { return static_cast<std::size_t> (i); }

    // Sinais sem parentesco com as linhas da matriz, para a saída não virar uma linha só.
    static constexpr float inputSign[numLines] = { 1, 1, 1, 1, 1, -1, 1, -1, 1, 1, -1, -1, 1, -1, -1, 1 };
    // Os seis conjuntos também não têm parentesco entre si.
    static constexpr float leftSign[maxPairs][numLines]  = { { 1, 1, 1, -1, 1, 1, 1, -1, 1, 1, 1, -1, -1, -1, -1, 1 },
                                                             { 1, -1, 1, 1, 1, -1, 1, 1, 1, -1, 1, 1, -1, 1, -1, -1 },
                                                             { 1, -1, -1, -1, 1, -1, -1, -1, 1, -1, -1, -1, -1, 1, 1, 1 } };
    static constexpr float rightSign[maxPairs][numLines] = { { 1, 1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1, 1, -1, 1 },
                                                             { 1, 1, -1, 1, 1, 1, -1, 1, 1, 1, -1, 1, -1, -1, 1, -1 },
                                                             { 1, 1, 1, -1, -1, -1, -1, 1, 1, 1, 1, -1, 1, 1, 1, -1 } };

    struct Shelf { std::array<float, numLines> b0 {}, b1 {}, a1 {}; };

    static int nextPrime (int n)
    {
        for (n |= 1;; n += 2)
        {
            bool prime = true;
            for (int d = 3; d * d <= n && prime; d += 2)
                prime = n % d != 0;
            if (prime)
                return n;
        }
    }

    bool approach (double& value, double target, double tolerance) const
    {
        if (value == target)
            return false;
        value += slew * (target - value);
        if (std::fabs (value - target) < tolerance)
            value = target;
        return true;
    }

    void updateFilters()
    {
        const double active = 1.0 - static_cast<double> (hold.current());
        for (int i = 0; i < numLines; ++i)
        {
            const double scale = seconds[u (i)] * active;
            const double mix = std::clamp ((seconds[u (i)] - ends[0]) / std::max (1.0e-4, ends[1] - ends[0]), 0.0, 1.0);
            const auto curve = [&] (int k) { return curves[0][u (k)] + mix * (curves[1][u (k)] - curves[0][u (k)]); };
            lineGain[u (i)] = static_cast<float> (dsp::dbToGain (curve (0) * scale));
            for (int k = 0; k < DecayFit::steps; ++k)
            {
                const double root = dsp::dbToGain (0.5 * curve (k + 1) * scale), c = fit.cornerOf (k), norm = 1.0 / (1.0 / root + c);
                auto& f = shelf[u (k)];
                f.b0[u (i)] = static_cast<float> ((root + c) * norm);
                f.b1[u (i)] = static_cast<float> ((c - root) * norm);
                f.a1[u (i)] = static_cast<float> ((c - 1.0 / root) * norm);
            }
        }
    }

    void readLine (int i, std::int64_t position, int delay, int n, float (*bus)[numLines], bool blend)
    {
        const auto& line = lines[u (i)];
        const double start = offset[u (i)], step = offsetStep[u (i)];
        const float fadeStep = 1.0f / static_cast<float> (fadeLength);
        for (int s = 0; s < n; ++s)
        {
            float v;
            if (start == 0.0 && step == 0.0)
                v = *line.at (position + s - delay);
            else
            {
                const double shift = start + step * (s + 1), whole = std::floor (shift);
                const float t = static_cast<float> (shift - whole);
                const float* x = line.at (position + s - delay + static_cast<std::int64_t> (whole) - 1);
                const float c1 = 0.5f * (x[2] - x[0]);
                const float c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
                const float c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
                v = ((c3 * t + c2) * t + c1) * t + x[1];
            }
            if (blend)
                bus[s][i] += (v - bus[s][i]) * (static_cast<float> (fadePosition + s + 1) * fadeStep);
            else
                bus[s][i] = v;
        }
    }

    static void hadamard (float* x)
    {
        for (int half = 1; half < numLines; half *= 2)
            for (int i = 0; i < numLines; i += 2 * half)
                for (int j = i; j < i + half; ++j)
                {
                    const float a = x[j], b = x[j + half];
                    x[j] = a + b;
                    x[j + half] = a - b;
                }
    }

    double fs = 48000, slew = 1, motion = 0;
    std::array<ChunkLine, numLines> lines;
    DecayFit fit;
    std::array<DecayFit::Curve, 2> curves {}, wantedCurves {}; // linha mais curta e mais longa
    std::array<double, 2> ends {}, wantedEnds {};
    std::array<int, numLines> length {}, nextLength {}, wantedLength {};
    std::array<double, numLines> seconds {}, phase {}, offset {}, offsetStep {};
    std::array<Shelf, DecayFit::steps> shelf {};
    std::array<std::array<float, numLines>, DecayFit::steps> shelfState {};
    std::array<float, numLines> lineGain {};
    Glide hold, depth;
    int fadingLine = -1, fadePosition = 0, fadePause = 0, fadeLength = chunkSize, lastFaded = 0;
    bool frozen = false, snapped = false;
};

// Espalha os ataques: quatro passa-tudo em série, que não mudam o timbre. Antes da cauda, nas
// reflexões de segunda batida em diante e nos ecos de longe, que voltam de uma encosta inteira.
class Diffuser
{
public:
    enum Kind { tail = 0, scatter, hillside };

    void prepare (double sampleRate, Kind kind, bool right)
    {
        // scatter é igual nos dois lados: a diferença entre os ouvidos vem só da direção.
        static constexpr double table[3][2][stages] = { { { 2.13, 3.67, 5.41, 7.93 }, { 2.29, 3.49, 5.77, 7.57 } },
                                                        { { 0.83, 1.37, 2.11, 3.19 }, { 0.83, 1.37, 2.11, 3.19 } },
                                                        { { 5.31, 8.93, 14.1, 21.7 }, { 5.83, 8.17, 15.3, 20.3 } } };
        const auto& ms = table[kind];
        for (std::size_t k = 0; k < stages; ++k)
        {
            line[k].assign (static_cast<std::size_t> (ms[right ? 1 : 0][k] * sampleRate / 1000.0), 0.0f);
            index[k] = 0;
        }
    }

    void reset() { for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f); }

    float process (float x, float amount)
    {
        for (std::size_t k = 0; k < stages; ++k)
        {
            float& cell = line[k][index[k]];
            const float delayed = cell, v = x - amount * delayed + 1.0e-24f;
            x = delayed + amount * v;
            cell = v;
            if (++index[k] == line[k].size())
                index[k] = 0;
        }
        return x;
    }

private:
    static constexpr std::size_t stages = 4;
    std::array<std::vector<float>, stages> line;
    std::array<std::size_t, stages> index {};
};
} // namespace sala
