#pragma once
#include "../../common/dsp/Filters.h"
#include "SalaParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

// Os microfones da Sala, sem JUCE: por onde cada um capta e o timbre que ele dá.
//
// Direção: p = a + (1 - a) cos(ângulo), com a = 1 no omni, 0,5 no cardioide e 0 na figura 8.
// O timbre (parâmetro "micsound") segue a curva típica de cada classe clássica de microfone; quem
// responde ao gradiente de pressão (a < 1) também reforça os graves de perto, a proximidade.
namespace sala
{
constexpr int micBands = 6; // 125 Hz a 4 kHz, as mesmas da sala

struct MicTone
{
    enum Kind { none = 0, highPass, lowShelf, peak, highShelf, lowPass };
    Kind kind = none;
    double hz = 1000, db = 0, q = 0.7071;
};

struct MicInfo
{
    const char* key;  // desenho (SpriteInfo.h)
    const char* name; // em inglês
    const char* hint;
    bool stereo;      // duas cápsulas
    std::array<double, micBands> omni; // o "a" de cada banda; cápsula grande fecha nos agudos
    std::array<MicTone, 5> tone;
};

// A ordem é a de MicModel e do parâmetro: não mudar.
inline const MicInfo& micInfo (int model)
{
    using T = MicTone;
    static const std::array<MicInfo, numMicModels> list { {
        { "disc", "Disc Pair", "Two omnis around a disc: wide and natural", true, { 1, 1, 1, 1, 1, 1 },
          { { { T::peak, 10600, 3.0, 0.65 } } } },
        { "pair", "Cardioid Pair", "Two small condensers at 110 degrees: clear left and right", true, { 0.5, 0.5, 0.5, 0.5, 0.48, 0.45 },
          { { { T::highPass, 19.8, 0, 0.40 }, { T::peak, 9000, 2.1, 0.84 } } } },
        { "condenser", "Studio Condenser", "The studio standard: open, detailed", false, { 0.55, 0.52, 0.5, 0.48, 0.45, 0.40 },
          { { { T::highPass, 34.9, 0, 0.61 }, { T::peak, 10100, 2.8, 0.83 }, { T::lowPass, 17200, 0, 0.53 } } } },
        { "tube", "Vintage Tube", "Full lows, voice forward, silky top", false, { 0.55, 0.52, 0.5, 0.48, 0.45, 0.40 },
          { { { T::highPass, 36.1, 0, 0.66 }, { T::peak, 3860, 2.0, 1.11 }, { T::peak, 9740, 5.0, 0.93 }, { T::lowPass, 15400, 0, 0.47 } } } },
        { "dynamic", "Stage Dynamic", "Tight lows, voice up front", false, { 0.55, 0.52, 0.5, 0.5, 0.45, 0.42 },
          { { { T::highPass, 57.4, 0, 0.59 }, { T::lowShelf, 119, -2.4 }, { T::peak, 4650, 5.6, 0.85 }, { T::peak, 9760, 4.8, 1.79 }, { T::lowPass, 13400, 0, 0.50 } } } },
        { "broadcast", "Broadcast Dynamic", "Smooth, warm, radio voice", false, { 0.55, 0.52, 0.5, 0.5, 0.45, 0.42 },
          { { { T::highPass, 52.8, 0, 0.60 }, { T::peak, 5630, 2.5, 0.69 }, { T::peak, 10600, 0.8, 2.64 }, { T::lowPass, 14300, 0, 0.64 } } } },
        { "ribbon", "Ribbon", "Hears front and back, soft on top", false, { 0, 0, 0, 0, 0, 0 },
          { { { T::highPass, 34.9, 0, 0.80 }, { T::lowShelf, 210, 1.3 }, { T::peak, 4250, 1.2, 0.92 }, { T::lowPass, 17000, 0, 0.40 } } } },
        { "omni", "Omni", "Hears the whole room, no color of its own", false, { 1, 1, 1, 1, 0.94, 0.85 }, {} },
    } };
    return list[static_cast<std::size_t> (std::clamp (model, 0, static_cast<int> (numMicModels) - 1))];
}

namespace mic
{
    constexpr double pairAngle = 55.0 * dsp::kPi / 180.0; // cada cápsula do par cardioide
    constexpr double pairSpacing = 0.17;                  // metros

    // Pressão captada por uma cápsula, com o som de longe no eixo valendo 1. Negativa atrás da figura 8.
    inline double pickup (const MicInfo& m, int band, double cosine, double distance, bool proximity)
    {
        static constexpr double hz[micBands] = { 125, 250, 500, 1000, 2000, 4000 };
        const double a = m.omni[static_cast<std::size_t> (band)], kr = 2 * dsp::kPi * hz[band] / 343.0 * std::max (0.05, distance);
        const double b = (1.0 - a) * cosine, far = a + b;
        // Perto da fonte o gradiente cresce com 1/kr, atrasado de um quarto de volta: soma em quadratura.
        return proximity ? std::copysign (std::sqrt (far * far + b * b / (kr * kr)), far) : far;
    }

    // Energia captada num campo que chega de todos os lados, em relação ao mesmo som no eixo.
    inline double diffuse (const MicInfo& m, int band)
    {
        const double a = m.omni[static_cast<std::size_t> (band)];
        return a * a + (1.0 - a) * (1.0 - a) / 3.0;
    }

    // O timbre: até cinco filtros em série, sem latência.
    class ToneFilter
    {
    public:
        void set (const MicInfo& m, double fs)
        {
            count = 0;
            for (const auto& t : m.tone)
            {
                auto& f = stage[count];
                switch (t.kind)
                {
                    case MicTone::none: continue;
                    case MicTone::highPass: f.highPass (fs, t.hz, t.q); break;
                    case MicTone::lowShelf: f.lowShelf (fs, t.hz, t.db); break;
                    case MicTone::peak: f.peak (fs, t.hz, t.q, t.db); break;
                    case MicTone::highShelf: f.highShelf (fs, t.hz, t.db); break;
                    case MicTone::lowPass: f.lowPass (fs, t.hz, t.q); break;
                }
                ++count;
            }
        }
        void reset() { for (auto& f : stage) f.reset(); }
        double process (double x)
        {
            for (std::size_t i = 0; i < count; ++i)
                x = stage[i].process (x);
            return x;
        }

    private:
        std::array<dsp::Biquad, 5> stage;
        std::size_t count = 0;
    };
}
} // namespace sala
