#pragma once
#include "SalaParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <vector>

// Geometria da sala: a mesma conta alimenta o som (RoomEngine) e o desenho.
//
// Sala retangular pelo método das fontes-imagem: cada reflexão é um som direto vindo de uma
// cópia espelhada da fonte. O tempo de queda vem da fórmula de Eyring, com a absorção do ar.
//
// Eixos em metros: x da esquerda para a direita, y da frente (0) para o fundo, z do piso para
// o teto. O ouvinte olha para y = 0.
namespace sala
{
constexpr int numBands = 6; // 125, 250, 500, 1000, 2000, 4000 Hz
constexpr double speedOfSound = 343.0;

// Fonte-imagem: a posição (em metros, pode cair fora da sala) de onde a reflexão parece vir.
// Só geometria e materiais: não inclui preDelay, early nem os outros níveis.
struct Reflection
{
    double x = 0, y = 0, z = 0;
    int order = 0;              // 0 = som direto; nº de batidas
    double delay = 0;           // segundos da fonte até o ouvinte (o som direto também tem o seu)
    double gain = 1;            // média das bandas, já com distância e absorção; som direto = 1
    std::array<double, numBands> bandGain {};
    double azimuth = 0;         // radianos; 0 = frente, positivo = direita
};

struct Position { double x = 0, y = 0, z = 0; };

namespace detail
{
    // Banda extra de 8 kHz, só para o motor saber como a queda continua acima de 4 kHz.
    constexpr int numInternalBands = numBands + 1;

    // Absorção (0..1) em 125, 250, 500, 1k, 2k e 4k Hz: valores típicos das tabelas de acústica.
    inline double absorption (int material, int band)
    {
        static constexpr double table[numMaterials][numBands] = {
            { 0.02, 0.03, 0.03, 0.03, 0.04, 0.07 }, // concreto áspero
            { 0.03, 0.03, 0.03, 0.04, 0.05, 0.07 }, // tijolo aparente
            { 0.15, 0.11, 0.10, 0.07, 0.06, 0.07 }, // madeira
            { 0.35, 0.25, 0.18, 0.12, 0.07, 0.04 }, // vidro de janela
            { 0.01, 0.01, 0.01, 0.01, 0.02, 0.02 }, // azulejo, mármore
            { 0.14, 0.10, 0.06, 0.05, 0.04, 0.03 }, // reboco sobre ripas
            { 0.02, 0.06, 0.14, 0.37, 0.60, 0.65 }, // carpete grosso
            { 0.14, 0.35, 0.55, 0.72, 0.70, 0.65 }, // cortina pesada franzida
            { 0.11, 0.30, 0.68, 0.90, 0.94, 0.95 }, // espuma acústica de 5 cm
        };
        return table[std::clamp (material, 0, static_cast<int> (numMaterials) - 1)][std::clamp (band, 0, numBands - 1)];
    }

    // Perda de energia no ar, por metro (20 graus, 50% de umidade).
    inline double airLoss (int band)
    {
        static constexpr double m[numInternalBands] = { 0.0001, 0.0003, 0.00063, 0.00107, 0.00228, 0.00684, 0.0243 };
        return m[std::clamp (band, 0, numInternalBands - 1)];
    }

    struct Dimensions
    {
        double w, l, h;
        double volume() const { return w * l * h; }
        double surface() const { return 2.0 * (w * l + h * (w + l)); }
        double meanFreePath() const { return 4.0 * volume() / surface(); } // distância média entre batidas
    };

    inline Dimensions dimensions (const Params& p)
    {
        return { std::clamp (static_cast<double> (p.width), 2.0, 40.0),
                 std::clamp (static_cast<double> (p.length), 2.0, 60.0),
                 std::clamp (static_cast<double> (p.height), 2.0, 20.0) };
    }

    // Ninguém fica dentro da parede: ao menos 20 cm de distância.
    inline double place (float fraction, double size) { return std::clamp (static_cast<double> (fraction) * size, 0.2, size - 0.2); }

    inline double distance (const Position& a, const Position& b)
    {
        const double x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        return std::sqrt (x * x + y * y + z * z);
    }

    // Colado no ouvinte, o som direto para de crescer.
    inline double referenceDistance (double direct) { return std::max (0.5, direct); }

    inline double rt60 (const Params& p, int band)
    {
        const auto d = dimensions (p);
        const double plan = d.w * d.l, sides = 2.0 * d.h * (d.w + d.l);
        const double mean = (sides * absorption (p.walls, band) + plan * (absorption (p.floor, band) + absorption (p.ceiling, band))) / d.surface();
        const double natural = 0.161 * d.volume() / (-d.surface() * std::log (1.0 - mean) + 4.0 * airLoss (band) * d.volume());

        // Damping: 50 = natural; muda só os agudos, até quase três vezes em 4 kHz.
        static constexpr double weight[numInternalBands] = { 0.0, 0.0, 0.1, 0.35, 0.7, 1.0, 1.2 };
        const double tilt = (std::clamp (static_cast<double> (p.damping), 0.0, 100.0) - 50.0) / 50.0;
        const double decay = std::clamp (static_cast<double> (p.decay), 25.0, 400.0) / 100.0;
        return std::clamp (natural * decay * std::pow (2.0, -1.5 * tilt * weight[std::clamp (band, 0, numInternalBands - 1)]), 0.05, 60.0);
    }
}

// Altura da boca e do ouvido, em metros: 1,5 m, menos em sala muito baixa.
inline double sourceHeight (const Params& p)   { return std::min (1.5, detail::dimensions (p).h - 0.3); }
inline double listenerHeight (const Params& p) { return sourceHeight (p); }

// Posições usadas de fato, em metros (afastadas pelo menos 20 cm das paredes).
inline Position sourcePosition (const Params& p)
{
    const auto d = detail::dimensions (p);
    return { detail::place (p.sourceX, d.w), detail::place (p.sourceY, d.l), sourceHeight (p) };
}

inline Position listenerPosition (const Params& p)
{
    const auto d = detail::dimensions (p);
    return { detail::place (p.listenerX, d.w), detail::place (p.listenerY, d.l), listenerHeight (p) };
}

namespace detail
{
    // Campo difuso: energia por segundo que chega ao ouvinte no começo da cauda, com o som direto
    // valendo 1. É a densidade de fontes-imagem vezes a perda por distância.
    inline double diffuseEnergyRate (const Params& p)
    {
        const double r = referenceDistance (distance (sourcePosition (p), listenerPosition (p)));
        return 4.0 * 3.14159265358979 * speedOfSound * r * r / dimensions (p).volume();
    }
}

// Nível inicial da cauda, em dB relativos ao som direto: energia reunida em janelas de 10 ms.
// Dali em diante cai 60 dB a cada RT60. Não inclui o parâmetro late.
inline double tailStartDb (const Params& p) { return 10.0 * std::log10 (0.01 * detail::diffuseEnergyRate (p)); }

// Nº de fontes-imagem com até maxOrder batidas, contando o som direto (1, 7, 25, 63, 129...).
constexpr int reflectionCount (int maxOrder) { return (2 * maxOrder + 1) * (2 * maxOrder * maxOrder + 2 * maxOrder + 3) / 3; }

// Chama visit (const Reflection&) para cada fonte-imagem, sem ordem definida. Não aloca.
template <typename Visitor>
void forEachReflection (const Params& p, int maxOrder, Visitor&& visit)
{
    const auto room = detail::dimensions (p);
    const auto src = sourcePosition (p), ear = listenerPosition (p);

    // Ganho de pressão por batida.
    std::array<double, numBands> wall {}, floorGain {}, ceilingGain {};
    for (int b = 0; b < numBands; ++b)
    {
        const auto i = static_cast<std::size_t> (b);
        wall[i] = std::sqrt (1.0 - detail::absorption (p.walls, b));
        floorGain[i] = std::sqrt (1.0 - detail::absorption (p.floor, b));
        ceilingGain[i] = std::sqrt (1.0 - detail::absorption (p.ceiling, b));
    }

    const auto image = [] (int n, double size, double s) { return n * size + (n % 2 == 0 ? s : size - s); };
    const double direct = detail::distance (src, ear), reference = detail::referenceDistance (direct);

    for (int nx = -maxOrder; nx <= maxOrder; ++nx)
    {
        const int leftY = maxOrder - std::abs (nx);
        for (int ny = -leftY; ny <= leftY; ++ny)
        {
            const int leftZ = leftY - std::abs (ny);
            for (int nz = -leftZ; nz <= leftZ; ++nz)
            {
                Reflection r;
                r.x = image (nx, room.w, src.x);
                r.y = image (ny, room.l, src.y);
                r.z = image (nz, room.h, src.z);
                r.order = std::abs (nx) + std::abs (ny) + std::abs (nz);

                const double distance = detail::distance ({ r.x, r.y, r.z }, ear);
                r.delay = distance / speedOfSound;
                r.azimuth = std::atan2 (r.x - ear.x, ear.y - r.y);

                const int sideHits = std::abs (nx) + std::abs (ny), upDown = std::abs (nz);
                const int ceilingHits = nz > 0 ? (upDown + 1) / 2 : upDown / 2, floorHits = upDown - ceilingHits;
                const double spread = reference / std::max (reference, distance);
                double sum = 0;
                for (int b = 0; b < numBands; ++b)
                {
                    const auto i = static_cast<std::size_t> (b);
                    double g = spread * std::exp (-0.5 * detail::airLoss (b) * (distance - direct));
                    for (int k = 0; k < sideHits; ++k)    g *= wall[i];
                    for (int k = 0; k < floorHits; ++k)   g *= floorGain[i];
                    for (int k = 0; k < ceilingHits; ++k) g *= ceilingGain[i];
                    r.bandGain[i] = g;
                    sum += g;
                }
                r.gain = sum / numBands;
                visit (static_cast<const Reflection&> (r));
            }
        }
    }
}

// Ordenadas por atraso; a primeira é o som direto. Não chamar na thread de áudio (aloca).
inline std::vector<Reflection> computeReflections (const Params& p, int maxOrder = 3)
{
    maxOrder = std::max (0, maxOrder);
    std::vector<Reflection> list;
    list.reserve (static_cast<std::size_t> (reflectionCount (maxOrder)));
    forEachReflection (p, maxOrder, [&list] (const Reflection& r) { list.push_back (r); });
    std::stable_sort (list.begin(), list.end(), [] (const Reflection& a, const Reflection& b)
    {
        if ((a.order == 0) != (b.order == 0))
            return a.order == 0;
        return a.delay < b.delay;
    });
    return list;
}

// Tempo de queda de 60 dB por banda, em segundos, já com decay e damping.
inline std::array<double, numBands> computeRt60 (const Params& p)
{
    std::array<double, numBands> t {};
    for (int b = 0; b < numBands; ++b)
        t[static_cast<std::size_t> (b)] = detail::rt60 (p, b);
    return t;
}

inline const char* materialName (int material)
{
    static constexpr const char* names[numMaterials] = { "Concrete", "Brick", "Wood", "Glass", "Tile", "Plaster", "Carpet", "Curtain", "Foam" };
    return names[std::clamp (material, 0, static_cast<int> (numMaterials) - 1)];
}
}
