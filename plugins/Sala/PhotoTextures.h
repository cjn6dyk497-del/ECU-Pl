#pragma once

// Texturas procedurais dos nove materiais, geradas uma vez, com medidas reais e repetição sem emenda.
// Guardam log2 da refletância (32 passos por ponto de luz): multiplicar pela luz vira uma soma.

#include "SalaParams.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace sala::photo
{
struct Rgb
{
    float r = 0, g = 0, b = 0;
    Rgb operator* (float k) const { return { r * k, g * k, b * k }; }
    Rgb operator+ (Rgb o) const { return { r + o.r, g + o.g, b + o.b }; }
};
inline Rgb mix (Rgb a, Rgb b, float t) { return a * (1.0f - t) + b * t; }
inline float smooth (float a, float b, float x)
{
    const float t = std::clamp ((x - a) / (b - a), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Do espaço linear da cena para o da curva da foto (medido no Blender: AgX, contraste médio-alto).
inline Rgb toFilm (Rgb c)
{
    return { 0.9173f * c.r + 0.0904f * c.g, 0.0273f * c.r + 0.8763f * c.g + 0.0964f * c.b, 0.0092f * c.r + 0.0298f * c.g + 0.9610f * c.b };
}

struct Texture
{
    struct Level
    {
        int size = 0;                   // potência de 2
        std::vector<std::uint8_t> px;   // r, g, b em log2; brilho em 0..255
    };
    std::vector<Level> levels;
    float across = 2.0f, along = 2.0f;  // metros cobertos por uma repetição
    int roughness = 2;                  // nível de redução do reflexo: 0 = espelho
};

namespace detail
{
    // Tabela de sorteios: mesma textura em qualquer máquina, sem gerador por ponto.
    struct Dice
    {
        std::array<std::uint16_t, 1024> order {};
        std::array<float, 1024> value {};
        Dice()
        {
            std::uint32_t state = 0x9e3779b9u;
            const auto next = [&state] {
                state ^= state << 13;
                state ^= state >> 17;
                state ^= state << 5;
                return state;
            };
            for (std::size_t i = 0; i < 1024; ++i)
            {
                order[i] = static_cast<std::uint16_t> (i);
                value[i] = static_cast<float> (next() >> 8) / 16777215.0f;
            }
            for (std::size_t i = 1023; i > 0; --i)
                std::swap (order[i], order[next() % (i + 1)]);
        }
    };
    inline float hash (int x, int y, int seed)
    {
        static const Dice dice;
        const auto a = dice.order[static_cast<std::size_t> ((x + seed * 59) & 1023)];
        return dice.value[dice.order[static_cast<std::size_t> ((a + y) & 1023)]];
    }
    inline int wrap (int i, int n) { return ((i % n) + n) % n; }

    // Ruído suave que se repete a cada (px, py) células. 0..1
    inline float noise (float x, float y, int px, int py, int seed)
    {
        const float fx = std::floor (x), fy = std::floor (y);
        const int ix = static_cast<int> (fx), iy = static_cast<int> (fy);
        float tx = x - fx, ty = y - fy;
        tx = tx * tx * (3.0f - 2.0f * tx);
        ty = ty * ty * (3.0f - 2.0f * ty);
        const int x0 = wrap (ix, px), x1 = wrap (ix + 1, px), y0 = wrap (iy, py), y1 = wrap (iy + 1, py);
        const float a = hash (x0, y0, seed), b = hash (x1, y0, seed), c = hash (x0, y1, seed), d = hash (x1, y1, seed);
        return (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
    }
    // u e v em 0..1 da repetição.
    inline float fbm (float u, float v, int px, int py, int octaves, int seed)
    {
        float sum = 0.0f, amp = 0.5f, total = 0.0f;
        for (int i = 0; i < octaves; ++i)
        {
            sum += amp * noise (u * static_cast<float> (px), v * static_cast<float> (py), px, py, seed + i * 17);
            total += amp;
            amp *= 0.55f;
            px *= 2;
            py *= 2;
        }
        return sum / total;
    }

    struct Texel
    {
        Rgb colour;
        float gloss = 0.0f, height = 0.0f; // altura em unidades do próprio sombreado
    };

    inline Texel concreteAt (float u, float v)
    {
        // Placas de forma de 1,2 x 2,4 m, furos de travamento, manchas e poros.
        const float cloud = fbm (u, v, 3, 3, 6, 1), fine = fbm (u, v, 90, 90, 3, 2), run = fbm (u, v, 40, 3, 4, 3);
        const int panel = u < 0.5f ? 0 : 1;
        const float tone = 0.92f + 0.14f * hash (panel, 0, 4);
        const float pu = std::abs (std::remainder (u, 0.5f)) * 2.4f, pv = std::abs (std::remainder (v, 1.0f)) * 2.4f;
        const float seam = std::min (smooth (0.001f, 0.006f, pu), smooth (0.001f, 0.006f, pv));
        const float hu = std::remainder (u - 0.125f, 0.25f) * 2.4f, hv = std::remainder (v - 0.25f, 0.5f) * 2.4f, hole = std::sqrt (hu * hu + hv * hv);
        const float tie = smooth (0.011f, 0.016f, hole), ring = 1.0f - 0.10f * (1.0f - smooth (0.02f, 0.035f, hole));
        const float pore = 1.0f - 0.22f * smooth (0.86f, 0.97f, noise (u * 170.0f, v * 170.0f, 170, 170, 5)) * smooth (0.50f, 0.75f, cloud);
        const float k = (0.66f + 0.50f * cloud + 0.16f * (fine - 0.5f) + 0.14f * (run - 0.5f)) * tone * (0.55f + 0.45f * seam) * (0.30f + 0.70f * tie) * ring * pore;
        return { Rgb { 0.335f, 0.325f, 0.305f } * k, 0.06f, 0.5f * seam + 0.6f * tie + 0.25f * fine };
    }

    inline Texel brickAt (float u, float v)
    {
        // Tijolo de 21,5 x 6,5 cm com junta de 1 cm; 8 por fiada, 24 fiadas em 1,8 m.
        const float wobbleU = (noise (u * 60.0f, v * 60.0f, 60, 60, 11) - 0.5f) * 0.004f, wobbleV = (noise (u * 60.0f, v * 60.0f, 60, 60, 12) - 0.5f) * 0.004f;
        const float rowF = (v * 1.8f + wobbleV) / 0.075f;
        const int row = static_cast<int> (std::floor (rowF));
        const float colF = (u * 1.8f + wobbleU) / 0.225f + (wrap (row, 2) == 1 ? 0.5f : 0.0f);
        const int col = static_cast<int> (std::floor (colF));
        const float du = std::min (colF - std::floor (colF), std::ceil (colF) - colF) * 0.225f, dv = std::min (rowF - std::floor (rowF), std::ceil (rowF) - rowF) * 0.075f;
        const float edge = std::min (du, dv), face = smooth (0.0045f, 0.0085f, edge);
        const int id = wrap (col, 8), rw = wrap (row, 24);
        const float a = hash (id, rw, 13), b = hash (id, rw, 14), grain = fbm (u, v, 120, 120, 3, 15), blotch = fbm (u, v, 14, 26, 4, 16);
        Rgb c = mix ({ 0.30f, 0.105f, 0.060f }, { 0.40f, 0.17f, 0.095f }, a);
        if (b > 0.86f)
            c = mix (c, { 0.13f, 0.075f, 0.06f }, 0.75f); // queimado
        c = c * (0.62f + 0.42f * blotch + 0.42f * (grain - 0.35f));
        c = mix (c, { 0.46f, 0.42f, 0.37f }, 0.30f * smooth (0.62f, 0.85f, blotch)); // eflorescência
        const Rgb mortar = Rgb { 0.40f, 0.375f, 0.335f } * (0.70f + 0.5f * grain);
        return { mix (mortar, c, face), 0.03f, 1.6f * face + 0.6f * grain };
    }

    inline Texel woodAt (float u, float v)
    {
        // Tábuas de 14 cm no sentido de v; 14 em 1,96 m, emendas desencontradas em 3,2 m.
        const float boardF = u * 14.0f;
        const int board = wrap (static_cast<int> (std::floor (boardF)), 14);
        const float inside = boardF - std::floor (boardF), start = hash (board, 0, 21);
        const float endF = v * 2.0f + start * 2.0f;
        const int piece = wrap (static_cast<int> (std::floor (endF)), 2) + board * 2;
        const float du = std::min (inside, 1.0f - inside) * 0.14f, dv = std::min (endF - std::floor (endF), std::ceil (endF) - endF) * 1.6f;
        const float gap = std::min (smooth (0.0004f, 0.0024f, du), smooth (0.0004f, 0.0024f, dv));
        const float shift = hash (piece, 1, 22), tone = hash (piece, 2, 23);
        // Anéis: distância a um eixo quase paralelo à tábua, entortada por ruído lento.
        const float bend = fbm (u + shift, v, 14, 3, 3, 24 + piece % 5), knot = noise (inside * 1.0f + shift * 7.0f, v * 5.0f, 97, 5, 25);
        const float rings = (inside - 0.5f + 1.4f * (shift - 0.5f)) * 7.0f + 5.5f * bend + 2.5f * smooth (0.75f, 1.0f, knot);
        const float wave = 0.5f + 0.5f * std::sin (rings * 6.2831853f), late = wave * wave * wave;
        const float fibre = fbm (u, v, 420, 10, 3, 26), pores = smooth (0.66f, 0.80f, noise (u * 760.0f, v * 26.0f, 760, 26, 27));
        Rgb c = mix ({ 0.36f, 0.185f, 0.082f }, { 0.23f, 0.105f, 0.043f }, 0.62f * late + 0.38f * fibre);
        c = c * (0.72f + 0.62f * tone) * (1.0f - 0.30f * pores);
        c = mix ({ 0.012f, 0.008f, 0.006f }, c, gap);
        return { c, 0.20f * gap * (1.0f - 0.35f * fibre), 0.7f * gap + 0.12f * fibre };
    }

    inline Texel glassAt (float u, float v)
    {
        // Folhas de 1,2 m em caixilho de alumínio escuro; o vidro escuro vive do reflexo.
        const float pu = std::abs (std::remainder (u * 2.4f, 1.2f)), pv = std::abs (std::remainder (v * 2.4f, 1.2f)), d = std::min (pu, pv);
        const float bar = 1.0f - smooth (0.024f, 0.027f, d), bead = 1.0f - smooth (0.0f, 0.004f, std::abs (d - 0.029f));
        const float dust = fbm (u, v, 6, 6, 5, 31);
        Rgb c = Rgb { 0.030f, 0.044f, 0.046f } * (0.7f + 0.9f * dust);
        c = mix (c, { 0.006f, 0.007f, 0.008f }, bead);
        c = mix (c, Rgb { 0.115f, 0.115f, 0.120f } * (0.9f + 0.2f * fbm (u, v, 160, 160, 2, 32)), bar);
        return { c, 0.62f * (1.0f - bar) + 0.14f * bar, 1.6f * bar };
    }

    inline Texel tileAt (float u, float v)
    {
        // Cerâmica clara de 20 cm, junta de 3 mm; 10 x 10 em 2 m.
        const float cu = u * 10.0f, cv = v * 10.0f;
        const int iu = wrap (static_cast<int> (std::floor (cu)), 10), iv = wrap (static_cast<int> (std::floor (cv)), 10);
        const float du = std::min (cu - std::floor (cu), std::ceil (cu) - cu) * 0.2f, dv = std::min (cv - std::floor (cv), std::ceil (cv) - cv) * 0.2f;
        const float face = std::min (smooth (0.0011f, 0.0024f, du), smooth (0.0011f, 0.0024f, dv)), rim = std::min (smooth (0.001f, 0.007f, du), smooth (0.001f, 0.007f, dv));
        const float tone = hash (iu, iv, 41), cloud = fbm (u + tone, v, 18, 18, 4, 42), grime = fbm (u, v, 8, 8, 4, 43);
        const Rgb glaze = mix ({ 0.625f, 0.645f, 0.625f }, { 0.68f, 0.695f, 0.67f }, tone) * (0.93f + 0.12f * cloud);
        const Rgb grout = Rgb { 0.30f, 0.285f, 0.26f } * (0.55f + 0.7f * grime);
        return { mix (grout, glaze, face), 0.40f * face, 1.1f * rim + 0.04f * cloud };
    }

    inline Texel plasterAt (float u, float v)
    {
        const float roller = fbm (u, v, 130, 130, 3, 51), cloud = fbm (u, v, 3, 3, 4, 52), trowel = fbm (u + 0.05f * cloud, v, 7, 22, 4, 53);
        return { Rgb { 0.66f, 0.615f, 0.54f } * (0.90f + 0.10f * cloud + 0.07f * trowel + 0.05f * (roller - 0.5f)), 0.02f, 0.45f * roller + 0.30f * trowel };
    }

    inline Texel carpetAt (float u, float v)
    {
        // Pelo curto: tufos de uns 4 mm, tom mesclado e marcas largas de uso.
        const float tuft = noise (u * 430.0f, v * 430.0f, 430, 430, 61), clump = fbm (u, v, 110, 110, 3, 62), worn = fbm (u, v, 4, 4, 4, 63), fleck = noise (u * 300.0f, v * 300.0f, 300, 300, 64);
        Rgb c = mix ({ 0.105f, 0.062f, 0.072f }, { 0.185f, 0.120f, 0.130f }, 0.55f * fleck + 0.45f * clump);
        return { c * (0.42f + 0.62f * tuft + 0.42f * worn), 0.0f, 0.8f * tuft + 0.6f * clump };
    }

    inline Texel curtainAt (float u, float v)
    {
        // Veludo em pregas de uns 17 cm, irregulares, caindo ao longo de v.
        const float sway = 0.020f * (noise (u * 6.0f, v * 2.0f, 6, 2, 71) - 0.5f) + 0.008f * (noise (u * 14.0f, v * 4.0f, 14, 4, 72) - 0.5f);
        const float x = u + sway, uneven = 0.030f * std::sin (x * 6.2831853f * 3.0f) + 0.016f * std::sin (x * 6.2831853f * 7.0f + 1.3f);
        const float phase = (x + uneven) * 12.0f, fold = phase - std::floor (phase);
        const float hill = std::sin (fold * 3.14159265f), shape = std::pow (std::max (0.0f, hill), 0.75f);
        const float side = std::cos (fold * 3.14159265f); // um lado da prega pega mais luz
        const float nap = fbm (u, v, 260, 60, 2, 73), crease = fbm (u, v, 20, 3, 3, 74);
        const float k = (0.10f + 0.92f * shape) * (1.0f + 0.28f * side) * (0.78f + 0.30f * nap + 0.18f * crease);
        const float sheen = 0.10f * std::pow (std::max (0.0f, 1.0f - std::abs (fold - 0.33f) * 5.0f), 2.0f);
        return { Rgb { 0.215f, 0.032f, 0.036f } * k + Rgb { 0.40f, 0.12f, 0.12f } * sheen, 0.0f, 0.0f };
    }

    inline Texel foamAt (float u, float v)
    {
        // Placas de 60 cm com cunhas de 7,5 cm, alternando o sentido.
        const float cu = u * 4.0f, cv = v * 4.0f; // 2,4 m
        const int iu = wrap (static_cast<int> (std::floor (cu)), 4), iv = wrap (static_cast<int> (std::floor (cv)), 4);
        const float fu = cu - std::floor (cu), fv = cv - std::floor (cv);
        const bool across = ((iu + iv) & 1) != 0;
        const float w = (across ? fv : fu) * 8.0f, t = w - std::floor (w);
        const float height = 1.0f - std::abs (2.0f * t - 1.0f);
        float light = 0.20f + 0.80f * std::pow (height, 0.8f);
        light *= across ? (t < 0.5f ? 0.52f : 1.35f) : (t < 0.5f ? 1.08f : 0.80f);
        const float du = std::min (fu, 1.0f - fu) * 0.6f, dv = std::min (fv, 1.0f - fv) * 0.6f, joint = std::min (smooth (0.0f, 0.004f, du), smooth (0.0f, 0.004f, dv));
        const float pores = fbm (u, v, 330, 330, 2, 81), tone = 0.9f + 0.2f * hash (iu, iv, 82);
        return { Rgb { 0.082f, 0.086f, 0.094f } * (light * tone * (0.72f + 0.56f * pores) * (0.35f + 0.65f * joint)), 0.0f, 0.0f };
    }

    inline Texture build (int material)
    {
        static constexpr int size = 1024;
        struct Kind
        {
            Texel (*at) (float, float);
            float across, along;
            int roughness;
        };
        static const std::array<Kind, numMaterials> kinds { { { concreteAt, 2.4f, 2.4f, 4 }, { brickAt, 1.8f, 1.8f, 4 }, { woodAt, 1.96f, 3.2f, 3 }, { glassAt, 2.4f, 2.4f, 0 },
                                                              { tileAt, 2.0f, 2.0f, 1 }, { plasterAt, 2.4f, 2.4f, 4 }, { carpetAt, 2.0f, 2.0f, 4 }, { curtainAt, 2.0f, 4.0f, 4 },
                                                              { foamAt, 2.4f, 2.4f, 4 } } };
        const auto& kind = kinds[static_cast<std::size_t> (std::clamp (material, 0, static_cast<int> (numMaterials) - 1))];
        Texture out;
        out.across = kind.across;
        out.along = kind.along;
        out.roughness = kind.roughness;

        std::vector<Texel> t (static_cast<std::size_t> (size * size));
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
                t[static_cast<std::size_t> (y * size + x)] = kind.at ((static_cast<float> (x) + 0.5f) / size, (static_cast<float> (y) + 0.5f) / size);
        // Relevo iluminado de cima e um pouco da esquerda.
        std::vector<Rgb> colour (t.size());
        std::vector<float> gloss (t.size());
        const auto heightAt = [&] (int x, int y) { return t[static_cast<std::size_t> (wrap (y, size) * size + wrap (x, size))].height; };
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                const auto i = static_cast<std::size_t> (y * size + x);
                const float slope = (heightAt (x, y) - heightAt (x, y + 2)) * 0.30f + (heightAt (x, y) - heightAt (x - 2, y)) * 0.14f;
                colour[i] = toFilm (t[i].colour * std::clamp (1.0f + slope, 0.45f, 1.6f));
                gloss[i] = t[i].gloss;
            }

        const auto encode = [] (float a) { return static_cast<std::uint8_t> (std::clamp ((std::log2 (std::max (a, 1.0e-4f)) + 8.0f) * 32.0f + 0.5f, 0.0f, 255.0f)); };
        for (int n = size; n >= 8; n /= 2)
        {
            Texture::Level level;
            level.size = n;
            level.px.resize (static_cast<std::size_t> (n * n * 4));
            for (std::size_t i = 0; i < static_cast<std::size_t> (n * n); ++i)
            {
                level.px[i * 4] = encode (colour[i].r);
                level.px[i * 4 + 1] = encode (colour[i].g);
                level.px[i * 4 + 2] = encode (colour[i].b);
                level.px[i * 4 + 3] = static_cast<std::uint8_t> (std::clamp (gloss[i], 0.0f, 1.0f) * 255.0f + 0.5f);
            }
            out.levels.push_back (std::move (level));
            const int half = n / 2;
            for (int y = 0; y < half; ++y)
                for (int x = 0; x < half; ++x)
                {
                    const auto a = static_cast<std::size_t> (2 * y * n + 2 * x), b = a + static_cast<std::size_t> (n), to = static_cast<std::size_t> (y * half + x);
                    colour[to] = (colour[a] + colour[a + 1] + colour[b] + colour[b + 1]) * 0.25f;
                    gloss[to] = (gloss[a] + gloss[a + 1] + gloss[b] + gloss[b + 1]) * 0.25f;
                }
        }
        return out;
    }
} // namespace detail

// Cada material nasce no primeiro uso (uns 5 MB) e fica para todas as janelas.
inline const Texture& texture (int material)
{
    struct Slot
    {
        std::once_flag once;
        std::unique_ptr<Texture> ready;
    };
    static std::array<Slot, numMaterials> slots;
    auto& slot = slots[static_cast<std::size_t> (std::clamp (material, 0, static_cast<int> (numMaterials) - 1))];
    std::call_once (slot.once, [&] { slot.ready = std::make_unique<Texture> (detail::build (material)); });
    return *slot.ready;
}
} // namespace sala::photo
