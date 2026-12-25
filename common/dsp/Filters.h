#pragma once

// Filtros compartilhados pelos plugins. Sem dependência do JUCE.

#include <algorithm>
#include <cmath>

namespace dsp
{

constexpr double kPi = 3.14159265358979323846;

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

// Biquad (fórmulas do "Audio EQ Cookbook" de R. Bristow-Johnson),
// forma direta transposta II, estado em double.
class Biquad
{
public:
    void lowPass (double fs, double f, double q = 0.7071)
    {
        const auto [cosw, alpha] = prewarp (fs, f, q);
        set ((1 - cosw) / 2, 1 - cosw, (1 - cosw) / 2, 1 + alpha, -2 * cosw, 1 - alpha);
    }

    void highPass (double fs, double f, double q = 0.7071)
    {
        const auto [cosw, alpha] = prewarp (fs, f, q);
        set ((1 + cosw) / 2, -(1 + cosw), (1 + cosw) / 2, 1 + alpha, -2 * cosw, 1 - alpha);
    }

    void peak (double fs, double f, double q, double gainDb)
    {
        const double a = std::pow (10.0, gainDb / 40.0);
        const auto [cosw, alpha] = prewarp (fs, f, q);
        set (1 + alpha * a, -2 * cosw, 1 - alpha * a, 1 + alpha / a, -2 * cosw, 1 - alpha / a);
    }

    void lowShelf (double fs, double f, double gainDb)
    {
        const double a = std::pow (10.0, gainDb / 40.0);
        const auto [cosw, alpha] = prewarp (fs, f, 0.7071);
        const double s = 2 * std::sqrt (a) * alpha;
        set (a * ((a + 1) - (a - 1) * cosw + s), 2 * a * ((a - 1) - (a + 1) * cosw), a * ((a + 1) - (a - 1) * cosw - s),
             (a + 1) + (a - 1) * cosw + s, -2 * ((a - 1) + (a + 1) * cosw), (a + 1) + (a - 1) * cosw - s);
    }

    void highShelf (double fs, double f, double gainDb)
    {
        const double a = std::pow (10.0, gainDb / 40.0);
        const auto [cosw, alpha] = prewarp (fs, f, 0.7071);
        const double s = 2 * std::sqrt (a) * alpha;
        set (a * ((a + 1) + (a - 1) * cosw + s), -2 * a * ((a - 1) + (a + 1) * cosw), a * ((a + 1) + (a - 1) * cosw - s),
             (a + 1) - (a - 1) * cosw + s, 2 * ((a - 1) - (a + 1) * cosw), (a + 1) - (a - 1) * cosw - s);
    }

    void reset() { z1 = z2 = 0.0; }

    double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

private:
    struct Warp { double cosw, alpha; };

    static Warp prewarp (double fs, double f, double q)
    {
        const double w0 = 2 * kPi * std::clamp (f, 5.0, fs * 0.45) / fs;
        return { std::cos (w0), std::sin (w0) / (2 * q) };
    }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0;
        a1 = na1 / na0; a2 = na2 / na0;
    }

    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;
};

// Remove nível DC (que aparece com saturação assimétrica).
class DcBlocker
{
public:
    void prepare (double fs) { r = 1.0 - 2 * kPi * 10.0 / fs; reset(); }
    void reset() { x1 = y1 = 0.0; }

    double process (double x)
    {
        const double y = x - x1 + r * y1;
        x1 = x; y1 = y;
        return y;
    }

private:
    double r = 0.999, x1 = 0, y1 = 0;
};

// Suavizador de primeira ordem para parâmetros (evita "zíper").
class Smoother
{
public:
    void prepare (double fs, double seconds = 0.02) { coeff = 1.0 - std::exp (-1.0 / (seconds * fs)); }
    void setTarget (double t) { target = t; }
    void snap() { value = target; }
    double next() { value += coeff * (target - value); return value; }
    double current() const { return value; }

private:
    double coeff = 1.0, target = 0.0, value = 0.0;
};

} // namespace dsp
