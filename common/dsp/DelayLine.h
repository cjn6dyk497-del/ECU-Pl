#pragma once

// Linha de atraso circular com leitura fracionária (Hermite de 4 pontos).

#include <cmath>
#include <cstddef>
#include <vector>

namespace dsp
{

class DelayLine
{
public:
    void prepare (std::size_t maxSamples)
    {
        std::size_t size = 1;
        while (size < maxSamples + 4)
            size <<= 1;
        buffer.assign (size, 0.0f);
        mask = size - 1;
        writeIndex = 0;
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writeIndex = 0;
    }

    void push (float x)
    {
        buffer[writeIndex] = x;
        writeIndex = (writeIndex + 1) & mask;
    }

    // Lê "delay" amostras atrás da última escrita (delay >= 1).
    double read (double delay) const
    {
        const double pos = static_cast<double> (writeIndex) - 1.0 - delay;
        const double floorPos = std::floor (pos);
        const double t = pos - floorPos;
        const auto i = static_cast<std::ptrdiff_t> (floorPos);
        const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    // Leitura inteira (mais barata), para atrasos fixos.
    float readInt (std::size_t delay) const
    {
        return buffer[(writeIndex - 1 - delay) & mask];
    }

private:
    double at (std::ptrdiff_t i) const { return buffer[static_cast<std::size_t> (i) & mask]; }

    std::vector<float> buffer;
    std::size_t mask = 0, writeIndex = 0;
};

} // namespace dsp
