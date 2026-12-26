#pragma once

// Gerado por tools/cenarios/soltos.py. Móveis e instrumentos soltos de cada cenário, do fundo para a frente.

#include <array>

namespace sala::photo
{
struct Loose
{
    const char* key;
    int group;                      // número no canal G de <key>-solto.png, vezes 20
    double x, y;                    // onde pisa, em metros, na sala da imagem
    float left, right, low, high;   // onde aparece na imagem, com a sombra, em tangentes
    bool free;                      // longe da parede: numa sala mais larga, vai só parte do caminho com ela
};
inline constexpr std::array<Loose, 16> looseInfos { {
    { "bathroom", 1, 0.078, 0.451, -0.4669f, 0.3669f, -0.6663f, -0.1787f, false },
    { "bathroom", 2, 0.020, 0.980, -0.6044f, -0.2294f, -0.6663f, -0.3762f, false },
    { "booth", 1, 0.265, 0.730, -0.5856f, -0.1919f, -0.6663f, 0.1037f, false },
    { "booth", 2, 2.300, 1.245, 0.2181f, 0.7831f, -0.6663f, 0.2075f, true },
    { "club", 1, 6.733, 7.905, 0.2031f, 0.5619f, -0.4938f, -0.0650f, false },
    { "club", 2, 1.915, 7.125, -0.7456f, -0.1731f, -0.6000f, 0.1000f, true },
    { "club", 3, 1.120, 9.400, -0.9994f, -0.6919f, -0.6325f, -0.1525f, false },
    { "club", 4, 6.754, 9.947, 0.5131f, 0.7106f, -0.6000f, -0.1700f, false },
    { "club", 5, 6.760, 10.750, 0.6181f, 0.9994f, -0.6663f, -0.2300f, false },
    { "livingroom", 1, 2.425, 0.364, -0.0456f, 0.1106f, -0.2950f, -0.1163f, false },
    { "livingroom", 2, 0.052, 2.269, -0.9994f, -0.0419f, -0.6663f, 0.0050f, false },
    { "livingroom", 3, 4.448, 3.036, 0.1256f, 0.7756f, -0.5713f, -0.0512f, true },
    { "livingroom", 4, 4.433, 3.950, 0.7581f, 0.9994f, -0.6663f, 0.2112f, true },
    { "studio", 1, 2.070, 1.911, -0.3244f, -0.0506f, -0.3150f, 0.0325f, false },
    { "studio", 2, 7.695, 4.267, 0.1106f, 0.9444f, -0.5775f, 0.0775f, true },
    { "studio", 3, 0.080, 4.700, -0.8969f, -0.2831f, -0.6562f, -0.0600f, false },
} };
} // namespace sala::photo
