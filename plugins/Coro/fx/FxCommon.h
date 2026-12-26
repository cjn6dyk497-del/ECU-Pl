#pragma once

// Peças pequenas usadas pelos efeitos do Coro. Sem JUCE.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "../../../common/dsp/DelayLine.h"
#include "../../../common/dsp/Filters.h"
#include "../CoroParams.h"

namespace coro::fx
{
// Coeficientes são refeitos a cada kTick amostras, contadas dentro do motor:
// assim o resultado não depende do tamanho do bloco.
constexpr int kTick = 32;

inline double lerp (double a, double b, double t) { return a + (b - a) * t; }
inline double lerpLog (double a, double b, double t) { return a * std::pow (b / a, t); }
inline double onePole (double fs, double seconds) { return 1.0 - std::exp (-1.0 / (seconds * fs)); }
inline double percent (float v) { return std::clamp (static_cast<double> (v) * 0.01, 0.0, 1.0); }
inline double midiToHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

// Entrada inválida (NaN, infinito) não pode contaminar filtros e realimentações.
inline double safe (float x) { return std::isfinite (x) ? std::clamp (static_cast<double> (x), -16.0, 16.0) : 0.0; }

// Suavizador que chega exatamente ao alvo.
class Glide
{
public:
    void prepare (double rate, double seconds) { coeff = onePole (rate, seconds); }
    void set (double t) { target = t; }
    void snap() { value = target; }
    double next()
    {
        value += coeff * (target - value);
        if (std::abs (target - value) < 1.0e-6)
            value = target;
        return value;
    }
    double current() const { return value; }
    bool moving() const { return value != target; }

private:
    double coeff = 1.0, target = 0.0, value = 0.0;
};

// Pesos por modo: a troca é uma passagem gradual e a soma é sempre 1.
template <int N>
class ModeFade
{
public:
    void prepare (double rate, double seconds)
    {
        for (auto& g : weights)
            g.prepare (rate, seconds);
    }
    void set (int mode)
    {
        const int m = std::clamp (mode, 0, N - 1);
        for (int i = 0; i < N; ++i)
            weights[static_cast<std::size_t> (i)].set (i == m ? 1.0 : 0.0);
    }
    void snap() { for (auto& g : weights) g.snap(); }
    void next() { for (auto& g : weights) g.next(); }
    double operator[] (int i) const { return weights[static_cast<std::size_t> (i)].current(); }

private:
    std::array<Glide, static_cast<std::size_t> (N)> weights;
};

class Random
{
public:
    explicit Random (std::uint32_t seed = 0x1234567u) : start (seed), state (seed) {}
    void reset() { state = start; }
    float bipolar() { return static_cast<float> (static_cast<std::int32_t> (next())) * 4.6566129e-10f; }
    double unipolar() { return static_cast<double> (next()) * 2.3283064365386963e-10; }

private:
    std::uint32_t next()
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }
    std::uint32_t start, state;
};

// Mantém o som processado no volume da entrada (energia média, lenta o bastante
// para não achatar a dinâmica). "prior" vale enquanto não há sinal para medir.
class LevelMatch
{
public:
    void prepare (double fs, double seconds = 0.25) { coeff = onePole (fs, seconds); reset(); }
    void reset() { ein = eout = 0.0; }
    void setPrior (double g) { priorInv2 = 1.0 / (g * g); }
    void setRange (double low, double high) { lo = low; hi = high; }
    double next (double inL, double inR, double outL, double outR)
    {
        constexpr double eps = 1.0e-7;
        ein += coeff * (inL * inL + inR * inR - ein);
        eout += coeff * (outL * outL + outR * outR - eout);
        return std::clamp (std::sqrt ((ein + eps) / (eout + eps * priorInv2)), lo, hi);
    }

private:
    double coeff = 0.001, ein = 0.0, eout = 0.0, priorInv2 = 1.0, lo = 0.02, hi = 4.0;
};

// Curvas de saturação com a sua antiderivada.
struct TanhShape
{
    static double f (double x) { return std::tanh (x); }
    static double F (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)); }
};
struct TapeShape
{
    static double f (double x) { return x / std::sqrt (1.0 + x * x); }
    static double F (double x) { return std::sqrt (1.0 + x * x); }
};
struct ClipShape // corte duro e assimétrico
{
    static constexpr double top = 1.0, bottom = -0.72;
    static double f (double x) { return std::clamp (x, bottom, top); }
    static double F (double x)
    {
        if (x > top) return top * x - 0.5 * top * top;
        if (x < bottom) return bottom * x - 0.5 * bottom * bottom;
        return 0.5 * x * x;
    }
};

// Antialiasing por antiderivada. A média de meia amostra é desfeita por um filtro
// de um polo, então o som sai alinhado ao original (atraso de ~0,1 amostra).
template <typename Shape>
class Adaa
{
public:
    void reset (double x = 0.0) { x1 = x; F1 = Shape::F (x); y1 = Shape::f (x); }
    double process (double x)
    {
        const double Fx = Shape::F (x), dx = x - x1;
        const double y = std::abs (dx) > 1.0e-6 ? (Fx - F1) / dx : Shape::f (0.5 * (x + x1));
        x1 = x;
        F1 = Fx;
        y1 = 1.6 * y - 0.6 * y1;
        return y1;
    }

private:
    double x1 = 0.0, F1 = Shape::F (0.0), y1 = 0.0;
};

// Curva suave de 0 a 1, sem quina nas pontas. smooth (1 - x) = 1 - smooth (x).
inline double smoothStep (double x) { return x * x * (3.0 - 2.0 * x); }

// Relógio musical em semínimas: segue o DAW tocando e continua sozinho parado.
class BeatClock
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { pos = 0.0; }
    void set (const Context& c)
    {
        bpm = std::isfinite (c.bpm) && c.bpm > 0.0 ? std::clamp (c.bpm, 20.0, 999.0) : 120.0;
        step = bpm / (60.0 * fs);
        if (c.playing && std::isfinite (c.ppq))
            pos = c.ppq;
    }
    double position() const { return pos; }
    double samplesPerBeat() const { return 60.0 * fs / bpm; }
    void advance() { pos += step; }

private:
    double fs = 48000.0, bpm = 120.0, pos = 0.0, step = 120.0 / (60.0 * 48000.0);
};

inline double divisionBeats (int d)
{
    switch (d)
    {
        case div1_4:   return 1.0;
        case div1_8T:  return 1.0 / 3.0;
        case div1_16:  return 0.25;
        case div1_16T: return 1.0 / 6.0;
        case div1_32:  return 0.125;
        default:       return 0.5;
    }
}

inline bool isOdd (double index) { return std::fmod (std::abs (index), 2.0) > 0.5; }
} // namespace coro::fx
