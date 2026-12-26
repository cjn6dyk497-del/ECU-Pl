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
// Ao ar livre (openAir) não há paredes nem teto: volta o chão, a margem bem fraca e, de longe,
// os ecos das encostas, também por fontes-imagem, mas só na horizontal.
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
    bool echo = false;          // ar livre: volta espalhada pela margem ou pelas encostas
    unsigned shape = 0;         // identidade da imagem, igual para as espelhadas em x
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

    inline double meanAbsorption (const Params& p, int band)
    {
        const auto d = dimensions (p);
        const double plan = d.w * d.l, sides = 2.0 * d.h * (d.w + d.l);
        return (sides * absorption (p.walls, band) + plan * (absorption (p.floor, band) + absorption (p.ceiling, band))) / d.surface();
    }

    // Voz e instrumentos jogam os agudos para a frente; a fonte olha para o ouvinte. Quanto cada
    // banda perde (em pressão) quando o som sai pelas costas.
    inline double beaming (int band)
    {
        static constexpr double s[numBands] = { 0.0, 0.08, 0.18, 0.32, 0.46, 0.58 };
        return s[std::clamp (band, 0, numBands - 1)];
    }

    // Energia da banda no começo da cauda, em relação a uma fonte sem direção numa sala sem absorção.
    inline double tailColour (const Params& p, int band)
    {
        const double s = beaming (band);
        return (1.0 - s + s * s / 3.0) * (p.openAir ? 1.0 : 1.0 - meanAbsorption (p, band));
    }

    inline double rt60 (const Params& p, int band)
    {
        // Ao ar livre resta só o sussurro que árvores e pedras espalham.
        static constexpr double haze[numInternalBands] = { 1.3, 1.3, 1.2, 1.0, 0.75, 0.5, 0.3 };
        const auto d = dimensions (p);
        const double natural = p.openAir ? haze[std::clamp (band, 0, numInternalBands - 1)]
                                         : 0.161 * d.volume() / (-d.surface() * std::log (1.0 - meanAbsorption (p, band)) + 4.0 * airLoss (band) * d.volume());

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
        if (p.openAir)
            return 0.05;
        const double r = referenceDistance (distance (sourcePosition (p), listenerPosition (p)));
        return 4.0 * 3.14159265358979 * speedOfSound * r * r / dimensions (p).volume();
    }
}

// Nível inicial da cauda, em dB relativos ao som direto: energia reunida em janelas de 10 ms.
// Dali em diante cai 60 dB a cada RT60. Não inclui o parâmetro late.
inline double tailStartDb (const Params& p) { return 10.0 * std::log10 (0.01 * detail::diffuseEnergyRate (p)); }

// Nº de fontes-imagem com até maxOrder batidas, contando o som direto (1, 7, 25, 63, 129...).
constexpr int reflectionCount (int maxOrder) { return (2 * maxOrder + 1) * (2 * maxOrder * maxOrder + 2 * maxOrder + 3) / 3; }

// Ao ar livre, as encostas ficam além da margem: cada metro da sala vale estes metros até elas.
constexpr double valleyScale = 4.5;
constexpr int valleyOrder = 4;                                                          // batidas nas encostas
constexpr int openAirCount = 1 + 1 + 4 + 2 * valleyOrder * (valleyOrder + 1);           // direto, chão, margens, ecos

namespace detail
{
    // Posições das cópias da fonte num eixo, e quantas batidas em cada ponta (perto = 0, longe = size).
    struct Image
    {
        double at;
        int nearHits, farHits;
    };
    inline Image imageOf (int n, double size, double s)
    {
        const int hits = std::abs (n), first = (hits + 1) / 2, second = hits / 2;
        return { n * size + (n % 2 == 0 ? s : size - s), n < 0 ? first : second, n < 0 ? second : first };
    }
    inline unsigned shapeOf (int nx, int ny, int nz) { return static_cast<unsigned> (std::abs (nx) * 169 + (ny + 6) * 13 + nz + 6); }

    template <typename Visitor>
    void forEachOpenAir (const Params& p, Visitor&& visit)
    {
        const auto room = dimensions (p);
        const auto src = sourcePosition (p), ear = listenerPosition (p);
        const double direct = distance (src, ear), reference = referenceDistance (direct);
        const double tilt = (std::clamp (static_cast<double> (p.damping), 0.0, 100.0) - 50.0) / 50.0;
        const double air = std::pow (2.0, 1.5 * tilt); // Damping: quanto o caminho come os agudos
        // Decay: quanto cada encosta devolve, logo quantos ecos se ouvem.
        const double loss = 100.0 / std::clamp (static_cast<double> (p.decay), 25.0, 400.0), kept = std::pow (0.6, loss);
        const double left = std::pow (0.42, loss), right = std::pow (0.52, loss), back = std::pow (0.40, loss);

        const auto send = [&] (double x, double y, double z, int order, bool echo, unsigned shape, double level, int material, int hits) {
            Reflection r;
            r.x = x; r.y = y; r.z = z;
            r.order = order; r.echo = echo; r.shape = shape;
            const double d = distance ({ x, y, z }, ear);
            r.delay = d / speedOfSound;
            r.azimuth = std::atan2 (x - ear.x, ear.y - y);
            double sum = 0;
            for (int b = 0; b < numBands; ++b)
            {
                // Pedra, neve e galhos devolvem menos os extremos: o eco volta mais magro e mais escuro.
                static constexpr double rough[numBands] = { 0.55, 0.8, 1.0, 0.95, 0.75, 0.5 };
                double g = level * std::exp (-0.5 * airLoss (b) * (echo ? air : 1.0) * std::max (0.0, d - direct));
                for (int k = 0; k < hits; ++k)
                    g *= std::sqrt (1.0 - absorption (material, b));
                if (echo)
                    g *= rough[b];
                r.bandGain[static_cast<std::size_t> (b)] = g;
                sum += g;
            }
            r.gain = sum / numBands;
            visit (static_cast<const Reflection&> (r));
        };

        send (src.x, src.y, src.z, 0, false, 0, 1.0, p.floor, 0);
        const double bounce = distance ({ src.x, src.y, -src.z }, ear);
        send (src.x, src.y, -src.z, 1, false, 1, 0.5 * reference / std::max (reference, bounce), p.floor, 1);

        // Margem: árvores e pedras perto, quase tudo passa por elas.
        const std::array<std::array<double, 2>, 4> shore { { { src.x, -src.y }, { -src.x, src.y }, { 2 * room.w - src.x, src.y }, { src.x, 2 * room.l - src.y } } };
        for (std::size_t i = 0; i < shore.size(); ++i)
            send (shore[i][0], shore[i][1], src.z, 1, true, i == 1 || i == 2 ? 2u : static_cast<unsigned> (3 + i), 0.045, p.walls, 1);

        // Encostas: um vale em volta, com o lugar no meio. A da frente é a maior.
        const double w = valleyScale * room.w, l = valleyScale * room.l, offX = 0.5 * (w - room.w), offY = 0.5 * (l - room.l);
        for (int nx = -valleyOrder; nx <= valleyOrder; ++nx)
            for (int ny = std::abs (nx) - valleyOrder; ny <= valleyOrder - std::abs (nx); ++ny)
            {
                const int order = std::abs (nx) + std::abs (ny);
                if (order == 0)
                    continue;
                const auto x = imageOf (nx, w, src.x + offX), y = imageOf (ny, l, src.y + offY);
                double level = 0.62 * std::pow (kept / 0.6, order) * std::pow (0.6, order - 1);
                for (int k = 0; k < x.nearHits; ++k) level *= left;
                for (int k = 0; k < x.farHits; ++k)  level *= right;
                for (int k = 0; k < y.farHits; ++k)  level *= back;
                send (x.at - offX, y.at - offY, src.z, order + 1, true, shapeOf (nx, ny, 0) + 1000u * (nx < 0 ? 1u : 0u), level, p.walls, order);
            }
    }
}

// Chama visit (const Reflection&) para cada fonte-imagem, sem ordem definida. Não aloca.
template <typename Visitor>
void forEachReflection (const Params& p, int maxOrder, Visitor&& visit)
{
    if (p.openAir)
    {
        detail::forEachOpenAir (p, visit);
        return;
    }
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
                const auto x = detail::imageOf (nx, room.w, src.x), y = detail::imageOf (ny, room.l, src.y), z = detail::imageOf (nz, room.h, src.z);
                r.x = x.at;
                r.y = y.at;
                r.z = z.at;
                r.shape = detail::shapeOf (nx, ny, nz);
                r.order = std::abs (nx) + std::abs (ny) + std::abs (nz);

                const double distance = detail::distance ({ r.x, r.y, r.z }, ear);
                r.delay = distance / speedOfSound;
                r.azimuth = std::atan2 (r.x - ear.x, ear.y - r.y);

                const int sideHits = std::abs (nx) + std::abs (ny), ceilingHits = z.farHits, floorHits = z.nearHits;

                // Por onde o som saiu da fonte: a direção vista da imagem, desvirada nos eixos ímpares.
                const auto turned = [] (int n) { return n % 2 == 0 ? 1.0 : -1.0; };
                const double along = turned (nx) * (ear.x - r.x) * (ear.x - src.x) + turned (ny) * (ear.y - r.y) * (ear.y - src.y);
                const double behind = r.order == 0 || direct < 0.05 ? 0.0 : 0.5 - 0.5 * std::clamp (along / (std::max (0.01, distance) * direct), -1.0, 1.0);
                const double spread = reference / std::max (reference, distance);
                double sum = 0;
                for (int b = 0; b < numBands; ++b)
                {
                    const auto i = static_cast<std::size_t> (b);
                    double g = (1.0 - detail::beaming (b) * behind) * spread * std::exp (-0.5 * detail::airLoss (b) * (distance - direct));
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
    list.reserve (static_cast<std::size_t> (std::max (openAirCount, reflectionCount (maxOrder))));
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
