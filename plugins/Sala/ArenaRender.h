#pragma once

// Pequeno pintor 3D por software para os cenários da Sala: malhas, material por pixel, sombra do
// sol, luzes com halo, feixes na névoa, reflexo plano no piso, brilho e curva de filme.
// Só código, sem arquivo de imagem e sem GPU. Usa a câmera que vier em ArenaView::project.
//
// Etapas de render(): sombra -> reflexos -> visibilidade (4 amostras por pixel) -> oclusão ->
// cor -> névoa iluminada -> brilho -> imagem. As linhas da imagem são divididas entre threads.

#include "Arena.h"

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>

namespace sala
{
namespace render
{
struct V3
{
    float x = 0, y = 0, z = 0;
    V3 operator+ (V3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    V3 operator- (V3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    V3 operator* (float k) const { return { x * k, y * k, z * k }; }
    V3 operator* (V3 o) const { return { x * o.x, y * o.y, z * o.z }; }
    V3 operator-() const { return { -x, -y, -z }; }
    V3& operator+= (V3 o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross (V3 a, V3 b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline float length (V3 a) { return std::sqrt (dot (a, a)); }
forcedinline V3 norm (V3 a) { return a * (1.0f / std::sqrt (dot (a, a) + 1.0e-20f)); }
inline V3 mix (V3 a, V3 b, float t) { return a + (b - a) * t; }
inline float mix (float a, float b, float t) { return a + (b - a) * t; }
inline float sat (float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
inline float step (float a, float b, float x) { const float t = sat ((x - a) / (b - a)); return t * t * (3.0f - 2.0f * t); }
inline int floorInt (float x) { const int i = static_cast<int> (x); return i - (static_cast<float> (i) > x ? 1 : 0); }
inline float fract (float x) { return x - static_cast<float> (floorInt (x)); }

// Cor de tela (0xRRGGBB) para luz linear.
inline V3 rgb (juce::uint32 c)
{
    const auto f = [] (juce::uint32 b) { const float s = static_cast<float> (b & 255u) / 255.0f; return s * (0.25f * s + 0.75f * s * s); };
    return { f (c >> 16), f (c >> 8), f (c) };
}

// e^-x para x >= 0, aproximado.
inline float fade (float x) { const float a = 1.0f + x * (0.25f + x * (0.03125f + x * 0.0026f)), b = a * a; return 1.0f / (b * b); }

// Arco tangente aproximado (erro < 0,005 rad).
inline float atanFast (float x)
{
    const float a = std::abs (x), z = a > 1.0f ? 1.0f / a : a;
    const float r = z * (0.7853982f + 0.273f * (1.0f - z)), s = a > 1.0f ? 1.5707963f - r : r;
    return x < 0.0f ? -s : s;
}

inline std::uint32_t hashInt (int x, int y, int z = 0)
{
    auto h = static_cast<std::uint32_t> (x) * 374761393u + static_cast<std::uint32_t> (y) * 668265263u + static_cast<std::uint32_t> (z) * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return h;
}
inline float hash (int x, int y, int z = 0) { return static_cast<float> (hashInt (x, y, z) & 0xffffffu) * (1.0f / 16777216.0f); }

// Ruído de valor em 3D, para deformar malhas (0..1).
inline float noise3 (V3 p)
{
    const int x = floorInt (p.x), y = floorInt (p.y), z = floorInt (p.z);
    const auto s = [] (float t) { return t * t * (3.0f - 2.0f * t); };
    const float fx = s (p.x - static_cast<float> (x)), fy = s (p.y - static_cast<float> (y)), fz = s (p.z - static_cast<float> (z));
    const auto row = [&] (int j, int k) { return mix (hash (x, y + j, z + k), hash (x + 1, y + j, z + k), fx); };
    return mix (mix (row (0, 0), row (1, 0), fy), mix (row (0, 1), row (1, 1), fy), fz);
}
inline float fbm3 (V3 p) { return 0.55f * noise3 (p) + 0.3f * noise3 (p * 2.1f + V3 { 7, 3, 1 }) + 0.15f * noise3 (p * 4.3f + V3 { 1, 9, 5 }); }

// Ruído em tabela que se repete, com a inclinação junto: textura e relevo por pixel, barato.
class NoiseMap
{
public:
    struct Value { float h, dx, dy; };
    static const NoiseMap& get() { static const NoiseMap n; return n; }

    // h em 0..1 (média 0,5). Uma volta da tabela por unidade.
    forcedinline Value operator() (float u, float v) const
    {
        const float x = (u - static_cast<float> (floorInt (u))) * size, y = (v - static_cast<float> (floorInt (v))) * size;
        const int ix = static_cast<int> (x), iy = static_cast<int> (y);
        const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
        const auto& a = at (ix, iy);
        const auto& b = at (ix + 1, iy);
        const auto& c = at (ix, iy + 1);
        const auto& d = at (ix + 1, iy + 1);
        const float k0 = (1.0f - fx) * (1.0f - fy), k1 = fx * (1.0f - fy), k2 = (1.0f - fx) * fy, k3 = fx * fy;
        return { a.h * k0 + b.h * k1 + c.h * k2 + d.h * k3, a.dx * k0 + b.dx * k1 + c.dx * k2 + d.dx * k3, a.dy * k0 + b.dy * k1 + c.dy * k2 + d.dy * k3 };
    }
    float h (float u, float v) const { return (*this) (u, v).h; }

private:
    static constexpr int size = 256;
    std::vector<Value> data;
    const Value& at (int x, int y) const { return data[static_cast<std::size_t> ((y & (size - 1)) * size + (x & (size - 1)))]; }

    NoiseMap() : data (static_cast<std::size_t> (size * size))
    {
        const auto value = [] (int x, int y, int period, int seed) {
            const float u = static_cast<float> (x * period) / size, v = static_cast<float> (y * period) / size;
            const int i = floorInt (u), j = floorInt (v);
            const auto s = [] (float t) { return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f); };
            const float fu = s (u - static_cast<float> (i)), fv = s (v - static_cast<float> (j));
            const auto n = [&] (int a, int b) { return hash ((i + a) % period, (j + b) % period, seed); };
            return mix (mix (n (0, 0), n (1, 0), fu), mix (n (0, 1), n (1, 1), fu), fv);
        };
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                float h = 0, a = 0.5f, sum = 0;
                for (int o = 0, period = 6; o < 5; ++o, period *= 2, a *= 0.55f)
                {
                    h += a * value (x, y, period, o);
                    sum += a;
                }
                data[static_cast<std::size_t> (y * size + x)].h = sat ((h / sum - 0.5f) * 1.7f + 0.5f);
            }
        for (int y = 0; y < size; ++y)
            for (int x = 0; x < size; ++x)
            {
                auto& d = data[static_cast<std::size_t> (y * size + x)];
                d.dx = 0.5f * (at (x + 1, y).h - at (x - 1 + size, y).h) * 32.0f;
                d.dy = 0.5f * (at (x, y + 1).h - at (x, y - 1 + size).h) * 32.0f;
            }
    }
};

// Divide n linhas em fatias entre as threads (a que chamou também trabalha).
template <typename F>
void parallel (int n, int threads, int chunk, F&& f)
{
    std::atomic<int> next { 0 };
    const auto work = [&] {
        for (int a = next.fetch_add (chunk); a < n; a = next.fetch_add (chunk))
            f (a, juce::jmin (n, a + chunk));
    };
    std::vector<std::thread> pool;
    if (n > chunk)
        for (int i = 1; i < threads; ++i)
            pool.emplace_back (work);
    work();
    for (auto& t : pool)
        t.join();
}

//==============================================================================
struct Vertex { V3 p, n; float u = 0, v = 0; };
struct Triangle { int a, b, c; int mat; float seed; };

// Malha do cenário. "mat" é o número que o cenário dá à superfície.
struct Mesh
{
    std::vector<Vertex> verts;
    std::vector<Triangle> tris;

    int vert (V3 p, V3 n, float u = 0, float v = 0) { verts.push_back ({ p, n, u, v }); return static_cast<int> (verts.size()) - 1; }
    void tri (int a, int b, int c, int mat, float seed = 0) { tris.push_back ({ a, b, c, mat, seed }); }

    // a, b, c, d em volta; u de a para b, v de a para d.
    void quad (V3 a, V3 b, V3 c, V3 d, int mat, float seed = 0)
    {
        const auto n = norm (cross (b - a, d - a));
        const int i = vert (a, n, 0, 0);
        vert (b, n, 1, 0);
        vert (c, n, 1, 1);
        vert (d, n, 0, 1);
        tri (i, i + 1, i + 2, mat, seed);
        tri (i, i + 2, i + 3, mat, seed);
    }

    // Caixa girada: centro da base, meias medidas e giro em torno de z.
    void box (V3 base, float hx, float hy, float h, int mat, float angle = 0, float seed = 0)
    {
        const float c = std::cos (angle), s = std::sin (angle);
        const auto p = [&] (float x, float y, float z) { return V3 { base.x + x * c - y * s, base.y + x * s + y * c, base.z + z }; };
        quad (p (-hx, -hy, 0), p (hx, -hy, 0), p (hx, -hy, h), p (-hx, -hy, h), mat, seed);
        quad (p (hx, hy, 0), p (-hx, hy, 0), p (-hx, hy, h), p (hx, hy, h), mat, seed);
        quad (p (hx, -hy, 0), p (hx, hy, 0), p (hx, hy, h), p (hx, -hy, h), mat, seed);
        quad (p (-hx, hy, 0), p (-hx, -hy, 0), p (-hx, -hy, h), p (-hx, hy, h), mat, seed);
        quad (p (-hx, -hy, h), p (hx, -hy, h), p (hx, hy, h), p (-hx, hy, h), mat, seed);
        quad (p (-hx, hy, 0), p (hx, hy, 0), p (hx, -hy, 0), p (-hx, -hy, 0), mat, seed);
    }
    void boxTo (V3 lo, V3 hi, int mat, float seed = 0)
    {
        box ({ 0.5f * (lo.x + hi.x), 0.5f * (lo.y + hi.y), lo.z }, 0.5f * (hi.x - lo.x), 0.5f * (hi.y - lo.y), hi.z - lo.z, mat, 0, seed);
    }

    static void basis (V3 axis, V3& s, V3& t)
    {
        s = norm (cross (axis, std::abs (axis.z) < 0.9f ? V3 { 0, 0, 1 } : V3 { 1, 0, 0 }));
        t = cross (s, axis);
    }

    // Viga reta de seção quadrada entre dois pontos.
    void beam (V3 a, V3 b, float half, int mat, float seed = 0) { tube (a, b, half * 1.414f, half * 1.414f, 4, mat, seed, false); }

    // Cone ou cilindro entre dois pontos; smooth = parede arredondada.
    void tube (V3 a, V3 b, float ra, float rb, int sides, int mat, float seed = 0, bool smooth = true, bool caps = false)
    {
        V3 s, t;
        const auto axis = norm (b - a);
        basis (axis, s, t);
        const auto dir = [&] (float k) { const float w = 6.2831853f * (k + 0.5f) / static_cast<float> (sides); return s * std::cos (w) + t * std::sin (w); };
        for (int i = 0; i < sides; ++i)
        {
            const auto d0 = dir (static_cast<float> (i)), d1 = dir (static_cast<float> (i + 1));
            const auto flat = norm (d0 + d1);
            const float u0 = static_cast<float> (i) / static_cast<float> (sides), u1 = static_cast<float> (i + 1) / static_cast<float> (sides);
            const int k = vert (a + d0 * ra, smooth ? d0 : flat, u0, 0);
            vert (a + d1 * ra, smooth ? d1 : flat, u1, 0);
            vert (b + d1 * rb, smooth ? d1 : flat, u1, 1);
            vert (b + d0 * rb, smooth ? d0 : flat, u0, 1);
            tri (k, k + 1, k + 2, mat, seed);
            tri (k, k + 2, k + 3, mat, seed);
            if (caps)
            {
                const int c = vert (b, axis);
                vert (b + d0 * rb, axis);
                vert (b + d1 * rb, axis);
                tri (c, c + 1, c + 2, mat, seed);
                const int e = vert (a, -axis);
                vert (a + d0 * ra, -axis);
                vert (a + d1 * ra, -axis);
                tri (e, e + 1, e + 2, mat, seed);
            }
        }
    }

    void path (const std::vector<V3>& points, float radius, int sides, int mat, float seed = 0)
    {
        for (std::size_t i = 1; i < points.size(); ++i)
            tube (points[i - 1], points[i], radius, radius, sides, mat, seed);
    }

    // Peça torneada: perfil (raio, altura) girado em torno de z; sx e sy achatam.
    void lathe (V3 base, const std::vector<juce::Point<float>>& profile, int sides, int mat, float sx = 1, float sy = 1, float seed = 0)
    {
        const int rows = static_cast<int> (profile.size()), first = static_cast<int> (verts.size());
        for (int j = 0; j < rows; ++j)
        {
            const auto p = profile[static_cast<std::size_t> (j)];
            const auto d = profile[static_cast<std::size_t> (juce::jmin (rows - 1, j + 1))] - profile[static_cast<std::size_t> (juce::jmax (0, j - 1))];
            for (int i = 0; i <= sides; ++i)
            {
                const float w = 6.2831853f * static_cast<float> (i) / static_cast<float> (sides), c = std::cos (w), s = std::sin (w);
                vert ({ base.x + p.x * c * sx, base.y + p.x * s * sy, base.z + p.y }, norm ({ d.y * c / sx, d.y * s / sy, -d.x }),
                      static_cast<float> (i) / static_cast<float> (sides), static_cast<float> (j) / static_cast<float> (juce::jmax (1, rows - 1)));
            }
        }
        for (int j = 0; j + 1 < rows; ++j)
            for (int i = 0; i < sides; ++i)
            {
                const int k = first + j * (sides + 1) + i;
                tri (k, k + 1, k + sides + 2, mat, seed);
                tri (k, k + sides + 2, k + sides + 1, mat, seed);
            }
    }

    void ball (V3 c, float r, int sides, int mat, float seed = 0, float squash = 1)
    {
        std::vector<juce::Point<float>> profile;
        const int rows = juce::jmax (3, sides / 2);
        for (int i = 0; i <= rows; ++i)
        {
            const float a = 3.1415927f * static_cast<float> (i) / static_cast<float> (rows);
            profile.push_back ({ r * std::sin (a), -r * squash * std::cos (a) });
        }
        lathe (c, profile, sides, mat, 1, 1, seed);
    }

    // Superfície qualquer: f (u, v) em 0..1, com normais calculadas da própria forma.
    template <typename F>
    void grid (int nu, int nv, int mat, F&& f, float seed = 0, bool flat = false)
    {
        const int first = static_cast<int> (verts.size());
        for (int j = 0; j <= nv; ++j)
            for (int i = 0; i <= nu; ++i)
            {
                const float u = static_cast<float> (i) / static_cast<float> (nu), v = static_cast<float> (j) / static_cast<float> (nv);
                vert (f (u, v), {}, u, v);
            }
        const auto at = [&] (int i, int j) -> Vertex& { return verts[static_cast<std::size_t> (first + juce::jlimit (0, nv, j) * (nu + 1) + juce::jlimit (0, nu, i))]; };
        for (int j = 0; j <= nv; ++j)
            for (int i = 0; i <= nu; ++i)
                at (i, j).n = norm (cross (at (i + 1, j).p - at (i - 1, j).p, at (i, j + 1).p - at (i, j - 1).p));
        for (int j = 0; j < nv; ++j)
            for (int i = 0; i < nu; ++i)
            {
                const int k = first + j * (nu + 1) + i;
                if (! flat)
                {
                    tri (k, k + 1, k + nu + 2, mat, seed);
                    tri (k, k + nu + 2, k + nu + 1, mat, seed);
                    continue;
                }
                // Facetas, como gelo e pedra lascada.
                const Vertex q[4] { verts[static_cast<std::size_t> (k)], verts[static_cast<std::size_t> (k + 1)],
                                    verts[static_cast<std::size_t> (k + nu + 2)], verts[static_cast<std::size_t> (k + nu + 1)] };
                const int order[2][3] { { 0, 1, 2 }, { 0, 2, 3 } };
                for (const auto& o : order)
                {
                    const auto n = norm (cross (q[o[1]].p - q[o[0]].p, q[o[2]].p - q[o[0]].p));
                    const int t = vert (q[o[0]].p, n, q[o[0]].u, q[o[0]].v);
                    vert (q[o[1]].p, n, q[o[1]].u, q[o[1]].v);
                    vert (q[o[2]].p, n, q[o[2]].u, q[o[2]].v);
                    tri (t, t + 1, t + 2, mat, seed);
                }
            }
    }
};

//==============================================================================
struct Light { V3 at, colour; float radius = 5; float halo = 0; }; // halo = brilho da névoa em volta

// Um ponto visível, já em metros.
struct Fragment
{
    V3 pos, normal, view, dx, dy; // view aponta para o olho; dx e dy = passo de um pixel na superfície
    float u = 0, v = 0, seed = 0, distance = 0;
    int mat = 0;
    // Quanto um pixel cobre ao longo de um eixo, em metros.
    float cover (V3 axis) const { return std::abs (dot (dx, axis)) + std::abs (dot (dy, axis)) + 1.0e-5f; }
};

struct Surface
{
    V3 albedo { 0.5f, 0.5f, 0.5f }, normal, emission;
    float gloss = 0.1f;   // tamanho do reflexo das luzes (0 fosco .. 1 espelho)
    float specular = 0.2f;
    float mirror = 0.0f;  // reflexo do piso (0..1; cresce no olhar rasante)
    float blur = 0.0f;    // reflexo borrado
    float through = 0.0f; // luz que atravessa (folha, gelo)
    float ripple = 0.0f;  // quanto o relevo entorta o reflexo
};

struct Stage
{
    Mesh mesh;
    std::vector<Light> lights;
    bool sun = false;
    V3 sunDirection { 0, 0, -1 }, sunColour; // direção em que a luz viaja
    float sunHaze = 0.0f;                    // feixes visíveis
    V3 skyLight { 0.1f, 0.1f, 0.1f }, groundLight { 0.05f, 0.05f, 0.05f };
    V3 fog;
    float fogDensity = 0.0f, fogTop = 1.0e6f; // acima de fogTop a névoa some
    float occlusion = 0.6f;                  // raio da sombra de contato, em metros
    float exposure = 1.0f, bloom = 0.25f, vignette = 0.35f, contrast = 0.0f;
    V3 shadows { 0, 0, 0 };                  // tom somado às sombras
    V3 roomSize { 1, 1, 1 };
    std::uint64_t noShadow = 0;              // materiais que não tapam o sol (bits)
    std::uint64_t notInFloor = 0;            // materiais que não aparecem no reflexo do piso
    bool floorMirror = false;
    float mirrorSky = 1.0f;                  // brilho do céu visto nos reflexos
    // Espelho vertical extra: superfícies "mirrorMat" refletem o plano que passa por mirrorAt.
    int mirrorMat = -1;
    V3 mirrorAt, mirrorNormal;
    std::function<void (const Fragment&, Surface&)> paint;
    std::function<V3 (V3)> background; // cor do que está fora da sala, pela direção do olhar
};

//==============================================================================
class Renderer
{
public:
    // Desenha o cenário em v.bounds. maxPixels limita o custo em telas grandes.
    static void draw (juce::Graphics& g, const ArenaView& v, const Stage& stage, double maxPixels = 1.3e6)
    {
        const auto area = v.bounds;
        if (area.isEmpty())
            return;
        double scale = juce::jlimit (0.5, 3.0, static_cast<double> (g.getInternalContext().getPhysicalPixelScaleFactor()));
        scale = juce::jmin (scale, std::sqrt (maxPixels / juce::jmax (1.0, static_cast<double> (area.getWidth()) * area.getHeight())));
        const int w = juce::jmax (8, juce::roundToInt (area.getWidth() * scale)), h = juce::jmax (8, juce::roundToInt (area.getHeight() * scale));
        Renderer r (stage, w, h);
        if (! r.findCamera (v))
        {
            g.setColour (juce::Colour (0xff101216));
            g.fillRect (area);
            return;
        }
        const auto image = r.render();
        g.setOpacity (1.0f);
        g.drawImage (image, area);
    }

private:
    struct Camera
    {
        double m[3][4] {};  // mundo -> (x*w, y*w, w), com w em metros à frente do olho
        V3 eye;
        V3 du, dv, d0;      // direção do pixel (x, y): du*x + dv*y + d0, avançando 1 m em profundidade
        V3 ray (float x, float y) const { return du * x + dv * y + d0; }

        bool complete()
        {
            const auto& a = m;
            const double det = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
                             + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
            if (! (std::abs (det) > 1.0e-12))
                return false;
            double inv[3][3];
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j)
                {
                    const int r0 = (j + 1) % 3, r1 = (j + 2) % 3, c0 = (i + 1) % 3, c1 = (i + 2) % 3;
                    inv[i][j] = (a[r0][c0] * a[r1][c1] - a[r0][c1] * a[r1][c0]) / det;
                }
            const auto column = [&] (int j) { return V3 { static_cast<float> (inv[0][j]), static_cast<float> (inv[1][j]), static_cast<float> (inv[2][j]) }; };
            du = column (0);
            dv = column (1);
            d0 = column (2);
            double e[3];
            for (int i = 0; i < 3; ++i)
                e[i] = -(inv[i][0] * a[0][3] + inv[i][1] * a[1][3] + inv[i][2] * a[2][3]);
            eye = { static_cast<float> (e[0]), static_cast<float> (e[1]), static_cast<float> (e[2]) };
            return true;
        }

        // A mesma câmera vendo o mundo espelhado no plano (ponto, normal).
        Camera mirrored (V3 at, V3 n, double pixelScale) const
        {
            Camera c;
            const double k[3] { n.x, n.y, n.z }, d = dot (at, n);
            for (int i = 0; i < 3; ++i)
            {
                const double unit = i < 2 ? pixelScale : 1.0, along = m[i][0] * k[0] + m[i][1] * k[1] + m[i][2] * k[2];
                for (int j = 0; j < 3; ++j)
                    c.m[i][j] = unit * (m[i][j] - 2.0 * along * k[j]);
                c.m[i][3] = unit * (m[i][3] + 2.0 * along * d);
            }
            c.complete();
            return c;
        }
    };

    // Triângulo pronto para a tela: contorno e 1/profundidade linear em x e y.
    struct Setup
    {
        float x[4], y[4];
        int n = 0;
        float izx = 0, izy = 0, iz0 = 0, top = 0, bottom = 0;
        int tri = 0;
    };

    struct Buffer
    {
        int w = 0, h = 0;
        std::vector<V3> data;
        Buffer() = default;
        Buffer (int width, int height) : w (width), h (height), data (static_cast<std::size_t> (width * height)) {}
        V3& at (int x, int y) { return data[static_cast<std::size_t> (y * w + x)]; }
        const V3& at (int x, int y) const { return data[static_cast<std::size_t> (y * w + x)]; }
    };

    const Stage& s;
    int W, H, threads;
    Camera cam;

    const Vertex& corner (int id) const { return s.mesh.verts[static_cast<std::size_t> (id)]; }
    const Triangle& triangle (int id) const { return s.mesh.tris[static_cast<std::size_t> (id)]; }

    Renderer (const Stage& stage, int w, int h) : s (stage), W (w), H (h)
    {
        threads = w * h < 60000 ? 1 : juce::jlimit (1, 8, static_cast<int> (std::thread::hardware_concurrency()));
    }

    // Recupera a matriz da câmera a partir de project(): 11 incógnitas por mínimos quadrados.
    bool findCamera (const ArenaView& v)
    {
        const double size[3] { v.p.width, v.p.length, v.p.height };
        double a[11][12] {};
        int used = 0;
        for (const double fy : { 0.0, 0.08, 0.2, 0.35, 0.5, 0.65, 0.8 })
            for (int c = 0; c < 4; ++c)
            {
                const double q[3] { static_cast<double> (c & 1), fy, static_cast<double> (c >> 1) };
                const Vec3 world { q[0] * size[0], q[1] * size[1], q[2] * size[2] };
                if (! v.inFront (world))
                    continue;
                const auto pt = v.project (world);
                const double sx = (pt.x - v.bounds.getX()) / v.bounds.getWidth(), sy = (pt.y - v.bounds.getY()) / v.bounds.getHeight();
                if (std::abs (sx) > 60.0 || std::abs (sy) > 60.0)
                    continue;
                ++used;
                const double weight = 1.0 / (1.0 + std::abs (sx) + std::abs (sy));
                for (int k = 0; k < 2; ++k)
                {
                    const double t = k == 0 ? sx : sy;
                    double row[12] {};
                    for (int j = 0; j < 3; ++j)
                    {
                        row[4 * k + j] = q[j];
                        row[8 + j] = -t * q[j];
                    }
                    row[4 * k + 3] = 1.0;
                    row[11] = t;
                    for (int i = 0; i < 11; ++i)
                        for (int j = 0; j < 12; ++j)
                            a[i][j] += weight * row[i] * row[j];
                }
            }
        if (used < 6)
            return false;
        for (int i = 0; i < 11; ++i)
        {
            int best = i;
            for (int r = i + 1; r < 11; ++r)
                if (std::abs (a[r][i]) > std::abs (a[best][i]))
                    best = r;
            for (int j = 0; j < 12; ++j)
                std::swap (a[i][j], a[best][j]);
            if (std::abs (a[i][i]) < 1.0e-14)
                return false;
            for (int r = 0; r < 11; ++r)
                if (r != i)
                {
                    const double f = a[r][i] / a[i][i];
                    for (int j = i; j < 12; ++j)
                        a[r][j] -= f * a[i][j];
                }
        }
        double p[12];
        for (int i = 0; i < 11; ++i)
            p[i] = a[i][11] / a[i][i];
        p[11] = 1.0;
        double unit = 0;
        for (int j = 0; j < 3; ++j)
            unit += juce::square (p[8 + j] / size[j]);
        unit = 1.0 / std::sqrt (juce::jmax (1.0e-30, unit));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 4; ++j)
                cam.m[i][j] = p[4 * i + j] * unit * (i == 0 ? W : i == 1 ? H : 1) / (j < 3 ? size[j] : 1.0);
        return cam.complete();
    }

    //==========================================================================
    std::vector<Setup> setup (const Camera& c, int w, int h, std::uint64_t skip, bool clip, V3 at, V3 n) const
    {
        constexpr float nearest = 0.12f;
        std::vector<Setup> out;
        out.reserve (s.mesh.tris.size());
        std::vector<V3> screen (s.mesh.verts.size()); // x*w, y*w, w
        for (std::size_t i = 0; i < screen.size(); ++i)
        {
            const auto p = s.mesh.verts[i].p;
            const auto row = [&] (int r) { return static_cast<float> (c.m[r][0] * p.x + c.m[r][1] * p.y + c.m[r][2] * p.z + c.m[r][3]); };
            screen[i] = { row (0), row (1), row (2) };
        }
        for (std::size_t t = 0; t < s.mesh.tris.size(); ++t)
        {
            const auto& tri = s.mesh.tris[t];
            if ((skip >> tri.mat & 1u) != 0)
                continue;
            const V3 q[3] { screen[static_cast<std::size_t> (tri.a)], screen[static_cast<std::size_t> (tri.b)], screen[static_cast<std::size_t> (tri.c)] };
            if (q[0].z < nearest && q[1].z < nearest && q[2].z < nearest)
                continue;
            const V3 p0 = corner (tri.a).p, p1 = corner (tri.b).p, p2 = corner (tri.c).p;
            if (clip && dot (p0 - at, n) <= 0.002f && dot (p1 - at, n) <= 0.002f && dot (p2 - at, n) <= 0.002f)
                continue;
            Setup o;
            o.tri = static_cast<int> (t);
            for (int i = 0; i < 3; ++i)
            {
                const auto a = q[i], b = q[(i + 1) % 3];
                if (a.z >= nearest)
                {
                    o.x[o.n] = a.x / a.z;
                    o.y[o.n++] = a.y / a.z;
                }
                if ((a.z >= nearest) != (b.z >= nearest))
                {
                    const auto m = a + (b - a) * ((nearest - a.z) / (b.z - a.z));
                    o.x[o.n] = m.x / nearest;
                    o.y[o.n++] = m.y / nearest;
                }
            }
            o.top = o.bottom = o.y[0];
            float left = o.x[0], right = o.x[0];
            for (int i = 1; i < o.n; ++i)
            {
                o.top = juce::jmin (o.top, o.y[i]);
                o.bottom = juce::jmax (o.bottom, o.y[i]);
                left = juce::jmin (left, o.x[i]);
                right = juce::jmax (right, o.x[i]);
            }
            if (o.bottom < 0.0f || o.top > static_cast<float> (h) || right < 0.0f || left > static_cast<float> (w))
                continue;
            const auto normal = cross (p1 - p0, p2 - p0);
            const float k = dot (normal, p0 - c.eye);
            if (std::abs (k) < 1.0e-12f)
                continue;
            o.izx = dot (normal, c.du) / k;
            o.izy = dot (normal, c.dv) / k;
            o.iz0 = dot (normal, c.d0) / k;
            out.push_back (o);
        }
        return out;
    }

    // Trecho [a, b) da linha y coberto pelo contorno.
    static bool span (const Setup& t, float y, float& a, float& b)
    {
        a = 1.0e9f;
        b = -1.0e9f;
        for (int i = 0, j = t.n - 1; i < t.n; j = i++)
        {
            const float y0 = t.y[j], y1 = t.y[i];
            if ((y0 <= y) != (y1 <= y))
            {
                const float x = t.x[j] + (t.x[i] - t.x[j]) * ((y - y0) / (y1 - y0));
                a = juce::jmin (a, x);
                b = juce::jmax (b, x);
            }
        }
        return b > a;
    }

    // Primeiro e último pixel cujo centro (deslocado de ox) cai em [a, b).
    static int firstPixel (float a, float ox) { return juce::jmax (0, static_cast<int> (std::ceil (juce::jmax (-1.0f, a - ox)))); }
    static int lastPixel (float b, float ox, int w) { return juce::jmin (w - 1, static_cast<int> (std::ceil (juce::jmin (static_cast<float> (w) + 1.0f, b - ox))) - 1); }

    struct Visibility
    {
        int w = 0, h = 0, samples = 1;
        std::unique_ptr<float[]> iz;
        std::unique_ptr<int[]> id;
        // Cada linha guarda uma faixa por amostra: x corre contínuo na memória.
        std::size_t index (int x, int y, int k = 0) const { return static_cast<std::size_t> ((y * samples + k) * w + x); }
    };

    void rasterise (const std::vector<Setup>& list, Visibility& out, int w, int h, int samples) const
    {
        static constexpr float sampleX[4] { 0.375f, 0.875f, 0.125f, 0.625f }, sampleY[4] { 0.125f, 0.375f, 0.625f, 0.875f };
        out.w = w;
        out.h = h;
        out.samples = samples;
        const auto total = static_cast<std::size_t> (w * h * samples);
        out.iz.reset (new float[total]);
        out.id.reset (new int[total]);
        parallel (h, threads, 32, [&] (int y0, int y1) {
            std::fill (out.iz.get() + out.index (0, y0), out.iz.get() + out.index (0, y1), 0.0f);
            std::fill (out.id.get() + out.index (0, y0), out.id.get() + out.index (0, y1), -1);
            for (const auto& t : list)
            {
                if (t.bottom < static_cast<float> (y0) || t.top > static_cast<float> (y1))
                    continue;
                const int from = juce::jmax (y0, static_cast<int> (juce::jmax (0.0f, t.top))), to = juce::jmin (y1 - 1, static_cast<int> (juce::jmin (t.bottom, static_cast<float> (h))));
                for (int y = from; y <= to; ++y)
                    for (int k = 0; k < samples; ++k)
                    {
                        const float ox = samples == 1 ? 0.5f : sampleX[k], sy = static_cast<float> (y) + (samples == 1 ? 0.5f : sampleY[k]);
                        float a, b;
                        if (! span (t, sy, a, b))
                            continue;
                        const int xa = firstPixel (a, ox), xb = lastPixel (b, ox, w);
                        const float base = t.izy * sy + t.iz0 + t.izx * ox;
                        auto* depth = out.iz.get() + out.index (0, y, k);
                        auto* id = out.id.get() + out.index (0, y, k);
                        for (int x = xa; x <= xb; ++x)
                        {
                            const float z = base + t.izx * static_cast<float> (x), old = depth[x];
                            depth[x] = z > old ? z : old;
                            id[x] = z > old ? t.tri : id[x];
                        }
                    }
            }
        });
    }

    //==========================================================================
    // Mapa de sombra do sol (projeção paralela que envolve a sala).
    int shadowSize = 0;
    std::vector<float> shadow;
    V3 shadowX, shadowY, shadowZ, shadowO;
    float shadowScale = 1;

    V3 toShadow (V3 p) const { const auto d = p - shadowO; return { dot (d, shadowX), dot (d, shadowY), dot (d, shadowZ) }; }

    void makeShadow()
    {
        if (! s.sun)
            return;
        shadowSize = W * H < 60000 ? 256 : 1024;
        shadowZ = norm (s.sunDirection);
        Mesh::basis (shadowZ, shadowX, shadowY);
        const auto r = s.roomSize, centre = r * 0.5f;
        shadowO = centre;
        float reach = 0;
        for (int i = 0; i < 8; ++i)
        {
            const auto c = toShadow ({ (i & 1) != 0 ? r.x : 0.0f, (i & 2) != 0 ? r.y : 0.0f, (i & 4) != 0 ? r.z : 0.0f });
            reach = juce::jmax (reach, std::abs (c.x), std::abs (c.y));
        }
        reach *= 1.04f;
        shadowScale = static_cast<float> (shadowSize) / (2.0f * reach);
        shadowO = centre - (shadowX + shadowY) * reach;
        shadow.assign (static_cast<std::size_t> (shadowSize * shadowSize), 1.0e9f);
        std::vector<V3> pos (s.mesh.verts.size());
        for (std::size_t i = 0; i < pos.size(); ++i)
        {
            pos[i] = toShadow (s.mesh.verts[i].p);
            pos[i].x *= shadowScale;
            pos[i].y *= shadowScale;
        }
        parallel (shadowSize, threads, 128, [&] (int y0, int y1) {
            for (const auto& tri : s.mesh.tris)
            {
                if ((s.noShadow >> tri.mat & 1u) != 0)
                    continue;
                const V3 a = pos[static_cast<std::size_t> (tri.a)], b = pos[static_cast<std::size_t> (tri.b)], c = pos[static_cast<std::size_t> (tri.c)];
                const float top = juce::jmin (a.y, b.y, c.y), bottom = juce::jmax (a.y, b.y, c.y);
                const float det = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
                if (bottom < static_cast<float> (y0) || top > static_cast<float> (y1) || std::abs (det) < 1.0e-9f)
                    continue;
                Setup t;
                t.n = 3;
                t.x[0] = a.x; t.x[1] = b.x; t.x[2] = c.x;
                t.y[0] = a.y; t.y[1] = b.y; t.y[2] = c.y;
                const float zx = ((b.z - a.z) * (c.y - a.y) - (c.z - a.z) * (b.y - a.y)) / det, zy = ((c.z - a.z) * (b.x - a.x) - (b.z - a.z) * (c.x - a.x)) / det;
                for (int y = juce::jmax (y0, static_cast<int> (juce::jmax (0.0f, top))); y < y1 && static_cast<float> (y) < bottom; ++y)
                {
                    float x0, x1;
                    if (! span (t, static_cast<float> (y) + 0.5f, x0, x1))
                        continue;
                    const int xa = firstPixel (x0, 0.5f), xb = lastPixel (x1, 0.5f, shadowSize);
                    auto* row = shadow.data() + y * shadowSize;
                    for (int x = xa; x <= xb; ++x)
                        row[x] = juce::jmin (row[x], a.z + zx * (static_cast<float> (x) + 0.5f - a.x) + zy * (static_cast<float> (y) + 0.5f - a.y));
                }
            }
        });
    }

    float shadowAt (int x, int y, float z) const
    {
        if (x < 0 || y < 0 || x >= shadowSize || y >= shadowSize)
            return 1.0f;
        return shadow[static_cast<std::size_t> (y * shadowSize + x)] > z ? 1.0f : 0.0f;
    }

    // Sombra suave: 4x4 pontos com peso de 3x3 interpolado.
    float sunlight (V3 p, float bias) const
    {
        const auto q = toShadow (p);
        const float x = q.x * shadowScale - 0.5f, y = q.y * shadowScale - 0.5f, z = q.z - bias;
        const int ix = floorInt (x), iy = floorInt (y);
        const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
        const float wx[4] { 1.0f - fx, 1.0f, 1.0f, fx }, wy[4] { 1.0f - fy, 1.0f, 1.0f, fy };
        float sum = 0;
        for (int j = 0; j < 4; ++j)
            for (int i = 0; i < 4; ++i)
                sum += wx[i] * wy[j] * shadowAt (ix - 1 + i, iy - 1 + j, z);
        return sum * (1.0f / 9.0f);
    }

    //==========================================================================
    Buffer floorSharp, floorSoft, mirrorView;

    static V3 sample (const Buffer& b, float x, float y)
    {
        x = juce::jlimit (0.0f, static_cast<float> (b.w) - 1.001f, x);
        y = juce::jlimit (0.0f, static_cast<float> (b.h) - 1.001f, y);
        const int ix = static_cast<int> (x), iy = static_cast<int> (y);
        const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
        return mix (mix (b.at (ix, iy), b.at (ix + 1, iy), fx), mix (b.at (ix, iy + 1), b.at (ix + 1, iy + 1), fx), fy);
    }

    // Cor de um triângulo no pixel (x, y) da câmera c. Com reflections, x e y são da tela principal.
    V3 shade (const Camera& c, int id, float x, float y, float contact, bool reflections) const
    {
        const auto ray = c.ray (x, y);
        if (id < 0)
            return s.background ? s.background (norm (ray)) * (reflections ? 1.0f : s.mirrorSky) : s.fog;
        const auto& t = triangle (id);
        const auto &a = corner (t.a), &b = corner (t.b), &d = corner (t.c);
        const auto e1 = b.p - a.p, e2 = d.p - a.p, plane = cross (e1, e2);
        const float k = dot (plane, a.p - c.eye), den = dot (plane, ray);
        Fragment f;
        f.pos = c.eye + ray * juce::jlimit (0.05f, 500.0f, k / (std::abs (den) > 1.0e-12f ? den : 1.0e-12f));
        const auto rel = f.pos - a.p;
        const float inv = 1.0f / dot (plane, plane), bu = sat (dot (cross (rel, e2), plane) * inv), bv = sat (dot (cross (e1, rel), plane) * inv);
        f.normal = norm (a.n + (b.n - a.n) * bu + (d.n - a.n) * bv);
        f.u = a.u + (b.u - a.u) * bu + (d.u - a.u) * bv;
        f.v = a.v + (b.v - a.v) * bu + (d.v - a.v) * bv;
        f.seed = t.seed;
        f.mat = t.mat;
        // Pontos vizinhos na mesma superfície, para alisar texturas finas ao longe.
        const auto next = [&] (V3 aside) {
            const float q = dot (plane, ray + aside);
            return c.eye + (ray + aside) * juce::jlimit (0.05f, 800.0f, k / (q * den > 0 && std::abs (q) > 1.0e-9f ? q : den * 0.2f + 1.0e-12f)) - f.pos;
        };
        f.dx = next (c.du);
        f.dy = next (c.dv);
        const auto toEye = c.eye - f.pos;
        f.distance = render::length (toEye);
        f.view = toEye * (1.0f / f.distance);
        auto flat = norm (plane);
        if (dot (flat, f.view) < 0)
            flat = -flat;
        if (dot (f.normal, flat) < 0)
            f.normal = -f.normal;

        Surface m;
        m.normal = f.normal;
        s.paint (f, m);

        // Cantos da sala recebem menos luz.
        const auto& n = m.normal;
        const float unit = 2.0f / juce::jlimit (1.5f, 6.0f, s.roomSize.z);
        const auto nook = [&] (float gap, float facing) { const float q = juce::jmax (0.0f, gap) * unit * 1.6f; return 1.0f - 0.42f * (1.0f - sat (facing)) / (1.0f + q * q); };
        const float ambient = contact * nook (f.pos.x, n.x) * nook (s.roomSize.x - f.pos.x, -n.x) * nook (f.pos.z, n.z) * nook (s.roomSize.z - f.pos.z, -n.z) * nook (f.pos.y, n.y);

        V3 light = mix (s.groundLight, s.skyLight, 0.5f + 0.5f * n.z) * ambient, shine;
        const float power = 4.0f + 220.0f * m.gloss * m.gloss;
        const auto add = [&] (V3 toLight, V3 colour) {
            const float nl = dot (n, toLight);
            light += colour * (juce::jmax (0.0f, nl) + m.through * juce::jmax (0.0f, -nl));
            if (m.specular > 0.06f && nl > 0.0f)
            {
                const float q = 1.0f - juce::jmax (0.0f, dot (n, norm (toLight + f.view)));
                shine += colour * (m.specular * (0.1f + 0.02f * power) * nl * fade (q * power));
            }
        };
        const float touch = 0.35f + 0.65f * contact;
        for (const auto& l : s.lights)
        {
            const auto to = l.at - f.pos;
            const float d2 = dot (to, to), r2 = l.radius * l.radius;
            if (d2 > r2)
                continue;
            const float edge = 1.0f - d2 / r2, amount = touch * edge * edge / (0.12f + d2);
            if (amount * (l.colour.x + l.colour.y + l.colour.z) > 0.006f) // o resto não se vê
                add (to * (1.0f / std::sqrt (d2 + 1.0e-6f)), l.colour * amount);
        }
        if (s.sun)
        {
            const float facing = std::abs (dot (f.normal, shadowZ));
            const float seen = sunlight (f.pos + f.normal * (0.6f / shadowScale), (1.2f + 2.0f * (1.0f - facing)) / shadowScale);
            if (seen > 0.0f)
                add (-shadowZ, s.sunColour * seen);
        }
        auto colour = m.albedo * light + shine + m.emission;

        if (reflections && (m.mirror > 0.0f || f.mat == s.mirrorMat))
        {
            if (f.mat == s.mirrorMat)
                colour += sample (mirrorView, x * 0.5f + m.ripple * n.y, y * 0.5f + m.ripple * n.z) * m.mirror;
            else if (s.floorMirror && f.normal.z > 0.5f)
            {
                const float grazing = 1.0f - sat (f.view.z), g2 = grazing * grazing;
                const float sx = x * 0.5f + m.ripple * n.x * static_cast<float> (W) * 0.5f, sy = y * 0.5f + m.ripple * n.y * static_cast<float> (H) * 0.5f;
                auto image = sample (floorSharp, sx, sy);
                if (m.blur > 0.0f)
                    image = mix (image, sample (floorSoft, sx * 0.5f - 0.25f, sy * 0.5f - 0.25f), sat (m.blur));
                colour = mix (colour, image, sat (m.mirror * (0.25f + 0.75f * g2 * g2)));
            }
        }
        if (s.fogDensity > 0.0f)
            colour = mix (s.fog, colour, fade (s.fogDensity * f.distance / (1.0f + juce::jmax (0.0f, f.pos.z) / s.fogTop)));
        return colour;
    }

    // Média móvel nos dois sentidos, repetida.
    void soften (Buffer& b, int radius, int passes) const
    {
        Buffer tmp (b.w, b.h);
        const float k = 1.0f / static_cast<float> (2 * radius + 1);
        for (int p = 0; p < passes; ++p)
        {
            parallel (b.h, threads, 32, [&] (int y0, int y1) {
                for (int y = y0; y < y1; ++y)
                {
                    V3 sum;
                    for (int x = -radius; x <= radius; ++x)
                        sum += b.at (juce::jlimit (0, b.w - 1, x), y);
                    for (int x = 0; x < b.w; ++x)
                    {
                        tmp.at (x, y) = sum * k;
                        sum += b.at (juce::jmin (b.w - 1, x + radius + 1), y) - b.at (juce::jmax (0, x - radius), y);
                    }
                }
            });
            parallel (b.w, threads, 64, [&] (int x0, int x1) {
                std::vector<V3> sum (static_cast<std::size_t> (x1 - x0));
                for (int y = -radius; y <= radius; ++y)
                    for (int x = x0; x < x1; ++x)
                        sum[static_cast<std::size_t> (x - x0)] += tmp.at (x, juce::jlimit (0, b.h - 1, y));
                for (int y = 0; y < b.h; ++y)
                    for (int x = x0; x < x1; ++x)
                    {
                        auto& q = sum[static_cast<std::size_t> (x - x0)];
                        b.at (x, y) = q * k;
                        q += tmp.at (x, juce::jmin (b.h - 1, y + radius + 1)) - tmp.at (x, juce::jmax (0, y - radius));
                    }
            });
        }
    }

    Buffer half (const Buffer& b) const
    {
        Buffer out (juce::jmax (2, b.w / 2), juce::jmax (2, b.h / 2));
        parallel (out.h, threads, 32, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < out.w; ++x)
                {
                    const int a = juce::jmin (b.w - 1, 2 * x), c = juce::jmin (b.w - 1, a + 1), d = juce::jmin (b.h - 1, 2 * y), e = juce::jmin (b.h - 1, d + 1);
                    out.at (x, y) = (b.at (a, d) + b.at (c, d) + b.at (a, e) + b.at (c, e)) * 0.25f;
                }
        });
        return out;
    }

    // Imagem refletida num plano, com metade do tamanho; só onde alguma superfície vai usá-la.
    Buffer reflect (V3 at, V3 n, std::uint64_t skip, const Visibility& main, bool floor) const
    {
        const auto c = cam.mirrored (at, n, 0.5);
        const int w = juce::jmax (2, W / 2), h = juce::jmax (2, H / 2);
        Visibility vis;
        rasterise (setup (c, w, h, skip, true, at, n), vis, w, h, 1);
        Buffer out (w, h);
        parallel (h, threads, 16, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < w; ++x)
                {
                    bool wanted = false;
                    for (int j = -8; j <= 8 && ! wanted; j += 8)
                    {
                        const int id = main.id[main.index (juce::jmin (W - 1, 2 * x), juce::jlimit (0, H - 1, 2 * y + j))];
                        wanted = id >= 0 && (floor ? corner (triangle (id).a).p.z < 0.3f : triangle (id).mat == s.mirrorMat);
                    }
                    if (wanted)
                        out.at (x, y) = shade (c, vis.id[vis.index (x, y)], static_cast<float> (x) + 0.5f, static_cast<float> (y) + 0.5f, 0.8f, false);
                }
        });
        return out;
    }

    // Oclusão no espaço da tela, em meia resolução: sombra de contato de tudo com tudo.
    std::vector<float> occlusion (const Visibility& vis, int w, int h) const
    {
        std::vector<float> raw (static_cast<std::size_t> (w * h)), out (raw.size());
        const auto point = [&] (int x, int y) {
            const float iz = vis.iz[vis.index (juce::jmin (W - 1, 2 * x), juce::jmin (H - 1, 2 * y))];
            return cam.eye + cam.ray (2.0f * static_cast<float> (x) + 0.5f, 2.0f * static_cast<float> (y) + 0.5f) * (iz > 0 ? 1.0f / iz : 1.0e4f);
        };
        const float focal = 1.0f / render::length (cam.du);
        float turnX[16][8], turnY[16][8];
        for (int t = 0; t < 16; ++t)
            for (int i = 0; i < 8; ++i)
            {
                const float r = std::sqrt ((static_cast<float> (i) + 0.5f) / 8.0f), a = 6.2831853f * hash (t, 0, 5) + 2.399963f * static_cast<float> (i);
                turnX[t][i] = r * std::cos (a);
                turnY[t][i] = r * std::sin (a);
            }
        parallel (h, threads, 16, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < w; ++x)
                {
                    auto& result = raw[static_cast<std::size_t> (y * w + x)];
                    result = 1.0f;
                    const auto at = vis.index (juce::jmin (W - 1, 2 * x), juce::jmin (H - 1, 2 * y));
                    const int id = vis.id[at];
                    if (id < 0)
                        continue;
                    const auto& t = triangle (id);
                    const auto p0 = corner (t.a).p;
                    auto n = norm (cross (corner (t.b).p - p0, corner (t.c).p - p0));
                    const auto p = point (x, y);
                    if (dot (n, cam.eye - p) < 0)
                        n = -n;
                    const float pixels = juce::jlimit (3.0f, 0.08f * static_cast<float> (W), 0.5f * s.occlusion * focal * vis.iz[at]);
                    const int turn = (y & 3) * 4 + (x & 3);
                    float sum = 0;
                    for (int i = 0; i < 8; ++i)
                    {
                        const int qx = x + static_cast<int> (pixels * turnX[turn][i]), qy = y + static_cast<int> (pixels * turnY[turn][i]);
                        if (qx < 0 || qy < 0 || qx >= w || qy >= h)
                            continue;
                        const auto d = point (qx, qy) - p;
                        const float d2 = dot (d, d);
                        sum += sat (dot (n, d) / std::sqrt (d2 + 1.0e-6f) - 0.08f) * sat (1.4f - d2 / (s.occlusion * s.occlusion));
                    }
                    result = sat (1.0f - sum * 0.24f);
                }
        });
        parallel (h, threads, 32, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < w; ++x)
                {
                    float sum = 0;
                    for (int j = -2; j < 2; ++j)
                        for (int i = -2; i < 2; ++i)
                            sum += raw[static_cast<std::size_t> (juce::jlimit (0, h - 1, y + j) * w + juce::jlimit (0, w - 1, x + i))];
                    out[static_cast<std::size_t> (y * w + x)] = sum * (1.0f / 16.0f);
                }
        });
        return out;
    }

    // Luz que a névoa espalha: halo de cada lâmpada (integral exata) e feixes do sol.
    Buffer haze (const Visibility& vis) const
    {
        constexpr int q = 4;
        Buffer out (juce::jmax (2, juce::jmax (2, W / 2) / 2), juce::jmax (2, juce::jmax (2, H / 2) / 2));
        parallel (out.h, threads, 8, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < out.w; ++x)
                {
                    const int sx = juce::jmin (W - 1, x * q + q / 2), sy = juce::jmin (H - 1, y * q + q / 2);
                    const float iz = vis.iz[vis.index (sx, sy)];
                    const auto ray = cam.ray (static_cast<float> (sx), static_cast<float> (sy));
                    const float unit = render::length (ray), reach = juce::jmin (90.0f, iz > 0 ? unit / iz : 1.0e4f);
                    const auto dir = ray * (1.0f / unit);
                    V3 sum;
                    for (const auto& l : s.lights)
                    {
                        if (l.halo <= 0.0f)
                            continue;
                        const auto to = l.at - cam.eye;
                        const float along = dot (to, dir), miss = std::sqrt (juce::jmax (0.0f, dot (to, to) - along * along) + 0.01f);
                        sum += l.colour * (l.halo * juce::jmax (0.0f, atanFast ((reach - along) / miss) + atanFast (along / miss)) / miss);
                    }
                    if (s.sun && s.sunHaze > 0.0f)
                    {
                        constexpr int steps = 20;
                        const float range = juce::jmin (reach, 1.6f * render::length (s.roomSize)), advance = range / steps;
                        float t = advance * hash (x & 3, y & 3, 9), lit = 0;
                        for (int i = 0; i < steps; ++i, t += advance)
                        {
                            const auto p = toShadow (cam.eye + dir * t);
                            const int mx = static_cast<int> (p.x * shadowScale), my = static_cast<int> (p.y * shadowScale);
                            if (mx >= 0 && my >= 0 && mx < shadowSize && my < shadowSize)
                                lit += shadow[static_cast<std::size_t> (my * shadowSize + mx)] > p.z + 0.02f * s.roomSize.z ? 1.0f : 0.0f;
                        }
                        sum += s.sunColour * (s.sunHaze * lit * advance);
                    }
                    out.at (x, y) = sum;
                }
        });
        soften (out, 1, 2);
        return out;
    }

    // Triângulos vizinhos da mesma malha lisa: uma cor só basta.
    bool same (int a, int b) const
    {
        if (a == b)
            return true;
        if (a < 0 || b < 0)
            return false;
        const auto &t0 = triangle (a), &t1 = triangle (b);
        if (t0.mat != t1.mat || ! juce::exactlyEqual (t0.seed, t1.seed))
            return false;
        const auto &p = corner (t0.a), &q = corner (t1.a);
        return dot (p.n, q.n) > 0.94f && std::abs (dot (p.p - q.p, p.n)) < 0.05f;
    }

    juce::Image render()
    {
        makeShadow();
        Visibility vis;
        rasterise (setup (cam, W, H, 0, false, {}, {}), vis, W, H, 4);
        if (s.floorMirror)
        {
            floorSharp = reflect ({ 0, 0, 0 }, { 0, 0, 1 }, s.notInFloor, vis, true);
            soften (floorSharp, 1, 1); // meia resolução sem suavização: tira o serrilhado
            floorSoft = half (floorSharp);
            soften (floorSoft, juce::jmax (1, W / 220), 2);
        }
        if (s.mirrorMat >= 0)
            mirrorView = reflect (s.mirrorAt, s.mirrorNormal, std::uint64_t { 1 } << s.mirrorMat, vis, false);
        const int aw = juce::jmax (2, W / 2), ah = juce::jmax (2, H / 2);
        const auto contact = occlusion (vis, aw, ah);
        const auto contactAt = [&] (int x, int y) {
            const float fx = juce::jmin (0.5f * static_cast<float> (x), static_cast<float> (aw) - 1.01f), fy = juce::jmin (0.5f * static_cast<float> (y), static_cast<float> (ah) - 1.01f);
            const int ix = static_cast<int> (fx), iy = static_cast<int> (fy);
            const auto* p = contact.data() + iy * aw + ix;
            return mix (mix (p[0], p[1], fx - static_cast<float> (ix)), mix (p[aw], p[aw + 1], fx - static_cast<float> (ix)), fy - static_cast<float> (iy));
        };
        Buffer colour (W, H);
        // Dentro de uma superfície lisa, metade dos pixels (em xadrez) sai da média dos vizinhos.
        const auto uniform = [&] (int x, int y) {
            const int* id = vis.id.get() + vis.index (x, y);
            return id[0] == id[W] && id[0] == id[2 * W] && id[0] == id[3 * W];
        };
        const auto skipped = [&] (int x, int y) {
            if (((x + y) & 1) == 0 || x < 1 || y < 1 || x >= W - 1 || y >= H - 1 || threads == 1 || ! uniform (x, y))
                return false;
            const int id = vis.id[vis.index (x, y)];
            return same (id, vis.id[vis.index (x - 1, y)]) && same (id, vis.id[vis.index (x + 1, y)]) && same (id, vis.id[vis.index (x, y - 1)]) && same (id, vis.id[vis.index (x, y + 1)]);
        };
        parallel (H, threads, 8, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 0; x < W; ++x)
                {
                    if (skipped (x, y))
                        continue;
                    const float ao = contactAt (x, y);
                    const auto at = [&] (int tri) { return shade (cam, tri, static_cast<float> (x) + 0.5f, static_cast<float> (y) + 0.5f, ao, true); };
                    const int* id = vis.id.get() + vis.index (x, y);
                    if (uniform (x, y))
                    {
                        colour.at (x, y) = at (id[0]);
                        continue;
                    }
                    // Borda: cada superfície diferente conta pela parte do pixel que cobre.
                    int unique[4], count[4], n = 0;
                    for (int k = 0; k < 4; ++k)
                    {
                        int j = 0;
                        while (j < n && ! same (unique[j], id[k * W]))
                            ++j;
                        if (j == n)
                        {
                            unique[n] = id[k * W];
                            count[n++] = 0;
                        }
                        ++count[j];
                    }
                    // O peso cai com o brilho, senão a borda de uma lâmpada serrilha.
                    V3 sum;
                    float total = 0;
                    for (int j = 0; j < n; ++j)
                    {
                        const auto c = at (unique[j]);
                        const float weight = static_cast<float> (count[j]) / (1.0f + 1.5f * s.exposure * juce::jmax (c.x, c.y, c.z));
                        sum += c * weight;
                        total += weight;
                    }
                    colour.at (x, y) = sum * (1.0f / total);
                }
        });
        parallel (H, threads, 16, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
                for (int x = 1 + (y & 1); x < W - 1; x += 2)
                    if (skipped (x, y))
                    {
                        // Segue a direção em que a cor muda menos: linhas finas continuam nítidas.
                        const auto &l = colour.at (x - 1, y), &e = colour.at (x + 1, y), &u = colour.at (x, y - 1), &d = colour.at (x, y + 1);
                        const float across = std::abs (l.y - e.y) + 0.02f, down = std::abs (u.y - d.y) + 0.02f;
                        colour.at (x, y) = mix (l + e, u + d, across / (across + down)) * 0.5f;
                    }
        });
        const auto air = haze (vis);
        auto image = finish (colour, air);
        return image;
    }

    // Soma névoa e brilho, aplica a curva de filme e escreve a imagem.
    juce::Image finish (const Buffer& colour, const Buffer& fogLight) const
    {
        auto small = half (half (colour));
        for (std::size_t i = 0; i < small.data.size(); ++i)
            small.data[i] += fogLight.data[i];
        for (auto& c : small.data)
        {
            const float level = juce::jmax (c.x, c.y, c.z) * s.exposure + 1.0e-4f;
            c = c * (sat ((level - 0.55f) / level) * juce::jmin (1.0f, 5.0f / level));
        }
        auto wide = half (small);
        soften (small, juce::jmax (1, W / 320), 2);
        soften (wide, juce::jmax (1, W / 90), 2);
        // Tudo o que é macio se soma em um quarto do tamanho.
        for (int y = 0; y < small.h; ++y)
            for (int x = 0; x < small.w; ++x)
                small.at (x, y) = fogLight.at (x, y) + (small.at (x, y) * 0.6f + sample (wide, 0.5f * static_cast<float> (x) - 0.25f, 0.5f * static_cast<float> (y) - 0.25f)) * s.bloom;

        // Curva de filme já com a gama da tela, em tabela sobre x / (1 + x).
        static const auto curve = [] {
            std::vector<float> t (2050);
            for (std::size_t i = 0; i < t.size(); ++i)
            {
                const float q = juce::jmin (0.9999f, static_cast<float> (i) / 2048.0f), x = q / (1.0f - q);
                t[i] = 255.0f * std::pow (sat (x * (2.51f * x + 0.03f) / (x * (2.43f * x + 0.59f) + 0.14f)), 1.0f / 2.2f);
            }
            return t;
        }();
        juce::Image image (juce::Image::ARGB, W, H, false, juce::SoftwareImageType());
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
        const float cx = 0.5f * static_cast<float> (W), cy = 0.46f * static_cast<float> (H), unit = 1.0f / (cx * cx + cy * cy);
        parallel (H, threads, 16, [&] (int y0, int y1) {
            for (int y = y0; y < y1; ++y)
            {
                auto* line = reinterpret_cast<juce::PixelARGB*> (pixels.getLinePointer (y));
                const float py = static_cast<float> (y) + 0.5f;
                for (int x = 0; x < W; ++x)
                {
                    const float px = static_cast<float> (x) + 0.5f;
                    auto c = colour.at (x, y) + sample (small, px * 0.25f - 0.5f, py * 0.25f - 0.5f);
                    const float dx = px - cx, dy = py - cy, edge = (dx * dx + dy * dy) * unit;
                    c = c * (s.exposure * (1.0f - s.vignette * edge * (0.55f + 0.45f * edge))) + s.shadows;
                    const float grain = (hash (x, y, 3) - 0.5f) * 1.6f; // contra faixas nos degradês
                    const auto tone = [&] (float v) {
                        const float q = juce::jmax (0.0f, v), k = q / (1.0f + q) * 2048.0f;
                        const int i = static_cast<int> (k);
                        const float t = mix (curve[static_cast<std::size_t> (i)], curve[static_cast<std::size_t> (i + 1)], k - static_cast<float> (i));
                        const float u = t * (1.0f / 255.0f);
                        return static_cast<juce::uint8> (juce::jlimit (0.0f, 255.0f, t + s.contrast * 255.0f * (u * u * (3.0f - 2.0f * u) - u) + grain + 0.5f));
                    };
                    line[x].setARGB (255, tone (c.x), tone (c.y), tone (c.z));
                }
            }
        });
        return image;
    }
};
} // namespace render
} // namespace sala
