#pragma once

// Pintura dos cenários: um renderizador 3D pequeno, em software, sem OpenGL e sem arquivos.
// A câmera sai de ArenaView::project; a cena é uma lista de triângulos em metros, com texturas
// geradas por conta, luz por pixel, sombras, feixes no ar, reflexo no piso e tratamento de cor.
//
//   Scene s (v, g);
//   const int stone = s.add (material (v.p.walls));
//   s.shell (stone, floor, ceiling);
//   s.box (stone, { 0, 0, 0 }, { 1, 1, 2 });
//   s.lights.push_back (point ({ 4, 2, 3 }, rgb (0xffd090) * 20.0f, 12));
//   s.render (g);
//
// Cores em luz linear: use rgb (0xRRGGBB). Valores acima de 1 estouram e brilham em volta.

#include "Arena.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <system_error>
#include <thread>

#ifndef ARENA_MARK
 #define ARENA_MARK(name)
#endif

namespace sala::paint
{
constexpr float pi = 3.14159265f;

struct V3
{
    float x = 0, y = 0, z = 0;
    constexpr V3() = default;
    constexpr V3 (float a, float b, float c) : x (a), y (b), z (c) {}
    constexpr V3 (double a, double b, double c) : x (static_cast<float> (a)), y (static_cast<float> (b)), z (static_cast<float> (c)) {}
    constexpr V3 operator+ (V3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    constexpr V3 operator- (V3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    constexpr V3 operator* (V3 o) const { return { x * o.x, y * o.y, z * o.z }; }
    constexpr V3 operator* (float k) const { return { x * k, y * k, z * k }; }
    constexpr V3 operator-() const { return { -x, -y, -z }; }
    V3& operator+= (V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator*= (float k) { x *= k; y *= k; z *= k; return *this; }
    operator Vec3() const { return { static_cast<double> (x), static_cast<double> (y), static_cast<double> (z) }; }
};

constexpr float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr V3 cross (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length (V3 a) { return std::sqrt (dot (a, a)); }
inline V3 unit (V3 a) { const float l = length (a); return l > 1.0e-12f ? a * (1.0f / l) : V3 (0.0f, 0.0f, 1.0f); }
constexpr float clamp01 (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
constexpr float mix (float a, float b, float t) { return a + (b - a) * t; }
constexpr V3 mix (V3 a, V3 b, float t) { return a + (b - a) * t; }
constexpr float smooth (float a, float b, float x) { const float t = clamp01 ((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
// std::floor vira chamada de função sem SSE4; esta não. Só para |x| < 2^31.
inline int floorInt (float x) { const int i = static_cast<int> (x); return i - (x < static_cast<float> (i) ? 1 : 0); }
inline float fract (float x) { return x - static_cast<float> (floorInt (x)); }
constexpr float luma (V3 c) { return 0.25f * c.x + 0.65f * c.y + 0.10f * c.z; }

// Cor de tela para luz linear (gama 2, o mesmo da saída).
constexpr V3 rgb (std::uint32_t hex)
{
    const float r = static_cast<float> ((hex >> 16) & 255u) / 255.0f, g = static_cast<float> ((hex >> 8) & 255u) / 255.0f,
                b = static_cast<float> (hex & 255u) / 255.0f;
    return { r * r, g * g, b * b };
}

//==============================================================================
// Ruído: mesma semente sempre, mesma imagem sempre.
inline std::uint32_t hash (std::uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
inline float hash01 (int a, int b = 0, int c = 0)
{
    return static_cast<float> (hash (static_cast<std::uint32_t> (a) * 73856093u ^ static_cast<std::uint32_t> (b) * 19349663u
                                     ^ static_cast<std::uint32_t> (c) * 83492791u) >> 8) / 16777216.0f;
}

inline const std::vector<float>& noiseTable()
{
    static const std::vector<float> t = [] {
        std::vector<float> v (65536);
        for (int i = 0; i < 65536; ++i)
            v[static_cast<std::size_t> (i)] = hash01 (i, 17, 5);
        return v;
    }();
    return t;
}

// Ruído suave 0..1. "period" (potência de 2, até 256) faz o desenho emendar.
inline float noise (float x, float y, int period = 256, int seed = 0, int periodY = 0)
{
    static const float* const t = noiseTable().data();
    const int ix = floorInt (x), iy = floorInt (y), m = period - 1, my = (periodY > 0 ? periodY : period) - 1;
    float u = x - static_cast<float> (ix), w = y - static_cast<float> (iy);
    u = u * u * (3.0f - 2.0f * u);
    w = w * w * (3.0f - 2.0f * w);
    const auto at = [&] (int a, int b) { return t[static_cast<std::size_t> ((((a & m) + seed * 37) & 255) + ((((b & my) + seed * 91) & 255) << 8))]; };
    return mix (mix (at (ix, iy), at (ix + 1, iy), u), mix (at (ix, iy + 1), at (ix + 1, iy + 1), u), w);
}

inline float fbm (float x, float y, int octaves, int period = 256, int seed = 0, int periodY = 0)
{
    float sum = 0, amp = 0.5f, total = 0;
    for (int i = 0; i < octaves; ++i)
    {
        sum += amp * noise (x, y, juce::jmin (256, period), seed + i, juce::jmin (256, periodY));
        total += amp;
        x *= 2.0f; y *= 2.0f; period *= 2; periodY *= 2; amp *= 0.5f;
    }
    return sum / total;
}

//==============================================================================
// Texturas: ladrilho de 2 x 2 m que emenda, com cor, relevo e brilho, em vários tamanhos.
enum Tex { texConcrete, texBrick, texPlanks, texGlass, texTile, texPlaster, texCarpet, texCurtain, texFoam, // iguais aos materiais
           texAshlar, texWood, texMarble, texFabric, texLeather, texParquet, numTextures };

struct Texel { std::uint8_t r, g, b, gloss; std::int8_t nx, ny; std::uint8_t height, pad; };
struct TexSample { V3 colour; float nx, ny, gloss, height; };

class Texture
{
public:
    static constexpr int size = 512;

    explicit Texture (int kind)
    {
        std::vector<V3> colour (size * size);
        std::vector<float> height (size * size), gloss (size * size);
        for (int j = 0; j < size; ++j)
            for (int i = 0; i < size; ++i)
            {
                const auto k = static_cast<std::size_t> (j * size + i);
                gloss[k] = 0.2f;
                pattern (kind, (static_cast<float> (i) + 0.5f) * 2.0f / size, (static_cast<float> (j) + 0.5f) * 2.0f / size, colour[k], height[k], gloss[k]);
            }
        std::vector<float> nx (size * size), ny (size * size);
        for (int j = 0; j < size; ++j)
            for (int i = 0; i < size; ++i)
            {
                const auto at = [&] (int a, int b) { return height[static_cast<std::size_t> ((b & (size - 1)) * size + (a & (size - 1)))]; };
                const auto k = static_cast<std::size_t> (j * size + i);
                const float mm = 2.0f * 2000.0f / size; // distância entre os vizinhos, em milímetros
                nx[k] = juce::jlimit (-1.0f, 1.0f, (at (i - 1, j) - at (i + 1, j)) / mm);
                ny[k] = juce::jlimit (-1.0f, 1.0f, (at (i, j - 1) - at (i, j + 1)) / mm);
            }
        int n = size;
        while (true)
        {
            std::vector<Texel> level (static_cast<std::size_t> (n * n));
            for (std::size_t k = 0; k < level.size(); ++k)
            {
                const auto byte = [] (float x) { return static_cast<std::uint8_t> (clamp01 (x) * 255.0f + 0.5f); };
                level[k] = { byte (std::sqrt (juce::jmax (0.0f, colour[k].x))), byte (std::sqrt (juce::jmax (0.0f, colour[k].y))), byte (std::sqrt (juce::jmax (0.0f, colour[k].z))),
                             byte (gloss[k]), static_cast<std::int8_t> (nx[k] * 127.0f), static_cast<std::int8_t> (ny[k] * 127.0f), byte (height[k] / 40.0f + 0.5f), 0 };
            }
            levels.push_back (std::move (level));
            if (n == 1)
                break;
            const int h = n / 2;
            const auto halve = [n, h] (auto& a) {
                for (int j = 0; j < h; ++j)
                    for (int i = 0; i < h; ++i)
                    {
                        const auto o = static_cast<std::size_t> (2 * j * n + 2 * i);
                        a[static_cast<std::size_t> (j * h + i)] = (a[o] + a[o + 1] + a[o + static_cast<std::size_t> (n)] + a[o + static_cast<std::size_t> (n) + 1]) * 0.25f;
                    }
            };
            halve (colour); halve (height); halve (gloss); halve (nx); halve (ny);
            n = h;
        }
    }

    // u, v em ladrilhos; footprint = quantos ladrilhos cabem num pixel.
    TexSample at (float u, float v, float footprint) const
    {
        const float texels = footprint * size;
        int level = 0, n = size;
        for (float t = texels; t > 1.35f && n > 1; t *= 0.5f, n /= 2)
            ++level;
        const auto& data = levels[static_cast<std::size_t> (level)];
        const float x = fract (u) * static_cast<float> (n) - 0.5f + static_cast<float> (n), y = fract (v) * static_cast<float> (n) - 0.5f + static_cast<float> (n);
        const int ix = static_cast<int> (x), iy = static_cast<int> (y), m = n - 1;
        const float a = x - static_cast<float> (ix), b = y - static_cast<float> (iy);
        const Texel* const row0 = data.data() + (iy & m) * n;
        const Texel* const row1 = data.data() + ((iy + 1) & m) * n;
        const Texel &p = row0[ix & m], &q = row0[(ix + 1) & m], &r = row1[ix & m], &s = row1[(ix + 1) & m];
        const float wp = (1 - a) * (1 - b), wq = a * (1 - b), wr = (1 - a) * b, ws = a * b;
        const auto f = [&] (auto member) {
            return wp * static_cast<float> (p.*member) + wq * static_cast<float> (q.*member) + wr * static_cast<float> (r.*member) + ws * static_cast<float> (s.*member);
        };
        constexpr float k = 1.0f / 255.0f, kn = 1.0f / 127.0f;
        const V3 c (f (&Texel::r) * k, f (&Texel::g) * k, f (&Texel::b) * k);
        return { c * c, f (&Texel::nx) * kn, f (&Texel::ny) * kn, f (&Texel::gloss) * k, f (&Texel::height) * k };
    }

    static const Texture& get (int kind)
    {
        static std::array<std::once_flag, numTextures> once;
        static std::array<std::unique_ptr<Texture>, numTextures> store;
        const auto i = static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (numTextures) - 1, kind));
        std::call_once (once[i], [i] { store[i] = std::make_unique<Texture> (static_cast<int> (i)); });
        return *store[i];
    }

private:
    // Fio da madeira: x atravessa a fibra, y corre com ela. 0..1.
    static float grain (float x, float y, int seed)
    {
        const float warp = fbm (x * 4.0f, y * 1.0f, 3, 8, seed, 2) * 2.6f;
        const float rings = 0.5f + 0.5f * std::sin ((x * 32.0f + warp * 6.0f) * pi);
        const float fine = noise (x * 128.0f, y * 4.0f, 256, seed + 3, 8), hair = noise (x * 128.0f + 31.0f, y * 8.0f, 256, seed + 9, 16);
        return 0.4f * rings + 0.35f * fine + 0.25f * hair;
    }

    static void pattern (int kind, float x, float y, V3& c, float& h, float& gl)
    {
        // Distância até a borda de uma faixa de largura w: serve para juntas e rejuntes.
        const auto edge = [] (float t, float w) { const float f = fract (t / w) * w; return juce::jmin (f, w - f); };
        switch (kind)
        {
            case texConcrete:
            {
                const float a = fbm (x * 2, y * 2, 5, 4), b = fbm (x * 16, y * 16, 3, 32, 3);
                const float pit = smooth (0.80f, 0.9f, noise (x * 32, y * 32, 64, 7));
                const float seam = 1.0f - smooth (0.004f, 0.012f, juce::jmin (edge (x, 2.0f), edge (y, 1.0f)));
                const float dx = edge (x + 0.5f, 1.0f), dy = edge (y + 0.25f, 0.5f), tie = 1.0f - smooth (0.018f, 0.024f, std::sqrt (dx * dx + dy * dy));
                c = mix (rgb (0x6b6a68), rgb (0xa9a59c), clamp01 (a * 1.5f - 0.25f)) * (0.86f + 0.28f * b);
                c = c * (1.0f - 0.45f * pit) * (1.0f - 0.5f * seam) * (1.0f - 0.55f * tie);
                h = 3.0f * a + 1.2f * b - 2.0f * pit - 4.0f * seam - 6.0f * tie;
                gl = 0.28f + 0.2f * a;
                break;
            }
            case texBrick:
            {
                constexpr float bh = 2.0f / 26.0f;
                const int row = static_cast<int> (y / bh);
                const float xs = x + ((row & 1) != 0 ? 0.125f : 0.0f) + 2.0f;
                const int col = static_cast<int> (xs / 0.25f) % 8;
                const float wob = (noise (x * 32, y * 32, 64, 2) - 0.5f) * 0.007f;
                const float d = juce::jmin (edge (xs, 0.25f), edge (y, bh)) + wob;
                const float in = smooth (0.004f, 0.010f, d), r1 = hash01 (row, col, 1), r2 = hash01 (row, col, 2);
                const float g = fbm (x * 16, y * 16, 4, 32, 4);
                V3 b = mix (rgb (0x7a3626), rgb (0xb2603f), r1);
                b = mix (b, rgb (0x4a2a26), r2 > 0.86f ? 0.7f : 0.0f);
                b = b * (0.65f + 0.7f * g);
                c = mix (rgb (0x8d8378) * (0.6f + 0.6f * g), b, in);
                h = in * (7.0f + 3.0f * r2) + 3.0f * g;
                gl = 0.18f + 0.1f * in;
                break;
            }
            case texPlanks:
            case texParquet:
            {
                float u = x, w = y;
                int id;
                float d;
                if (kind == texPlanks)
                {
                    const int plank = static_cast<int> (x / 0.125f);
                    const float shift = hash01 (plank, 8) * 2.0f;
                    w = y + shift;
                    d = juce::jmin (edge (x, 0.125f), edge (w, 2.0f));
                    id = plank;
                }
                else // espinha de peixe não emenda bem; taco em blocos alternados
                {
                    const int bx = static_cast<int> (x / 0.5f), by = static_cast<int> (y / 0.5f);
                    if (((bx + by) & 1) != 0)
                        std::swap (u, w);
                    d = juce::jmin (edge (u, 0.1f), edge (w, 0.5f));
                    id = static_cast<int> (u / 0.1f) + 31 * bx + 57 * by;
                }
                const float r = hash01 (id, 3), g = grain (u, w, id & 15);
                const float gap = 1.0f - smooth (0.0015f, 0.0045f, d);
                c = mix (rgb (0x6d4425), rgb (0xb98550), clamp01 (0.15f + 0.55f * g + 0.4f * (r - 0.3f)));
                c = c * (0.72f + 0.5f * r) * (1.0f - 0.8f * gap);
                h = 0.7f * g - 3.0f * gap + 0.6f * smooth (0.0f, 0.012f, d);
                gl = 0.55f + 0.2f * g - 0.35f * gap;
                break;
            }
            case texGlass: // caixilho escuro com vidro azulado
            {
                const float d = juce::jmin (edge (x, 1.0f), edge (y, 1.0f)), frame = 1.0f - smooth (0.024f, 0.028f, d);
                const float a = fbm (x * 2 + y * 2, y * 2, 3, 4, 5);
                c = mix (rgb (0x5b8794) * (0.55f + 0.8f * a), rgb (0x23282c), frame);
                h = 10.0f * frame + 1.5f * a;
                gl = frame > 0.5f ? 0.4f : 0.97f;
                break;
            }
            case texTile:
            {
                const int i = static_cast<int> (x / 0.25f), j = static_cast<int> (y / 0.25f);
                const float d = juce::jmin (edge (x, 0.25f), edge (y, 0.25f)), in = smooth (0.002f, 0.005f, d);
                const float r = hash01 (i, j, 9), a = fbm (x * 4, y * 4, 4, 8, 6);
                c = mix (rgb (0x6f716c), mix (rgb (0xb4b6ae), rgb (0xdedcd2), 0.65f * r + 0.35f * a) * (0.82f + 0.3f * a), in);
                h = 2.2f * smooth (0.0f, 0.011f, d) + 1.2f * a + 0.5f * r;
                gl = mix (0.15f, 0.88f, in);
                break;
            }
            case texPlaster:
            {
                const float a = fbm (x * 1, y * 1, 5, 2, 8), b = fbm (x * 8 + 2.0f * a, y * 8, 4, 16, 9);
                c = mix (rgb (0xa8987c), rgb (0xd3c6aa), clamp01 (0.2f + 0.8f * a)) * (0.86f + 0.24f * b);
                h = 4.0f * a + 2.6f * b;
                gl = 0.16f + 0.1f * b;
                break;
            }
            case texCarpet:
            {
                const float a = fbm (x * 4, y * 4, 3, 8, 10), b = noise (x * 128, y * 128, 256, 11), t = noise (x * 64, y * 128, 128, 12, 256);
                c = mix (rgb (0x43222f), rgb (0x74414f), 0.35f * a + 0.65f * b) * (0.8f + 0.4f * a);
                h = 5.0f * b + 3.0f * t;
                gl = 0.02f;
                break;
            }
            case texCurtain:
            {
                const float w = x + 0.012f * std::sin (y * pi * 2.0f) + 0.03f * (noise (x * 4, y * 1, 8, 13, 2) - 0.5f);
                const float f = 0.5f + 0.5f * std::sin (w * pi * 14.0f), f2 = 0.5f + 0.5f * std::sin (w * pi * 30.0f + 1.0f);
                c = mix (rgb (0x3f0c14), rgb (0x93222c), 0.15f + 0.65f * f + 0.2f * f2) * (0.9f + 0.2f * noise (x * 64, y * 64, 128, 14));
                h = 30.0f * f + 6.0f * f2;
                gl = 0.22f;
                break;
            }
            case texFoam: // cunhas de 0,5 m, girando a cada placa
            {
                const int i = static_cast<int> (x / 0.5f), j = static_cast<int> (y / 0.5f);
                const float t = ((i + j) & 1) != 0 ? x : y, f = fract (t / 0.0625f), wedge = 1.0f - std::abs (2.0f * f - 1.0f);
                const float gap = 1.0f - smooth (0.002f, 0.008f, juce::jmin (edge (x, 0.5f), edge (y, 0.5f)));
                c = rgb (0x3d434d) * (0.22f + 1.0f * wedge) * (1.0f - 0.6f * gap) * (0.85f + 0.3f * noise (x * 128, y * 128, 256, 15));
                h = 24.0f * wedge - 8.0f * gap;
                gl = 0.04f;
                break;
            }
            case texAshlar: // cantaria: fiadas de 0,4 m
            {
                const int row = static_cast<int> (y / 0.4f);
                const float width = 2.0f / 3.0f, xs = x + ((row & 1) != 0 ? width * 0.5f : 0.0f) + (row == 2 ? 0.13f : 0.0f) + 2.0f;
                const int col = static_cast<int> (xs / width) % 3;
                const float a = fbm (x * 4, y * 4, 5, 8, 16), b = fbm (x * 1, y * 1, 3, 2, 17), r = hash01 (row, col, 18);
                const float d = juce::jmin (edge (xs, width), edge (y, 0.4f)) + 0.008f * (a - 0.5f), in = smooth (0.004f, 0.014f, d);
                c = mix (rgb (0x857b6c), rgb (0xb9ad97), clamp01 (0.5f * r + 0.6f * b)) * (0.72f + 0.5f * a);
                c = mix (rgb (0x4c463e), c, in);
                h = 8.0f * in + 7.0f * a + 3.0f * r;
                gl = 0.14f + 0.12f * a;
                break;
            }
            case texWood: // madeira lisa, sem juntas
            {
                const float g = grain (x, y, 5), a = fbm (x * 2, y * 1, 3, 4, 19, 2);
                c = mix (rgb (0x5a351c), rgb (0xa06c3c), clamp01 (0.65f * g + 0.45f * a));
                h = 0.8f * g;
                gl = 0.5f + 0.15f * g;
                break;
            }
            case texMarble: // xadrez claro e escuro, 0,5 m
            {
                const int i = static_cast<int> (x / 0.5f), j = static_cast<int> (y / 0.5f);
                const float a = fbm (x * 2, y * 2, 5, 4, 20), vein = 1.0f - smooth (0.0f, 0.045f, std::abs (fbm (x * 4 + 3.0f * a, y * 4, 4, 8, 21) - 0.5f));
                const float d = juce::jmin (edge (x, 0.5f), edge (y, 0.5f)), in = smooth (0.0015f, 0.004f, d);
                const V3 light = rgb (0xc9beaa) * (0.8f + 0.3f * a) * (1.0f - 0.25f * vein), dark = mix (rgb (0x37332f), rgb (0x6d655c), 0.7f * vein) * (0.75f + 0.5f * a);
                c = (((i + j) & 1) != 0 ? light : dark) * (0.35f + 0.65f * in);
                h = 1.5f * in;
                gl = 0.4f + 0.45f * in;
                break;
            }
            case texLeather:
            {
                const float a = noise (x * 64, y * 64, 128, 22), b = noise (x * 128, y * 128, 256, 23), d = fbm (x * 4, y * 4, 3, 8, 24);
                c = V3 (1.0f, 1.0f, 1.0f) * (0.55f + 0.3f * a + 0.3f * d);
                h = 1.6f * a + 0.8f * b;
                gl = 0.5f + 0.2f * a;
                break;
            }
            default: // texFabric: trama neutra, para tingir
            {
                const float a = 0.5f + 0.5f * std::sin (x * pi * 256.0f), b = 0.5f + 0.5f * std::sin (y * pi * 256.0f), d = fbm (x * 8, y * 8, 4, 16, 25);
                c = V3 (1.0f, 1.0f, 1.0f) * (0.5f + 0.18f * (a + b) + 0.35f * d);
                h = 1.2f * (a + b) + 2.0f * d;
                gl = 0.05f;
                break;
            }
        }
    }

    std::vector<std::vector<Texel>> levels;
};

//==============================================================================
// O ponto que está sendo pintado; a função do material pode mexer em tudo.
struct Surface
{
    V3 pos;               // metros, na sala
    float u = 0, v = 0;   // metros, na superfície
    V3 normal, view;      // view aponta para a câmera
    V3 albedo, glow;      // cor da superfície e luz própria
    float gloss = 0.2f;   // 0 fosco .. 1 espelhado
    float spec = 0.04f;   // força do brilho; metais perto de 0,6
    float foot = 0;       // metros por pixel: suma com detalhe menor que isto
};

struct Finish
{
    int tex = -1;                 // Tex, ou -1 para cor lisa
    V3 tint { 1.0f, 1.0f, 1.0f }; // multiplica a textura; sem textura, é a cor
    float gloss = -1.0f;          // -1: o da textura
    float spec = 0.04f;
    V3 glow {};                   // luz própria
    float bump = 1.0f;            // força do relevo
    float scale = 1.0f;           // 2 = desenho duas vezes maior
    float mirror = 0.0f;          // reflexo da sala: só vale para superfícies em z = 0
    float macro = 0.25f;          // manchas grandes, para o ladrilho não aparecer repetido
    std::function<void (Surface&)> code;

    Finish tinted (V3 k) const { auto m = *this; m.tint = m.tint * k; return m; }
};

// Finish da sala (índice de SalaParams) como textura.
inline Finish material (int index)
{
    Finish m;
    m.tex = juce::jlimit (0, static_cast<int> (numMaterials) - 1, index);
    return m;
}
inline Finish textured (int tex, V3 tint = { 1.0f, 1.0f, 1.0f }, float scale = 1.0f)
{
    Finish m;
    m.tex = tex; m.tint = tint; m.scale = scale;
    return m;
}
inline Finish plain (V3 colour, float gloss = 0.3f, float spec = 0.04f)
{
    Finish m;
    m.tint = colour; m.gloss = gloss; m.spec = spec; m.macro = 0.1f;
    return m;
}
inline Finish metal (V3 colour, float gloss = 0.7f) { auto m = plain (colour, gloss, 0.6f); return m; }
inline Finish glowing (V3 light) { auto m = plain ({ 0.0f, 0.0f, 0.0f }); m.glow = light; return m; }

struct Light
{
    V3 pos, colour;                       // colour = luz a 1 m
    float range = 15.0f;                  // metros; além disto não ilumina
    float size = 0.3f;                    // evita estouro perto da lâmpada
    V3 dir { 0.0f, 0.0f, -1.0f };         // para onde aponta (spot e sol)
    float cosInner = -1.0f, cosOuter = -2.0f; // cone do spot
    bool sun = false;                     // raios paralelos em toda a cena, sem queda
    float beam = 0.0f;                    // feixe visível no ar
    int shadow = 0;                       // lado do mapa de sombra em pixels; 0 = sem sombra
    float wrap = 0.0f;                    // 0 luz dura .. 1 luz que dá a volta
    float spec = 1.0f;
    std::function<V3 (V3)> gobo;          // filtro de cor no ponto (vitral, janela)

    Light with (float beamPower, int shadowSize = 0) const { auto l = *this; l.beam = beamPower; l.shadow = shadowSize; return l; }
};

inline Light point (V3 pos, V3 colour, float range, float size = 0.3f)
{
    Light l;
    l.pos = pos; l.colour = colour; l.range = range; l.size = size;
    return l;
}
inline Light spot (V3 pos, V3 target, V3 colour, float range, float halfAngleDegrees, float softness = 0.4f)
{
    auto l = point (pos, colour, range);
    l.dir = unit (target - pos);
    l.cosOuter = std::cos (halfAngleDegrees * pi / 180.0f);
    l.cosInner = std::cos (halfAngleDegrees * (1.0f - softness) * pi / 180.0f);
    return l;
}
inline Light sunlight (V3 dir, V3 colour)
{
    Light l;
    l.sun = true; l.dir = unit (dir); l.colour = colour;
    return l;
}

//==============================================================================
namespace detail
{
    // Divide "count" tarefas entre algumas threads; a que chamou também trabalha.
    template <typename Fn>
    void parallel (int count, bool many, Fn&& fn)
    {
        std::atomic<int> next { 0 };
        const auto work = [&] { for (int i; (i = next.fetch_add (1)) < count;) fn (i); };
        std::array<std::thread, 5> pool;
        const int extra = many ? juce::jlimit (0, 5, juce::jmin (static_cast<int> (std::thread::hardware_concurrency()) - 1, count - 1)) : 0;
        try
        {
            for (int i = 0; i < extra; ++i)
                pool[static_cast<std::size_t> (i)] = std::thread (work);
        }
        catch (const std::system_error&) {} // sem threads sobrando: segue com as que há
        work();
        for (auto& t : pool)
            if (t.joinable())
                t.join();
    }

    // Projeção linear 3x4: (x, y, w) = m * (mundo, 1). w = profundidade em metros.
    struct Lens
    {
        float m[3][4] {};
        V3 eye, ax, ay, a0;   // raio do pixel = ax * px + ay * py + a0, com profundidade 1
        float focal = 800.0f; // pixels por metro a 1 m
        bool ortho = false;

        V3 apply (V3 p) const
        {
            return { m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3], m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
                     m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3] };
        }
        V3 ray (float px, float py) const { return ax * px + ay * py + a0; }
    };

    // Triângulo já na tela: três bordas e a proximidade (1/w), tudo linear em x e y.
    struct Flat { float a[3], b[3], c[3], za, zb, zc, y0, y1; int id; };

    struct Tri
    {
        V3 p0, flat, d1, d2;       // d1, d2: base que devolve as coordenadas dentro do triângulo
        V3 n0, n1, n2;             // normais dos cantos (n1 e n2 já menos n0)
        V3 gu, gv, tu, tv;         // gradiente das coordenadas da superfície
        float u0 = 0, v0 = 0;
        V3 p1, p2;
        int mat = 0;
        bool smooth = false, casts = true, mirrored = true;
    };

    // Recorta em w >= near (e z >= 0 no reflexo) e entrega os triângulos de tela.
    template <typename Out>
    void project (const Tri& t, int id, const Lens& lens, float near, bool aboveFloor, Out&& out)
    {
        std::array<V3, 5> poly { t.p0, t.p1, t.p2 };
        std::size_t n = 3;
        const auto clip = [&] (auto&& distance) {
            std::array<V3, 5> r;
            std::size_t k = 0;
            for (std::size_t i = 0; i < n; ++i)
            {
                const V3 a = poly[i], b = poly[(i + 1) % n];
                const float da = distance (a), db = distance (b);
                if (da >= 0.0f && k < r.size())
                    r[k++] = a;
                if ((da >= 0.0f) != (db >= 0.0f) && k < r.size())
                    r[k++] = a + (b - a) * (da / (da - db));
            }
            poly = r;
            n = k;
        };
        if (aboveFloor)
        {
            if (juce::jmin (t.p0.z, t.p1.z, t.p2.z) < 0.004f)
                clip ([] (V3 p) { return p.z - 0.004f; });
        }
        if (! lens.ortho)
        {
            const auto depth = [&] (V3 p) { return lens.m[2][0] * p.x + lens.m[2][1] * p.y + lens.m[2][2] * p.z + lens.m[2][3] - near; };
            if (juce::jmin (depth (t.p0), depth (t.p1), depth (t.p2)) < 0.0f)
                clip (depth);
        }
        if (n < 3)
            return;
        std::array<V3, 5> s;
        for (std::size_t i = 0; i < n; ++i)
        {
            const V3 q = lens.apply (poly[i]);
            s[i] = lens.ortho ? V3 (q.x, q.y, 1000.0f - q.z) : V3 (q.x / q.z, q.y / q.z, 1.0f / q.z);
        }
        for (std::size_t i = 1; i + 1 < n; ++i)
        {
            V3 a = s[0], b = s[i], c = s[i + 1];
            float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::abs (area) < 1.0e-5f)
                continue;
            if (area < 0.0f)
            {
                std::swap (b, c);
                area = -area;
            }
            Flat f;
            const std::array<V3, 3> v { a, b, c };
            for (std::size_t e = 0; e < 3; ++e)
            {
                const V3 p = v[e], q = v[(e + 1) % 3];
                f.a[e] = p.y - q.y;
                f.b[e] = q.x - p.x;
                f.c[e] = p.x * q.y - q.x * p.y;
            }
            f.za = ((b.z - a.z) * (c.y - a.y) - (c.z - a.z) * (b.y - a.y)) / area;
            f.zb = ((c.z - a.z) * (b.x - a.x) - (b.z - a.z) * (c.x - a.x)) / area;
            f.zc = a.z - f.za * a.x - f.zb * a.y;
            f.y0 = juce::jmin (a.y, b.y, c.y);
            f.y1 = juce::jmax (a.y, b.y, c.y);
            f.id = id;
            out (f);
        }
    }

    // Uma linha de amostras em y, com a primeira em x = ox.
    inline bool span (const Flat& f, float y, float ox, int width, int& x0, int& x1)
    {
        float lo = 0.0f, hi = static_cast<float> (width);
        for (int e = 0; e < 3; ++e)
        {
            const float k = f.b[e] * y + f.c[e];
            if (f.a[e] > 0.0f)
                lo = juce::jmax (lo, -k / f.a[e] - ox);
            else if (f.a[e] < 0.0f)
                hi = juce::jmin (hi, -k / f.a[e] - ox);
            else if (k < 0.0f)
                return false;
        }
        x0 = static_cast<int> (std::ceil (lo));
        x1 = juce::jmin (width, static_cast<int> (std::ceil (hi)));
        return x0 < x1;
    }

    struct ShadowMap
    {
        Lens lens;
        int size = 0;
        std::vector<float> near;

        // 0 na sombra, 1 na luz, com a borda amaciada.
        float at (V3 p) const
        {
            const V3 q = lens.apply (p);
            if (! lens.ortho && q.z < 0.05f)
                return 1.0f;
            const float iw = lens.ortho ? 1.0f : 1.0f / q.z, x = q.x * iw - 0.5f, y = q.y * iw - 0.5f;
            if (x < 1.0f || y < 1.0f || x > static_cast<float> (size - 3) || y > static_cast<float> (size - 3))
                return 1.0f;
            const float z = lens.ortho ? 1000.0f - q.z + 0.05f : 1.0f / juce::jmax (0.05f, q.z - 0.02f - 0.006f * q.z);
            const int ix = static_cast<int> (x), iy = static_cast<int> (y);
            const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
            const float wx[4] { 1.0f - fx, 1.0f, 1.0f, fx }, wy[4] { 1.0f - fy, 1.0f, 1.0f, fy };
            float lit = 0.0f;
            for (int j = 0; j < 4; ++j)
            {
                const float* const row = near.data() + (iy + j - 1) * size + ix - 1;
                float r = 0.0f;
                for (int i = 0; i < 4; ++i)
                    r += row[i] <= z ? wx[i] : 0.0f;
                lit += r * wy[j];
            }
            return lit * (1.0f / 9.0f);
        }
    };

    // Borrão de caixa separável, duas passadas, em imagem de V3.
    inline void blur (std::vector<V3>& img, int w, int h, int radius, int passes = 2)
    {
        if (radius < 1 || w < 2 || h < 2)
            return;
        std::vector<V3> line (static_cast<std::size_t> (juce::jmax (w, h)));
        const auto run = [&] (V3* data, int n, int stride) {
            const int r = juce::jmin (radius, n - 1);
            const float k = 1.0f / static_cast<float> (2 * r + 1);
            for (int i = 0; i < n; ++i)
                line[static_cast<std::size_t> (i)] = data[i * stride];
            const auto at = [&] (int i) { return line[static_cast<std::size_t> (juce::jlimit (0, n - 1, i))]; };
            V3 sum;
            for (int i = -r; i <= r; ++i)
                sum += at (i);
            for (int i = 0; i < n; ++i)
            {
                data[i * stride] = sum * k;
                sum += at (i + r + 1) - at (i - r);
            }
        };
        for (int p = 0; p < passes; ++p)
        {
            for (int y = 0; y < h; ++y)
                run (img.data() + y * w, w, 1);
            for (int x = 0; x < w; ++x)
                run (img.data() + x, h, w);
        }
    }

    // Leitura com interpolação; x e y em pixels da imagem.
    inline V3 bilinear (const std::vector<V3>& img, int w, int h, float x, float y)
    {
        x = juce::jlimit (0.0f, static_cast<float> (w - 1) - 0.001f, x - 0.5f);
        y = juce::jlimit (0.0f, static_cast<float> (h - 1) - 0.001f, y - 0.5f);
        const int ix = static_cast<int> (x), iy = static_cast<int> (y), jx = juce::jmin (w - 1, ix + 1), jy = juce::jmin (h - 1, iy + 1);
        const float a = x - static_cast<float> (ix), b = y - static_cast<float> (iy);
        const V3 *r0 = img.data() + iy * w, *r1 = img.data() + jy * w;
        return mix (mix (r0[ix], r0[jx], a), mix (r1[ix], r1[jx], a), b);
    }
}

//==============================================================================
struct P2 { float u = 0, v = 0; };

class Scene
{
public:
    // A escala de g decide quantos pixels calcular.
    Scene (const ArenaView& view, juce::Graphics& g) : W (view.p.width), L (view.p.length), H (view.p.height), v (view)
    {
        findLens (static_cast<double> (g.getInternalContext().getPhysicalPixelScaleFactor()));
        yBack = juce::jmax (L, eye.y) + 1.5f;
    }

    const float W, L, H;      // medidas da sala
    V3 eye;                   // onde a câmera está
    float yBack = 0;          // até onde vão paredes e piso, atrás da câmera

    std::vector<Light> lights;
    V3 ambientUp { 0.05f, 0.05f, 0.06f };    // luz geral vinda de cima, dos lados e de baixo
    V3 ambientSide { 0.04f, 0.04f, 0.05f };
    V3 ambientDown { 0.03f, 0.03f, 0.03f };
    V3 background {};                        // onde não há superfície
    V3 fog {};
    float fogDensity = 0.0f;                 // por metro
    float exposure = 1.0f, saturation = 1.0f, contrast = 1.0f;
    V3 tint { 1.0f, 1.0f, 1.0f }, lift {};   // cor geral e cor dos pretos
    float vignette = 0.38f, bloom = 0.35f;
    float occlusion = 1.0f, occlusionRadius = 0.6f;
    float mirrorBlur = 1.0f;                 // piso mais ou menos polido
    float cornerShade = 0.35f;               // escurece a luz geral perto dos cantos da sala

    int add (Finish m)
    {
        mats.push_back (std::move (m));
        return static_cast<int> (mats.size()) - 1;
    }

    // Vale para o que for acrescentado depois.
    bool casts = true, inMirror = true;
    // Posição, giro (radianos, em torno de z) e tamanho dos próximos objetos.
    void at (V3 origin, float yaw = 0.0f, float size = 1.0f) { org = origin; cs = std::cos (yaw) * size; sn = std::sin (yaw) * size; zoom = size; }
    void home() { at ({}); }
    V3 where (V3 p) const { return place (p); }          // do objeto para a sala
    float scale() const { return zoom; }
    float turnAngle() const { return std::atan2 (sn, cs); }

    // Tamanho aparente, em pixels por metro, para escolher o detalhe.
    float pixels (V3 p) const { return lens.focal / juce::jmax (0.3f, lens.apply (p).z); }
    float detail() const { return static_cast<float> (width); }

    //-- Formas -----------------------------------------------------------------
    void tri (int m, V3 a, V3 b, V3 c, V3 na, V3 nb, V3 nc, P2 ta, P2 tb, P2 tc, bool smoothed = true)
    {
        a = place (a); b = place (b); c = place (c);
        const V3 e1 = b - a, e2 = c - a, n = cross (e1, e2);
        const float nn = dot (n, n);
        if (nn < 1.0e-14f)
            return;
        detail::Tri t;
        t.p0 = a; t.p1 = b; t.p2 = c;
        t.flat = unit (n);
        t.d1 = cross (e2, n) * (1.0f / nn);
        t.d2 = cross (n, e1) * (1.0f / nn);
        t.smooth = smoothed;
        if (smoothed)
        {
            t.n0 = turn (na);
            t.n1 = turn (nb) - t.n0;
            t.n2 = turn (nc) - t.n0;
        }
        t.gu = t.d1 * (tb.u - ta.u) + t.d2 * (tc.u - ta.u);
        t.gv = t.d1 * (tb.v - ta.v) + t.d2 * (tc.v - ta.v);
        t.tu = unit (t.gu);
        t.tv = unit (t.gv);
        t.u0 = ta.u; t.v0 = ta.v;
        t.mat = m;
        t.casts = casts; t.mirrored = inMirror;
        tris.push_back (t);
    }

    // Quatro cantos em volta; u corre de a para b, v de a para d, em metros a partir de "from".
    void quad (int m, V3 a, V3 b, V3 c, V3 d, P2 from = {})
    {
        const float lu = length (b - a), lv = length (d - a);
        quadUV (m, a, b, c, d, from, { from.u + lu, from.v }, { from.u + lu, from.v + lv }, { from.u, from.v + lv });
    }
    void quadUV (int m, V3 a, V3 b, V3 c, V3 d, P2 ta, P2 tb, P2 tc, P2 td)
    {
        tri (m, a, b, c, {}, {}, {}, ta, tb, tc, false);
        tri (m, a, c, d, {}, {}, {}, ta, tc, td, false);
    }

    void box (int m, V3 lo, V3 hi)
    {
        const auto c = [&] (int i) { return V3 ((i & 1) != 0 ? hi.x : lo.x, (i & 2) != 0 ? hi.y : lo.y, (i & 4) != 0 ? hi.z : lo.z); };
        const auto side = [&] (int i, int j, int k, int l) {
            const V3 a = c (i), b = c (j), d = c (l);
            const float vertical = std::abs (d.z - a.z);
            // Nas faces deitadas, a fibra da madeira segue o lado maior.
            const float lu = length (b - a), lv = length (d - a);
            const P2 o { a.x * 0.37f + a.y * 0.61f, a.z };
            if (vertical < 1.0e-6f && lu > lv)
                quadUV (m, a, b, c (k), d, o, { o.u, o.v + lu }, { o.u + lv, o.v + lu }, { o.u + lv, o.v });
            else
                quad (m, a, b, c (k), d, o);
        };
        side (0, 1, 5, 4); side (2, 3, 7, 6); side (0, 2, 6, 4); side (1, 3, 7, 5); side (0, 1, 3, 2); side (4, 5, 7, 6);
    }

    // Tronco de cone de a até b. sides decide o detalhe.
    void cylinder (int m, V3 a, V3 b, float ra, float rb, int sides = 12, bool caps = true)
    {
        const V3 axis = unit (b - a), x = unit (cross (std::abs (axis.z) < 0.9f ? V3 (0.0f, 0.0f, 1.0f) : V3 (1.0f, 0.0f, 0.0f), axis)), y = cross (axis, x);
        const float len = length (b - a), slope = len > 0 ? (ra - rb) / len : 0.0f, around = 2.0f * pi * juce::jmax (ra, rb);
        for (int i = 0; i < sides; ++i)
        {
            const float t0 = static_cast<float> (i) / static_cast<float> (sides), t1 = static_cast<float> (i + 1) / static_cast<float> (sides);
            const V3 d0 = x * std::cos (t0 * 2 * pi) + y * std::sin (t0 * 2 * pi), d1 = x * std::cos (t1 * 2 * pi) + y * std::sin (t1 * 2 * pi);
            const V3 n0 = unit (d0 + axis * slope), n1 = unit (d1 + axis * slope);
            const P2 u0 { t0 * around, 0 }, u1 { t1 * around, 0 }, w0 { t0 * around, len }, w1 { t1 * around, len };
            tri (m, a + d0 * ra, a + d1 * ra, b + d1 * rb, n0, n1, n1, u0, u1, w1);
            tri (m, a + d0 * ra, b + d1 * rb, b + d0 * rb, n0, n1, n0, u0, w1, w0);
            if (caps)
            {
                const auto uv = [] (V3 d, float r) { return P2 { dot (d, { 1.0f, 0.3f, 0.0f }) * r, dot (d, { 0.0f, 1.0f, 0.3f }) * r }; };
                if (ra > 0) tri (m, a, a + d0 * ra, a + d1 * ra, {}, {}, {}, {}, uv (d0, ra), uv (d1, ra), false);
                if (rb > 0) tri (m, b, b + d0 * rb, b + d1 * rb, {}, {}, {}, {}, uv (d0, rb), uv (d1, rb), false);
            }
        }
    }

    // Peça torneada em pé: perfil de (raio, altura) girado em volta de z.
    void lathe (int m, V3 base, const std::vector<P2>& profile, int sides = 16)
    {
        std::vector<V3> normals;
        for (std::size_t i = 0; i < profile.size(); ++i)
        {
            const auto &p = profile[i > 0 ? i - 1 : 0], &q = profile[juce::jmin (profile.size() - 1, i + 1)];
            normals.push_back (unit ({ q.v - p.v, 0.0f, p.u - q.u }));
        }
        float along = 0;
        for (std::size_t k = 0; k + 1 < profile.size(); ++k)
        {
            const auto p = profile[k], q = profile[k + 1];
            const float seg = std::hypot (q.u - p.u, q.v - p.v), around = 2 * pi * juce::jmax (p.u, q.u);
            const V3 face = unit ({ q.v - p.v, 0.0f, p.u - q.u });
            // Quina viva continua viva: só amacia onde o perfil é curvo.
            const V3 np = dot (normals[k], face) > 0.8f ? normals[k] : face, nq = dot (normals[k + 1], face) > 0.8f ? normals[k + 1] : face;
            for (int i = 0; i < sides; ++i)
            {
                const float t0 = static_cast<float> (i) / static_cast<float> (sides), t1 = static_cast<float> (i + 1) / static_cast<float> (sides);
                const float c0 = std::cos (t0 * 2 * pi), s0 = std::sin (t0 * 2 * pi), c1 = std::cos (t1 * 2 * pi), s1 = std::sin (t1 * 2 * pi);
                const auto pt = [&] (P2 r, float c, float s) { return base + V3 (r.u * c, r.u * s, r.v); };
                const auto nm = [] (V3 n, float c, float s) { return V3 (n.x * c, n.x * s, n.z); };
                const P2 a { t0 * around, along }, b { t1 * around, along }, c { t1 * around, along + seg }, d { t0 * around, along + seg };
                if (p.u > 1.0e-4f)
                    tri (m, pt (p, c0, s0), pt (p, c1, s1), pt (q, c1, s1), nm (np, c0, s0), nm (np, c1, s1), nm (nq, c1, s1), a, b, c);
                if (q.u > 1.0e-4f)
                    tri (m, pt (p, c0, s0), pt (q, c1, s1), pt (q, c0, s0), nm (np, c0, s0), nm (nq, c1, s1), nm (nq, c0, s0), a, c, d);
            }
            along += seg;
        }
    }

    void sphere (int m, V3 c, V3 radii, int sides = 12) { blob (m, c, radii, sides, juce::jmax (3, sides / 2), -0.5f * pi, 0.5f * pi); }
    void sphere (int m, V3 c, float r, int sides = 12) { sphere (m, c, { r, r, r }, sides); }
    // Só um pedaço da esfera, entre duas latitudes (radianos).
    void blob (int m, V3 c, V3 radii, int sides, int rings, float from, float to)
    {
        const auto dir = [&] (int i, int j) {
            const float a = 2 * pi * static_cast<float> (i) / static_cast<float> (sides), b = mix (from, to, static_cast<float> (j) / static_cast<float> (rings));
            return V3 (std::cos (b) * std::cos (a), std::cos (b) * std::sin (a), std::sin (b));
        };
        const auto inv = [&] (V3 d) { return unit ({ d.x / radii.x, d.y / radii.y, d.z / radii.z }); };
        const auto uv = [&] (int i, int j) { return P2 { 2 * pi * radii.x * static_cast<float> (i) / static_cast<float> (sides), radii.z * (to - from) * static_cast<float> (j) / static_cast<float> (rings) }; };
        for (int j = 0; j < rings; ++j)
            for (int i = 0; i < sides; ++i)
            {
                const V3 a = dir (i, j), b = dir (i + 1, j), d = dir (i, j + 1), e = dir (i + 1, j + 1);
                tri (m, c + a * radii, c + b * radii, c + e * radii, inv (a), inv (b), inv (e), uv (i, j), uv (i + 1, j), uv (i + 1, j + 1));
                tri (m, c + a * radii, c + e * radii, c + d * radii, inv (a), inv (e), inv (d), uv (i, j), uv (i + 1, j + 1), uv (i, j + 1));
            }
    }

    // Corpo em pé feito de elipses empilhadas: { altura, raio em x, raio em y }.
    void loft (int m, const std::vector<V3>& rings, int sides, float y = 0.0f)
    {
        const auto pt = [&] (std::size_t k, int i) {
            const float a = 2 * pi * static_cast<float> (i) / static_cast<float> (sides);
            return V3 (rings[k].y * std::cos (a), y + rings[k].z * std::sin (a), rings[k].x);
        };
        const auto nm = [&] (std::size_t k, int i) {
            return unit (cross (pt (k, i + 1) - pt (k, i - 1), pt (juce::jmin (k + 1, rings.size() - 1), i) - pt (k > 0 ? k - 1 : 0, i)));
        };
        for (std::size_t k = 0; k + 1 < rings.size(); ++k)
            for (int i = 0; i < sides; ++i)
            {
                const float u = rings[k].y * 6.0f / static_cast<float> (sides), a = u * static_cast<float> (i);
                tri (m, pt (k, i), pt (k, i + 1), pt (k + 1, i + 1), nm (k, i), nm (k, i + 1), nm (k + 1, i + 1), { a, rings[k].x }, { a + u, rings[k].x }, { a + u, rings[k + 1].x });
                tri (m, pt (k, i), pt (k + 1, i + 1), pt (k + 1, i), nm (k, i), nm (k + 1, i + 1), nm (k + 1, i), { a, rings[k].x }, { a + u, rings[k + 1].x }, { a, rings[k + 1].x });
            }
    }

    // Caixa de cantos redondos: almofadas, estofados, aparelhos.
    void cushion (int m, V3 lo, V3 hi, float r, int sides = 16)
    {
        const V3 c = (lo + hi) * 0.5f, h = (hi - lo) * 0.5f;
        r = juce::jmin (r, juce::jmin (h.x, h.y, h.z));
        sides = juce::jmax (8, sides / 4 * 4);
        const int rings = sides / 2;
        const auto dir = [&] (int i, int j) {
            const float a = 2 * pi * (static_cast<float> (i) + 0.5f) / static_cast<float> (sides), b = pi * ((static_cast<float> (j)) / static_cast<float> (rings - 1) - 0.5f) * 0.999f;
            return V3 (std::cos (b) * std::cos (a), std::cos (b) * std::sin (a), std::sin (b));
        };
        const auto pt = [&] (V3 d) { return c + V3 ((d.x < 0 ? r - h.x : h.x - r) + d.x * r, (d.y < 0 ? r - h.y : h.y - r) + d.y * r, (d.z < 0 ? r - h.z : h.z - r) + d.z * r); };
        for (int j = 0; j + 1 < rings; ++j)
            for (int i = 0; i < sides; ++i)
            {
                const V3 a = dir (i, j), b = dir (i + 1, j), d = dir (i + 1, j + 1), e = dir (i, j + 1), pa = pt (a), pb = pt (b), pd = pt (d), pe = pt (e);
                const auto uv = [] (V3 p) { return P2 { p.x + p.y, p.z + 0.37f * p.y }; };
                tri (m, pa, pb, pd, a, b, d, uv (pa), uv (pb), uv (pd));
                tri (m, pa, pd, pe, a, d, e, uv (pa), uv (pd), uv (pe));
            }
        for (const int j : { 0, rings - 1 }) // tampas
            for (int i = 1; i + 1 < sides; ++i)
            {
                const V3 a = dir (0, j), b = dir (i, j), d = dir (i + 1, j), pa = pt (a), pb = pt (b), pd = pt (d);
                tri (m, pa, pb, pd, a, b, d, { pa.x, pa.y }, { pb.x, pb.y }, { pd.x, pd.y });
            }
    }

    // Cano ou cabo seguindo uma linha de pontos.
    void tube (int m, const std::vector<V3>& pts, float r, int sides = 6)
    {
        if (pts.size() < 2)
            return;
        V3 x = unit (cross (std::abs (unit (pts[1] - pts[0]).z) < 0.9f ? V3 (0.0f, 0.0f, 1.0f) : V3 (1.0f, 0.0f, 0.0f), pts[1] - pts[0]));
        std::vector<V3> prev, cur, np, nc;
        float along = 0;
        for (std::size_t k = 0; k < pts.size(); ++k)
        {
            const V3 t = unit (pts[juce::jmin (pts.size() - 1, k + 1)] - pts[k > 0 ? k - 1 : 0]);
            x = unit (x - t * dot (x, t));
            const V3 y = cross (t, x);
            cur.clear(); nc.clear();
            for (int i = 0; i <= sides; ++i)
            {
                const float a = 2 * pi * static_cast<float> (i) / static_cast<float> (sides);
                nc.push_back (x * std::cos (a) + y * std::sin (a));
                cur.push_back (pts[k] + nc.back() * r);
            }
            if (k > 0)
            {
                const float seg = length (pts[k] - pts[k - 1]), w = 2 * pi * r / static_cast<float> (sides);
                for (std::size_t i = 0; i < static_cast<std::size_t> (sides); ++i)
                {
                    const float u = w * static_cast<float> (i);
                    tri (m, prev[i], prev[i + 1], cur[i + 1], np[i], np[i + 1], nc[i + 1], { u, along }, { u + w, along }, { u + w, along + seg });
                    tri (m, prev[i], cur[i + 1], cur[i], np[i], nc[i + 1], nc[i], { u, along }, { u + w, along + seg }, { u, along + seg });
                }
                along += seg;
            }
            prev.swap (cur);
            np.swap (nc);
        }
    }

    // Contorno fechado no plano (origin, au, av), com espessura "depth". Aceita contorno côncavo.
    void extrude (int m, V3 origin, V3 au, V3 av, const std::vector<P2>& outline, V3 depth, bool front = true, bool back = false)
    {
        const auto pt = [&] (P2 p) { return origin + au * p.u + av * p.v; };
        std::vector<P2> pts = outline;
        const auto turnOf = [] (P2 a, P2 b, P2 c) { return (b.u - a.u) * (c.v - a.v) - (b.v - a.v) * (c.u - a.u); };
        float area = 0;
        for (std::size_t i = 0; i < pts.size(); ++i)
            area += pts[i].u * pts[(i + 1) % pts.size()].v - pts[(i + 1) % pts.size()].u * pts[i].v;
        if (area < 0)
            std::reverse (pts.begin(), pts.end());
        if (length (depth) > 1.0e-5f)
            for (std::size_t i = 0; i < pts.size(); ++i)
            {
                const V3 a = pt (pts[i]), b = pt (pts[(i + 1) % pts.size()]);
                quad (m, a, b, b + depth, a + depth, { a.x + a.y, a.z });
            }
        const auto cap = [&] (P2 a, P2 b, P2 c) {
            if (front) tri (m, pt (a), pt (b), pt (c), {}, {}, {}, a, b, c, false);
            if (back) tri (m, pt (a) + depth, pt (b) + depth, pt (c) + depth, {}, {}, {}, a, b, c, false);
        };
        std::size_t guard = pts.size() * pts.size() + 8;
        for (std::size_t i = 0; pts.size() > 3 && guard-- > 0;)
        {
            const std::size_t n = pts.size();
            i %= n;
            const P2 a = pts[(i + n - 1) % n], b = pts[i], c = pts[(i + 1) % n];
            bool ear = turnOf (a, b, c) > 0;
            for (std::size_t k = 0; k < n && ear; ++k)
                if (k != i && k != (i + 1) % n && k != (i + n - 1) % n)
                    ear = ! (turnOf (a, b, pts[k]) >= 0 && turnOf (b, c, pts[k]) >= 0 && turnOf (c, a, pts[k]) >= 0);
            if (ear)
            {
                cap (a, b, c);
                pts.erase (pts.begin() + static_cast<std::ptrdiff_t> (i));
            }
            else
                ++i;
        }
        if (pts.size() == 3)
            cap (pts[0], pts[1], pts[2]);
    }

    // Vão em arco: centro e meia largura ao longo da parede, peitoril, altura onde o arco nasce.
    // pointed 0 = meia-volta, 1 = ogiva; negativo = verga reta.
    // squash achata o arco (1 = altura natural).
    struct Opening { float centre, half, sill, spring, pointed, squash = 1.0f; };

    static float archRise (const Opening& o)
    {
        if (o.pointed < 0) return 0.0f;
        const float r = o.half * (1.0f + o.pointed); // raio de cada lado; centro deslocado
        return o.squash * std::sqrt (juce::jmax (0.0f, r * r - (r - o.half) * (r - o.half)));
    }
    // Altura do vão a uma distância d do centro.
    static float archTop (const Opening& o, float d)
    {
        if (o.pointed < 0) return o.spring;
        const float r = o.half * (1.0f + o.pointed), x = std::abs (d) + r - o.half;
        return o.spring + o.squash * std::sqrt (juce::jmax (0.0f, r * r - x * x));
    }
    // Pontos do arco, de um lado ao outro, com a mesma folga angular.
    static std::vector<P2> archCurve (const Opening& o, int steps = 12)
    {
        std::vector<P2> pts;
        if (o.pointed < 0)
            return { { o.centre - o.half, o.spring }, { o.centre + o.half, o.spring } };
        const float r = o.half * (1.0f + o.pointed), shift = r - o.half, last = std::acos (shift / r);
        for (int i = -steps; i <= steps; ++i)
        {
            const float a = last * (1.0f - std::abs (static_cast<float> (i)) / static_cast<float> (steps)), x = r * std::cos (a) - shift;
            pts.push_back ({ o.centre + (i < 0 ? -x : x), o.spring + o.squash * r * std::sin (a) });
        }
        return pts;
    }
    static std::vector<P2> archOutline (const Opening& o, int steps = 12)
    {
        auto pts = archCurve (o, steps);
        pts.push_back ({ o.centre + o.half, o.sill });
        pts.push_back ({ o.centre - o.half, o.sill });
        return pts;
    }

    // Parede em pé com vãos: começa em origin, corre "len" na direção along, de z0 a z1.
    // depth é a espessura (os vãos ganham o miolo); vãos em ordem e sem encostar um no outro.
    void wall (int m, V3 origin, V3 along, float len, float z0, float z1, const std::vector<Opening>& openings, V3 depth, int reveal = -1, int steps = 10)
    {
        if (reveal < 0)
            reveal = m;
        const float start = dot (origin, along); // textura presa ao mundo
        const auto pt = [&] (float u, float z) { return V3 (origin.x + along.x * u, origin.y + along.y * u, z); };
        const auto panel = [&] (float u0, float u1, float a0, float a1, float b0, float b1) { // base a0..a1, topo b0..b1
            if (u1 - u0 < 1.0e-5f || (b0 - a0 < 1.0e-5f && b1 - a1 < 1.0e-5f)) return;
            const auto uv = [&] (float u, float z) { return P2 { start + u, z }; };
            quadUV (m, pt (u0, a0), pt (u1, a1), pt (u1, b1), pt (u0, b0), uv (u0, a0), uv (u1, a1), uv (u1, b1), uv (u0, b0));
        };
        float u = 0;
        for (const auto& o : openings)
        {
            const float a = o.centre - o.half, b = o.centre + o.half;
            if (a < u - 1.0e-4f || b > len + 1.0e-4f)
                continue;
            panel (u, a, z0, z0, z1, z1);
            panel (a, b, z0, z0, juce::jmax (z0, o.sill), juce::jmax (z0, o.sill));
            const auto curve = archCurve (o, steps);
            for (std::size_t i = 0; i + 1 < curve.size(); ++i)
                panel (curve[i].u, curve[i + 1].u, juce::jmin (z1, curve[i].v), juce::jmin (z1, curve[i + 1].v), z1, z1);
            if (length (depth) > 1.0e-5f)
            {
                auto ring = archOutline (o, steps);
                for (std::size_t i = 0; i < ring.size(); ++i)
                {
                    const auto p = ring[i], q = ring[(i + 1) % ring.size()];
                    if (o.sill <= z0 + 1.0e-4f && i + 2 == ring.size())
                        continue; // porta: sem soleira
                    const V3 c = pt (p.u, juce::jmin (z1, p.v)), d = pt (q.u, juce::jmin (z1, q.v));
                    quad (reveal, c, d, d + depth, c + depth, { p.u + p.v, 0 });
                }
            }
            u = b;
        }
        panel (u, len, z0, z0, z1, z1);
    }

    // Paredes, piso e teto lisos, até atrás da câmera. -1 deixa o lado aberto.
    void shell (int front, int left, int right, int floor, int ceiling)
    {
        const bool c = std::exchange (casts, false);
        const V3 x (1.0f, 0.0f, 0.0f), y (0.0f, 1.0f, 0.0f);
        if (front >= 0) wall (front, { 0.0f, 0.0f, 0.0f }, x, W, 0, H, {}, {});
        if (left >= 0) wall (left, { 0.0f, 0.0f, 0.0f }, y, yBack, 0, H, {}, {});
        if (right >= 0) wall (right, { W, 0.0f, 0.0f }, y, yBack, 0, H, {}, {});
        if (floor >= 0) plane (floor, 0, 0, W, 0, yBack);
        if (ceiling >= 0) plane (ceiling, H, 0, W, 0, yBack);
        casts = c;
    }
    void shell (int walls, int floor, int ceiling) { shell (walls, walls, walls, floor, ceiling); }

    // Retângulo deitado na altura z.
    void plane (int m, float z, float x0, float x1, float y0, float y1)
    {
        quadUV (m, { x0, y0, z }, { x1, y0, z }, { x1, y1, z }, { x0, y1, z }, { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 });
    }

    //-- Imagem -----------------------------------------------------------------
    void render (juce::Graphics& g)
    {
        if (width < 2 || height < 2)
            return;
        const auto image = paint();
        g.setOpacity (1.0f);
        g.drawImage (image, v.bounds);
    }

private:
    using Lens = detail::Lens;
    using Flat = detail::Flat;

    V3 turn (V3 n) const { const float k = 1.0f / juce::jmax (1.0e-6f, zoom); return { (n.x * cs - n.y * sn) * k, (n.x * sn + n.y * cs) * k, n.z }; }
    V3 place (V3 p) const { return { org.x + p.x * cs - p.y * sn, org.y + p.x * sn + p.y * cs, org.z + p.z * zoom }; }

    // Descobre a câmera projetando pontos conhecidos (mínimos quadrados, 11 incógnitas).
    void findLens (double scale)
    {
        // A resolução é a da tela, com limite para não passar do tempo.
        const double bw = v.bounds.getWidth(), bh = v.bounds.getHeight();
        if (bw < 2 || bh < 2)
            return;
        resolution = juce::jmin (juce::jlimit (0.1, 4.0, scale), std::sqrt (0.95e6 / (bw * bh)));
        width = juce::jmax (2, juce::roundToInt (bw * resolution));
        height = juce::jmax (2, juce::roundToInt (bh * resolution));

        const double cx = W * 0.5, cz = H * 0.5;
        std::array<std::array<double, 12>, 11> eq {};
        const double half = bw * 0.5;
        for (const double fy : { -0.5, 0.0, 0.4, 0.7, 0.9, 1.1 })
            for (const double fx : { 0.0, 0.5, 1.0 })
                for (const double fz : { 0.0, 0.5, 1.0 })
                {
                    const Vec3 w { fx * W, fy * L - (fy < 0 ? 2.0 : 0.0), fz * H };
                    if (! v.inFront (w))
                        continue;
                    const auto s = v.project (w);
                    const double px = (s.x - v.bounds.getX()) / half - 1.0, py = (s.y - v.bounds.getY()) / half - 1.0;
                    if (std::abs (px) > 12.0 || std::abs (py) > 12.0)
                        continue;
                    const double X = w.x - cx, Y = w.y, Z = w.z - cz;
                    const std::array<double, 12> r1 { X, Y, Z, 1, 0, 0, 0, 0, -px * X, -px * Y, -px * Z, px }, r2 { 0, 0, 0, 0, X, Y, Z, 1, -py * X, -py * Y, -py * Z, py };
                    for (std::size_t i = 0; i < 11; ++i)
                        for (std::size_t j = 0; j < 12; ++j)
                            eq[i][j] += r1[i] * r1[j] + r2[i] * r2[j];
                }
        // Eliminação de Gauss com pivô.
        for (std::size_t c = 0; c < 11; ++c)
        {
            std::size_t best = c;
            for (std::size_t r = c + 1; r < 11; ++r)
                if (std::abs (eq[r][c]) > std::abs (eq[best][c]))
                    best = r;
            std::swap (eq[c], eq[best]);
            if (std::abs (eq[c][c]) < 1.0e-14)
            {
                width = 0;
                return;
            }
            for (std::size_t r = 0; r < 11; ++r)
                if (r != c)
                {
                    const double k = eq[r][c] / eq[c][c];
                    for (std::size_t j = c; j < 12; ++j)
                        eq[r][j] -= k * eq[c][j];
                }
        }
        std::array<std::array<double, 4>, 3> m {};
        for (std::size_t i = 0; i < 11; ++i)
            m[i / 4][i % 4] = eq[i][11] / eq[i][i];
        m[2][3] = 1.0;
        // Volta da caixa -1..1 para pixels e do centro da sala para o canto.
        for (std::size_t j = 0; j < 4; ++j)
            for (std::size_t i = 0; i < 2; ++i)
                m[i][j] = (m[i][j] + m[2][j]) * half * resolution;
        for (auto& row : m)
            row[3] -= row[0] * cx + row[2] * cz;
        const double norm = std::sqrt (m[2][0] * m[2][0] + m[2][1] * m[2][1] + m[2][2] * m[2][2]);
        for (auto& row : m)
            for (auto& x : row)
                x /= juce::jmax (1.0e-12, norm);

        // Inversa da parte 3x3: posição do olho e raio de cada pixel.
        const auto minor = [&] (std::size_t a, std::size_t b, std::size_t c, std::size_t d) { return m[a][c] * m[b][d] - m[a][d] * m[b][c]; };
        const double det = m[0][0] * minor (1, 2, 1, 2) - m[0][1] * minor (1, 2, 0, 2) + m[0][2] * minor (1, 2, 0, 1);
        const double k = 1.0 / det;
        const double inv[3][3] { { minor (1, 2, 1, 2) * k, -minor (0, 2, 1, 2) * k, minor (0, 1, 1, 2) * k },
                                 { -minor (1, 2, 0, 2) * k, minor (0, 2, 0, 2) * k, -minor (0, 1, 0, 2) * k },
                                 { minor (1, 2, 0, 1) * k, -minor (0, 2, 0, 1) * k, minor (0, 1, 0, 1) * k } };
        const auto col = [&] (int c) { return V3 (inv[0][c], inv[1][c], inv[2][c]); };
        const auto back = [&] (const double (&r)[3]) { return -(r[0] * m[0][3] + r[1] * m[1][3] + r[2] * m[2][3]); };
        lens.ax = col (0); lens.ay = col (1); lens.a0 = col (2);
        lens.eye = V3 (back (inv[0]), back (inv[1]), back (inv[2]));
        for (std::size_t i = 0; i < 3; ++i)
            for (std::size_t j = 0; j < 4; ++j)
                lens.m[i][j] = static_cast<float> (m[i][j]);
        lens.focal = 1.0f / juce::jmax (1.0e-9f, length (lens.ax));
        eye = lens.eye;
    }

    //-- Sombras ----------------------------------------------------------------
    void buildShadow (const Light& l, detail::ShadowMap& map) const
    {
        const int n = juce::jmax (32, l.shadow);
        map.size = n;
        const V3 f = l.dir, r = unit (cross (std::abs (f.z) < 0.95f ? V3 (0.0f, 0.0f, 1.0f) : V3 (0.0f, 1.0f, 0.0f), f)), u = cross (f, r);
        const float half = static_cast<float> (n) * 0.5f;
        auto& k = map.lens;
        const auto row = [] (float (&dst)[4], V3 a, float d) { dst[0] = a.x; dst[1] = a.y; dst[2] = a.z; dst[3] = d; };
        if (l.sun)
        {
            const V3 mid (W * 0.5f, juce::jmin (L, eye.y) * 0.5f, H * 0.5f);
            const float reach = 0.5f * length ({ W, juce::jmin (L, eye.y) + 2.0f, H }) + 1.0f, s = half / reach;
            k.ortho = true;
            row (k.m[0], r * s, half - dot (r, mid) * s);
            row (k.m[1], u * s, half - dot (u, mid) * s);
            row (k.m[2], f, 200.0f - dot (f, mid));
        }
        else
        {
            const float c = juce::jmax (0.2f, l.cosOuter), s = half * c / std::sqrt (juce::jmax (0.02f, 1.0f - c * c));
            row (k.m[0], r * s + f * half, -dot (r * s + f * half, l.pos));
            row (k.m[1], u * s + f * half, -dot (u * s + f * half, l.pos));
            row (k.m[2], f, -dot (f, l.pos));
        }
        map.near.assign (static_cast<std::size_t> (n * n), 0.0f);
        for (const auto& t : tris)
            if (t.casts)
                detail::project (t, 0, k, 0.05f, false, [&] (const Flat& q) {
                    const int y0 = juce::jmax (0, static_cast<int> (std::ceil (q.y0 - 0.5f))), y1 = juce::jmin (n - 1, static_cast<int> (std::floor (q.y1 - 0.5f)));
                    for (int y = y0; y <= y1; ++y)
                    {
                        int a, b;
                        const float sy = static_cast<float> (y) + 0.5f;
                        if (! detail::span (q, sy, 0.5f, n, a, b))
                            continue;
                        float* const line = map.near.data() + y * n;
                        const float base = q.zb * sy + q.zc + q.za * 0.5f;
                        for (int x = a; x < b; ++x)
                            line[x] = juce::jmax (line[x], base + q.za * static_cast<float> (x));
                    }
                });
    }

    V3 lightAt (std::size_t i, V3 p, V3 toLight, float d2) const // cor que chega no ponto, sem o ângulo da superfície
    {
        const auto& l = lights[i];
        V3 c = l.colour;
        if (! l.sun)
        {
            const float w = 1.0f - d2 / (l.range * l.range);
            if (w <= 0.0f)
                return {};
            float k = w * w / (d2 + l.size * l.size);
            if (l.cosOuter > -1.5f)
            {
                const float a = -dot (toLight, l.dir);
                if (a <= l.cosOuter)
                    return {};
                k *= smooth (l.cosOuter, l.cosInner, a);
            }
            c = c * k;
        }
        if (l.gobo)
        {
            c = c * l.gobo (p);
            if (c.x + c.y + c.z <= 0.0f)
                return {};
        }
        return l.shadow > 0 ? c * shadows[i].at (p) : c;
    }

    //-- Pintura de um ponto ------------------------------------------------------
    struct Shaded { V3 colour, normal; float keep = 0; }; // keep: quanto a oclusão deve poupar (luz própria)

    Shaded shade (const detail::Tri& t, V3 p, V3 view, float w, const std::vector<V3>* mirror, float px, float py) const
    {
        const auto& m = mats[static_cast<std::size_t> (t.mat)];
        const V3 q = p - t.p0;
        Surface s;
        s.pos = p;
        s.view = view;
        s.u = t.u0 + dot (q, t.gu);
        s.v = t.v0 + dot (q, t.gv);
        const float side = dot (t.flat, view) < 0.0f ? -1.0f : 1.0f;
        V3 n = t.flat;
        if (t.smooth)
        {
            n = unit (t.n0 + t.n1 * juce::jlimit (0.0f, 1.0f, dot (q, t.d1)) + t.n2 * juce::jlimit (0.0f, 1.0f, dot (q, t.d2)));
            if (dot (n, t.flat) < 0.0f)
                n = -n;
        }
        n = n * side;
        const float facing = std::abs (dot (t.flat, view));
        s.foot = w / lens.focal * (mirror == nullptr ? 2.0f : 1.0f);
        s.albedo = m.tint;
        s.gloss = m.gloss;
        s.spec = m.spec;
        s.glow = m.glow;
        if (m.tex >= 0)
        {
            const float k = 0.5f / m.scale;
            const auto tx = textures[static_cast<std::size_t> (m.tex)]->at (s.u * k, s.v * k, s.foot * k / std::sqrt (juce::jmax (0.06f, facing)));
            s.albedo = s.albedo * tx.colour;
            if (m.gloss < 0.0f)
                s.gloss = tx.gloss;
            n = unit (n + (t.tu * tx.nx + t.tv * tx.ny) * m.bump);
        }
        else if (m.gloss < 0.0f)
            s.gloss = 0.3f;
        if (m.macro > 0.0f)
            s.albedo *= 1.0f + m.macro * 2.6f * (noise (s.u * 0.47f + 7.0f, s.v * 0.41f + 3.0f) - 0.5f);
        s.normal = n;
        if (m.code)
        {
            m.code (s);
            n = unit (s.normal);
        }

        // Luz geral, mais fraca perto dos cantos da sala.
        const float up = n.z;
        V3 amb = up > 0 ? mix (ambientSide, ambientUp, up) : mix (ambientSide, ambientDown, -up);
        if (cornerShade > 0.0f)
        {
            const float r = 0.10f * juce::jmin (W, H) + 0.15f;
            const auto near = [&] (float d, float facingAway) { // só a parede mais próxima de cada eixo
                const float x = juce::jmax (0.0f, d);
                return x > 5.0f * r ? 1.0f : 1.0f - cornerShade * (1.0f - facingAway) * r * r / (r * r + x * x);
            };
            amb *= near (juce::jmin (p.z, H - p.z), std::abs (n.z)) * near (juce::jmin (p.x, W - p.x), std::abs (n.x)) * near (p.y, std::abs (n.y));
        }
        V3 diffuse = amb, shine;
        const bool shiny = s.gloss > 0.26f || s.spec > 0.1f; // no fosco o brilho não aparece
        const float rough = juce::jmax (0.05f, 1.0f - s.gloss), a2 = rough * rough * rough * rough;
        const float nv = juce::jmax (0.05f, dot (n, view));
        for (std::size_t i = 0; i < lights.size(); ++i)
        {
            const auto& l = lights[i];
            V3 dir;
            float d2 = 0;
            if (l.sun)
                dir = -l.dir;
            else
            {
                const V3 d = l.pos - p;
                d2 = dot (d, d);
                if (d2 >= l.range * l.range)
                    continue;
                dir = d * (1.0f / std::sqrt (juce::jmax (1.0e-8f, d2)));
            }
            const float raw = dot (n, dir), nl = (raw + l.wrap) / (1.0f + l.wrap);
            if (nl <= 0.0f)
                continue;
            const V3 c = lightAt (i, p, dir, d2);
            if (c.x + c.y + c.z <= 0.0f)
                continue;
            diffuse += c * nl;
            if (shiny && l.spec > 0.0f && raw > 0.0f)
            {
                const V3 h = unit (dir + view);
                const float nh = juce::jmax (0.0f, dot (n, h)), dd = nh * nh * (a2 - 1.0f) + 1.0f;
                const float d = a2 / (dd * dd + 1.0e-7f);
                const float fres = s.spec + (1.0f - s.spec) * juce::jmax (0.0f, 1.0f - 2.0f * dot (h, view)) * 0.5f;
                shine += c * (juce::jmin (d, 60.0f) * fres * raw * 0.25f * l.spec / juce::jmax (0.15f, nv));
            }
        }
        V3 col = s.albedo * diffuse * (1.0f - 0.8f * juce::jmax (0.0f, s.spec - 0.04f)) + shine * (s.spec > 0.3f ? s.albedo * 1.5f : V3 (1.0f, 1.0f, 1.0f)) + s.glow;
        if (s.spec > 0.3f) // metal: um pouco da luz geral espelhada
            col += s.albedo * mix (ambientDown, ambientUp, clamp01 (0.5f + 0.8f * (2.0f * n.z * nv - view.z))) * 2.0f;
        if (m.mirror > 0.0f && mirror != nullptr && ! mirror->empty())
        {
            const float k = 1.0f - nv, fres = 0.12f + 0.88f * k * k * k;
            const float bend = static_cast<float> (height) * 0.10f / (1.0f + 0.15f * w);
            const V3 r = detail::bilinear (*mirror, mirrorW, mirrorH, (px + n.x * bend) * 0.5f, (py + n.y * bend) * 0.5f);
            col += r * (m.mirror * fres * juce::jlimit (0.0f, 1.0f, s.gloss * 1.2f));
        }
        const float g = luma (s.glow);
        return { col, n, g / (g + luma (col) * 0.2f + 1.0e-4f) };
    }

    float fogAt (float w) const // 1 - exp (-x), por série
    {
        const float x = fogDensity * w;
        return 1.0f - 1.0f / (1.0f + x * (1.0f + x * (0.5f + x * (1.0f / 6.0f))));
    }

    // Preenche cor, profundidade e normal. No reflexo, metade do tamanho e uma amostra só.
    void rasterise (const Lens& cam, int w, int h, bool reflection, std::vector<V3>& colour, std::vector<float>* depth, std::vector<V3>* normals) const
    {
        std::vector<Flat> flats;
        flats.reserve (tris.size() + 64);
        const float fh = static_cast<float> (h);
        for (std::size_t i = 0; i < tris.size(); ++i)
        {
            if (reflection && ! tris[i].mirrored)
                continue;
            detail::project (tris[i], static_cast<int> (i), cam, 0.06f, reflection, [&] (const Flat& f) { if (f.y1 > 0 && f.y0 < fh) flats.push_back (f); });
        }
        constexpr int band = 16;
        const int bands = (h + band - 1) / band;
        std::vector<std::vector<int>> bins (static_cast<std::size_t> (bands));
        for (std::size_t i = 0; i < flats.size(); ++i)
            for (int b = juce::jmax (0, static_cast<int> (flats[i].y0) / band); b <= juce::jmin (bands - 1, static_cast<int> (flats[i].y1) / band); ++b)
                bins[static_cast<std::size_t> (b)].push_back (static_cast<int> (i));

        static constexpr float ox[4] { 0.375f, 0.875f, 0.125f, 0.625f }, oy[4] { 0.125f, 0.375f, 0.625f, 0.875f };
        const int rows = reflection ? 1 : 4;
        const auto* const mirror = reflection ? nullptr : &mirrorImage;
        const auto pick = [&] (int r) { return P2 { reflection ? 0.5f : ox[r], reflection ? 0.5f : oy[r] }; };

        detail::parallel (bands, big(), [&] (int b) {
            const int top = b * band, lines = juce::jmin (band, h - top);
            const auto stride = static_cast<std::size_t> (w);
            static thread_local std::vector<float> z; // reaproveitados entre as faixas
            static thread_local std::vector<int> id;
            z.assign (stride * static_cast<std::size_t> (lines * rows), 0.0f);
            id.assign (z.size(), -1);
            for (const int fi : bins[static_cast<std::size_t> (b)])
            {
                const auto& f = flats[static_cast<std::size_t> (fi)];
                const int y0 = juce::jmax (0, static_cast<int> (f.y0) - top), y1 = juce::jmin (lines - 1, static_cast<int> (f.y1) - top);
                for (int y = y0; y <= y1; ++y)
                    for (int r = 0; r < rows; ++r)
                    {
                        const auto o = pick (r);
                        const float sy = static_cast<float> (top + y) + o.v;
                        int a, e;
                        if (! detail::span (f, sy, o.u, w, a, e))
                            continue;
                        const auto offset = stride * static_cast<std::size_t> (y * rows + r);
                        float* const zl = z.data() + offset;
                        int* const il = id.data() + offset;
                        const float base = f.zb * sy + f.zc + f.za * o.u, step = f.za;
                        const int tri = f.id;
                        for (int x = a; x < e; ++x)
                        {
                            // Sem desvio, para o compilador fazer de quatro em quatro.
                            const float d = base + step * static_cast<float> (x), old = zl[x];
                            const int mask = -static_cast<int> (d > old);
                            zl[x] = d > old ? d : old;
                            il[x] = (tri & mask) | (il[x] & ~mask);
                        }
                    }
            }
            for (int y = 0; y < lines; ++y)
                for (int x = 0; x < w; ++x)
                {
                    int ids[4];
                    float zs[4];
                    for (int r = 0; r < rows; ++r)
                    {
                        const auto k = stride * static_cast<std::size_t> (y * rows + r) + static_cast<std::size_t> (x);
                        ids[r] = id[k];
                        zs[r] = z[k];
                    }
                    // Vizinhos da mesma peça, quase no mesmo plano: uma pintura só.
                    for (int r = 1; r < rows; ++r)
                        if (ids[r] != ids[0] && ids[r] >= 0 && ids[0] >= 0)
                        {
                            const auto &a = tris[static_cast<std::size_t> (ids[0])], &c = tris[static_cast<std::size_t> (ids[r])];
                            if (a.mat == c.mat && std::abs (zs[r] - zs[0]) < 0.004f * zs[0] && std::abs (dot (a.flat, c.flat)) > 0.94f)
                                ids[r] = ids[0];
                        }
                    const bool whole = rows == 1 || (ids[0] == ids[1] && ids[0] == ids[2] && ids[0] == ids[3]);
                    V3 sum, normal;
                    float keep = 0, nearest = 0;
                    for (int r = 0; r < rows; ++r)
                    {
                        if (ids[r] == -2)
                            continue;
                        int count = 1;
                        for (int q = r + 1; q < rows; ++q)
                            if (ids[q] == ids[r])
                            {
                                ++count;
                                ids[q] = -2;
                            }
                        const float share = static_cast<float> (count) / static_cast<float> (rows);
                        if (ids[r] < 0)
                        {
                            sum += background * share;
                            keep += share;
                            continue;
                        }
                        const auto o = whole ? P2 { 0.5f, 0.5f } : pick (r);
                        const float px = static_cast<float> (x) + o.u, py = static_cast<float> (top + y) + o.v;
                        const V3 ray = cam.ray (px, py);
                        const auto& t = tris[static_cast<std::size_t> (ids[r])];
                        float d = 1.0f / juce::jmax (1.0e-5f, zs[r]);
                        if (whole && rows > 1)
                        {
                            const float exact = dot (t.p0 - cam.eye, t.flat) / dot (ray, t.flat);
                            if (exact > 0.5f * d && exact < 2.0f * d)
                                d = exact;
                        }
                        auto c = shade (t, cam.eye + ray * d, unit (-ray), d, mirror, px, py);
                        if (reflection)
                            c.colour = mix (c.colour, fog, fogAt (d));
                        c.colour = { juce::jmin (c.colour.x, 60.0f), juce::jmin (c.colour.y, 60.0f), juce::jmin (c.colour.z, 60.0f) };
                        // Ponto muito forte dividido com vizinhos escuros: comprime para a borda não serrilhar.
                        sum += c.colour * share;
                        keep += c.keep * share;
                        if (zs[r] > nearest)
                        {
                            nearest = zs[r];
                            normal = c.normal;
                        }
                    }
                    const auto k = static_cast<std::size_t> ((top + y) * w + x);
                    colour[k] = sum;
                    if (depth != nullptr)
                    {
                        (*depth)[k] = nearest > 0 ? 1.0f / nearest : 1.0e4f;
                        (*normals)[k] = normal * (1.0f - keep); // o tamanho guarda quanto a oclusão vale
                    }
                }
        });
    }

    bool big() const { return width * height > 60000; }

    //-- Oclusão: cantos e contatos mais escuros ----------------------------------
    std::vector<float> ambientOcclusion (const std::vector<float>& depth, const std::vector<V3>& normals, int w2, int h2) const
    {
        std::vector<float> raw (static_cast<std::size_t> (w2 * h2), 1.0f), out;
        const auto pos = [&] (int x, int y) {
            const int fx = juce::jmin (width - 1, x * 2 + 1), fy = juce::jmin (height - 1, y * 2 + 1);
            return lens.ray (static_cast<float> (fx) + 0.5f, static_cast<float> (fy) + 0.5f) * depth[static_cast<std::size_t> (fy * width + fx)];
        };
        std::array<std::array<P2, 10>, 16> kernel;
        for (std::size_t k = 0; k < 16; ++k)
            for (std::size_t i = 0; i < 10; ++i)
            {
                const float a = (static_cast<float> (i) * 0.381966f + static_cast<float> ((k * 7) % 16) / 16.0f) * 2 * pi, r = (static_cast<float> (i) + 0.3f + 0.6f * static_cast<float> (k) / 16.0f) / 10.0f;
                kernel[k][i] = { std::cos (a) * r, std::sin (a) * r };
            }
        detail::parallel ((h2 + 7) / 8, big(), [&] (int block) {
            for (int y = block * 8; y < juce::jmin (h2, block * 8 + 8); ++y)
                for (int x = 0; x < w2; ++x)
                {
                    const auto full = static_cast<std::size_t> (juce::jmin (height - 1, y * 2 + 1) * width + juce::jmin (width - 1, x * 2 + 1));
                    const float w = depth[full];
                    const V3 n = normals[full];
                    if (w > 500.0f || dot (n, n) < 0.01f)
                        continue;
                    const V3 p = pos (x, y);
                    const float reach = juce::jlimit (2.0f, static_cast<float> (h2) * 0.12f, occlusionRadius * lens.focal * 0.5f / w);
                    const float limit = 1.0f / (occlusionRadius * occlusionRadius);
                    float sum = 0;
                    for (const auto& k : kernel[static_cast<std::size_t> ((x & 3) + ((y & 3) << 2))])
                    {
                        const int sx = x + static_cast<int> (k.u * reach), sy = y + static_cast<int> (k.v * reach);
                        if (sx < 0 || sy < 0 || sx >= w2 || sy >= h2)
                            continue;
                        const V3 d = pos (sx, sy) - p;
                        const float d2 = dot (d, d), fall = 1.0f - d2 * limit;
                        if (fall > 0.0f && d2 > 1.0e-8f)
                            sum += juce::jmax (0.0f, dot (d, n) / std::sqrt (d2) - 0.12f) * fall;
                    }
                    raw[static_cast<std::size_t> (y * w2 + x)] = juce::jmax (0.0f, 1.0f - occlusion * 0.26f * sum);
                }
        });
        out = raw;
        detail::parallel ((h2 + 15) / 16, big(), [&] (int block) {
            for (int y = block * 16; y < juce::jmin (h2, block * 16 + 16); ++y)
                for (int x = 0; x < w2; ++x)
                {
                    float s = 0;
                    for (int j = -2; j < 2; ++j)
                        for (int i = -2; i < 2; ++i)
                            s += raw[static_cast<std::size_t> (juce::jlimit (0, h2 - 1, y + j) * w2 + juce::jlimit (0, w2 - 1, x + i))];
                    out[static_cast<std::size_t> (y * w2 + x)] = s / 16.0f;
                }
        });
        return out;
    }

    //-- Feixes no ar -------------------------------------------------------------
    std::vector<V3> beams (const std::vector<float>& depth, int step, int wb, int hb) const
    {
        std::vector<V3> out;
        if (std::none_of (lights.begin(), lights.end(), [] (const Light& l) { return l.beam > 0; }))
            return out;
        out.resize (static_cast<std::size_t> (wb * hb));
        detail::parallel ((hb + 3) / 4, big(), [&] (int block) {
            for (int y = block * 4; y < juce::jmin (hb, block * 4 + 4); ++y)
                for (int x = 0; x < wb; ++x)
                {
                    const int fx = juce::jmin (width - 1, x * step + step / 2), fy = juce::jmin (height - 1, y * step + step / 2);
                    const V3 ray = lens.ray (static_cast<float> (fx) + 0.5f, static_cast<float> (fy) + 0.5f);
                    const float stretch = length (ray), end = juce::jmin (depth[static_cast<std::size_t> (fy * width + fx)], 90.0f);
                    const float jitter = fract (52.9829189f * fract (0.06711056f * static_cast<float> (x) + 0.00583715f * static_cast<float> (y)));
                    V3 sum;
                    for (std::size_t i = 0; i < lights.size(); ++i)
                    {
                        const auto& l = lights[i];
                        if (l.beam <= 0)
                            continue;
                        float t0 = 0.1f, t1 = end;
                        int steps = 32;
                        if (l.sun)
                        {
                            // só dentro da sala
                            if (std::abs (ray.x) > 1.0e-5f)
                            {
                                const float a = -eye.x / ray.x, b = (W - eye.x) / ray.x;
                                t1 = juce::jmin (t1, juce::jmax (a, b));
                            }
                        }
                        else if (! cone (l, ray, t0, t1))
                            continue;
                        else
                            steps = l.cosOuter > 0.8f ? 8 : 14;
                        if (t1 <= t0)
                            continue;
                        const float dt = (t1 - t0) / static_cast<float> (steps);
                        V3 part;
                        for (int s = 0; s < steps; ++s)
                        {
                            const V3 p = eye + ray * (t0 + (static_cast<float> (s) + jitter) * dt);
                            const V3 d = l.pos - p;
                            const float d2 = l.sun ? 0.0f : dot (d, d);
                            part += lightAt (i, p, l.sun ? -l.dir : d * (1.0f / std::sqrt (d2 + 1.0e-6f)), d2);
                        }
                        // Fumaça irregular, para o feixe não parecer de plástico.
                        const V3 mid = eye + ray * (0.5f * (t0 + t1));
                        const float smoke = 0.55f + 0.9f * fbm (mid.x * 0.6f + mid.y * 0.35f, mid.z * 0.7f - mid.y * 0.2f, 3, 256, 6);
                        sum += part * (dt * stretch * l.beam * smoke);
                    }
                    out[static_cast<std::size_t> (y * wb + x)] = sum;
                }
        });
        detail::blur (out, wb, hb, 1, 2);
        return out;
    }

    // Trecho do raio dentro do cone (ou esfera) da luz.
    bool cone (const Light& l, V3 ray, float& t0, float& t1) const
    {
        const V3 q = eye - l.pos;
        const float rr = dot (ray, ray), rq = dot (ray, q), qq = dot (q, q);
        const float disc = rq * rq - rr * (qq - l.range * l.range);
        if (disc <= 0)
            return false;
        const float root = std::sqrt (disc);
        t0 = juce::jmax (t0, (-rq - root) / rr);
        t1 = juce::jmin (t1, (-rq + root) / rr);
        if (l.cosOuter <= 0.05f)
            return t1 > t0;
        const float c2 = l.cosOuter * l.cosOuter, rd = dot (ray, l.dir), qd = dot (q, l.dir);
        if (std::abs (rd) > 1.0e-5f) // lado da frente da lâmpada
        {
            const float plane = -qd / rd;
            if (rd > 0) t0 = juce::jmax (t0, plane);
            else t1 = juce::jmin (t1, plane);
        }
        else if (qd < 0)
            return false;
        const float a = rd * rd - c2 * rr, b = rd * qd - c2 * rq, c = qd * qd - c2 * qq, delta = b * b - a * c;
        if (delta <= 0)
            return a > 0 && t1 > t0;
        const float s = std::sqrt (delta);
        if (a < 0)
        {
            t0 = juce::jmax (t0, (-b + s) / a);
            t1 = juce::jmin (t1, (-b - s) / a);
        }
        else if (a > 1.0e-9f)
        {
            const float lo = (-b - s) / a, hi = (-b + s) / a;
            if (rd > 0) t0 = juce::jmax (t0, hi);
            else t1 = juce::jmin (t1, lo);
        }
        return t1 > t0;
    }

    //-- Tudo junto ----------------------------------------------------------------
    juce::Image paint()
    {
        ARENA_MARK ("inicio");
        textures.fill (nullptr);
        std::vector<int> wanted;
        for (const auto& m : mats)
            if (m.tex >= 0 && std::find (wanted.begin(), wanted.end(), m.tex) == wanted.end())
                wanted.push_back (m.tex);
        detail::parallel (static_cast<int> (wanted.size()), true, [&] (int i) {
            const int k = wanted[static_cast<std::size_t> (i)];
            textures[static_cast<std::size_t> (k)] = &Texture::get (k);
        });

        ARENA_MARK ("texturas");
        shadows.assign (lights.size(), {});
        std::vector<std::size_t> casters;
        for (std::size_t i = 0; i < lights.size(); ++i)
            if (lights[i].shadow > 0)
                casters.push_back (i);
        detail::parallel (static_cast<int> (casters.size()), true, [&] (int i) {
            const auto k = casters[static_cast<std::size_t> (i)];
            buildShadow (lights[k], shadows[k]);
        });

        ARENA_MARK ("sombras");
        const auto total = static_cast<std::size_t> (width * height);
        if (std::any_of (mats.begin(), mats.end(), [] (const Finish& m) { return m.mirror > 0; }))
        {
            mirrorW = (width + 1) / 2;
            mirrorH = (height + 1) / 2;
            Lens low = lens;
            low.eye.z = -low.eye.z;
            for (auto* a : { &low.ax, &low.ay, &low.a0 })
                a->z = -a->z;
            low.ax *= 2.0f;
            low.ay *= 2.0f;
            for (std::size_t j = 0; j < 4; ++j)
            {
                low.m[0][j] *= 0.5f;
                low.m[1][j] *= 0.5f;
            }
            for (auto& row : low.m)
                row[2] = -row[2];
            std::vector<V3> img (static_cast<std::size_t> (mirrorW * mirrorH));
            rasterise (low, mirrorW, mirrorH, true, img, nullptr, nullptr);
            detail::blur (img, mirrorW, mirrorH, juce::roundToInt (mirrorBlur * static_cast<float> (width) / 420.0f), 2);
            mirrorImage = std::move (img);
        }

        ARENA_MARK ("reflexo");
        std::vector<V3> colour (total), normals (total);
        std::vector<float> depth (total);
        rasterise (lens, width, height, false, colour, &depth, &normals);

        ARENA_MARK ("pintura");
        const int w2 = (width + 1) / 2, h2 = (height + 1) / 2;
        const auto ao = ambientOcclusion (depth, normals, w2, h2);
        ARENA_MARK ("oclusao");
        const int step = big() ? 4 : 2, wb = (width + step - 1) / step, hb = (height + step - 1) / step;
        const auto air = beams (depth, step, wb, hb);

        ARENA_MARK ("feixes");
        // Névoa, oclusão e feixes; depois o brilho em volta das luzes.
        const int wg = (width + 3) / 4, hg = (height + 3) / 4;
        std::vector<V3> halo (static_cast<std::size_t> (wg * hg));
        detail::parallel (hg, big(), [&] (int block) {
            for (int y = block * 4; y < juce::jmin (height, block * 4 + 4); ++y)
                for (int x = 0; x < width; ++x)
                {
                    const auto k = static_cast<std::size_t> (y * width + x);
                    const float weight = length (normals[k]);
                    const float shadeHere = 1.0f - weight * (1.0f - aoAt (ao, w2, h2, (static_cast<float> (x) + 0.5f) * 0.5f, (static_cast<float> (y) + 0.5f) * 0.5f));
                    V3 c = colour[k] * shadeHere;
                    if (depth[k] < 5000.0f)
                        c = mix (c, fog, fogAt (depth[k]));
                    if (! air.empty())
                        c += detail::bilinear (air, wb, hb, (static_cast<float> (x) + 0.5f) / static_cast<float> (step), (static_cast<float> (y) + 0.5f) / static_cast<float> (step));
                    c = c * exposure;
                    colour[k] = c;
                    const float l = juce::jmax (c.x, c.y, c.z);
                    halo[static_cast<std::size_t> (block * wg + x / 4)] += c * (0.0625f * (0.12f + smooth (0.6f, 2.5f, l)) / (1.0f + 0.06f * l));
                }
        });
        auto wide = shrink (halo, wg, hg);
        const int ww = (wg + 3) / 4, hw = (hg + 3) / 4;
        const float unitBlur = static_cast<float> (width) / 1280.0f;
        detail::blur (halo, wg, hg, juce::roundToInt (3.0f * unitBlur), 2);
        detail::blur (wide, ww, hw, juce::jmax (1, juce::roundToInt (5.0f * unitBlur)), 3);

        ARENA_MARK ("brilho");
        juce::Image image (juce::Image::RGB, width, height, false, juce::SoftwareImageType());
        {
            juce::Image::BitmapData bits (image, juce::Image::BitmapData::writeOnly);
            detail::parallel ((height + 7) / 8, big(), [&] (int block) {
                for (int y = block * 8; y < juce::jmin (height, block * 8 + 8); ++y)
                {
                    const float sy = static_cast<float> (y) + 0.5f, ny = 2.0f * sy / static_cast<float> (height) - 1.0f;
                    for (int x = 0; x < width; ++x)
                    {
                        const float sx = static_cast<float> (x) + 0.5f, nx = 2.0f * sx / static_cast<float> (width) - 1.0f;
                        V3 c = colour[static_cast<std::size_t> (y * width + x)];
                        c += (detail::bilinear (halo, wg, hg, sx * 0.25f, sy * 0.25f) * 0.55f + detail::bilinear (wide, ww, hw, sx * 0.0625f, sy * 0.0625f) * 0.8f) * bloom;
                        const float r2 = nx * nx * 0.75f + ny * ny * 0.6f;
                        c = c * tint * (1.0f - vignette * smooth (0.25f, 1.5f, r2)) + lift;
                        const float g = luma (c);
                        c = mix ({ g, g, g }, c, saturation);
                        const float grainy = (hash01 (x, y) - 0.5f) * 1.6f / 255.0f;
                        const auto out = [&] (float a) {
                            a = juce::jmax (0.0f, a);
                            float t = std::sqrt (clamp01 (a * (2.51f * a + 0.03f) / (a * (2.43f * a + 0.59f) + 0.14f)));
                            t = mix (t, t * t * (3.0f - 2.0f * t), contrast - 1.0f);
                            return static_cast<juce::uint8> (clamp01 (t + grainy) * 255.0f + 0.5f);
                        };
                        reinterpret_cast<juce::PixelRGB*> (bits.getPixelPointer (x, y))->setARGB (255, out (c.x), out (c.y), out (c.z));
                    }
                }
            });
        }
        ARENA_MARK ("saida");
        return image;
    }

    static float aoAt (const std::vector<float>& a, int w, int h, float x, float y)
    {
        x = juce::jlimit (0.0f, static_cast<float> (w - 1) - 0.001f, x - 0.5f);
        y = juce::jlimit (0.0f, static_cast<float> (h - 1) - 0.001f, y - 0.5f);
        const int ix = static_cast<int> (x), iy = static_cast<int> (y), jx = juce::jmin (w - 1, ix + 1), jy = juce::jmin (h - 1, iy + 1);
        const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
        const float *r0 = a.data() + iy * w, *r1 = a.data() + jy * w;
        return mix (mix (r0[ix], r0[jx], fx), mix (r1[ix], r1[jx], fx), fy);
    }

    static std::vector<V3> shrink (const std::vector<V3>& src, int w, int h)
    {
        const int ww = (w + 3) / 4, hh = (h + 3) / 4;
        std::vector<V3> out (static_cast<std::size_t> (ww * hh));
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                out[static_cast<std::size_t> (y / 4 * ww + x / 4)] += src[static_cast<std::size_t> (y * w + x)] * 0.0625f;
        return out;
    }

    const ArenaView& v;
    Lens lens;
    int width = 0, height = 0, mirrorW = 0, mirrorH = 0;
    double resolution = 1.0;
    V3 org;
    float cs = 1.0f, sn = 0.0f, zoom = 1.0f;
    std::vector<Finish> mats;
    std::vector<detail::Tri> tris;
    std::vector<detail::ShadowMap> shadows;
    std::vector<V3> mirrorImage;
    std::array<const Texture*, numTextures> textures {};
};

//==============================================================================
// Ajudantes para paintLive: poucos pixels, desenho comum do JUCE.
inline juce::Colour toColour (V3 c, float alpha)
{
    const auto b = [] (float x) { return static_cast<juce::uint8> (std::sqrt (clamp01 (x)) * 255.0f); };
    return juce::Colour (b (c.x), b (c.y), b (c.z)).withAlpha (clamp01 (alpha));
}

// Halo macio de raio em pixels.
inline void halo (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour colour)
{
    if (radius < 0.5f || colour.getAlpha() == 0)
        return;
    juce::ColourGradient fill (colour, c, colour.withAlpha (0.0f), { c.x + radius, c.y }, true);
    fill.addColour (0.35, colour.withMultipliedAlpha (0.42f));
    fill.addColour (0.7, colour.withMultipliedAlpha (0.09f));
    g.setGradientFill (fill);
    g.fillEllipse (juce::Rectangle<float> (2 * radius, 2 * radius).withCentre (c));
}

// Halo num ponto da sala, com raio em metros.
inline void haloAt (juce::Graphics& g, const ArenaView& v, V3 p, float metres, juce::Colour colour)
{
    if (v.inFront (p))
        halo (g, v.project (p), juce::jmin (v.bounds.getHeight() * 0.25f, metres * v.pixelsPerMetre (p)), colour);
}

// Poeira que flutua dentro de uma caixa, em metros.
inline void dust (juce::Graphics& g, const ArenaView& v, V3 lo, V3 hi, int count, V3 colour, float strength, float speed = 1.0f, int seed = 1)
{
    if (v.bounds.getWidth() < 400.0f)
        count /= 5;
    const float t = static_cast<float> (std::fmod (v.time, 3600.0)) * speed;
    for (int i = 0; i < count; ++i)
    {
        const float a = hash01 (i, seed, 1), b = hash01 (i, seed, 2), c = hash01 (i, seed, 3), s = 0.4f + 0.6f * hash01 (i, seed, 4);
        const V3 p (mix (lo.x, hi.x, fract (a + 0.004f * t * s + 0.01f * std::sin (0.3f * t * s + 9.0f * b))), mix (lo.y, hi.y, b),
                    mix (lo.z, hi.z, fract (c + 0.006f * t * s)));
        if (! v.inFront (p))
            continue;
        const auto q = v.project (p);
        if (! v.bounds.contains (q))
            continue;
        const float r = juce::jlimit (0.5f, 2.2f, 0.006f * v.pixelsPerMetre (p)) * (0.6f + 0.6f * s);
        const float edge = smooth (0.0f, 0.15f, c) * 1.0f, wink = 0.55f + 0.45f * std::sin (t * (0.5f + s) + 40.0f * a);
        g.setColour (toColour (colour, strength * edge * wink * s));
        g.fillEllipse (q.x - r, q.y - r, 2 * r, 2 * r);
    }
}
} // namespace sala::paint
