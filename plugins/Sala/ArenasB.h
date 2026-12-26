#pragma once

// Sete cenários da Sala: banheiro, túnel, caverna, piscina vazia, lago congelado, galpão e estufa.
// Cada um monta uma malha em metros a partir das medidas da sala; ArenaRender.h pinta.
// O que se move (vapor, gotas, aurora, poeira) fica em live...(), só com pontos de luz macios.

#include "Arena.h"
#include "ArenaRender.h"

#include <mutex>

namespace sala
{
namespace arenab
{
using namespace render;

constexpr float beyond = 6.0f; // paredes e piso passam do fundo da sala, por trás da câmera

constexpr std::uint64_t bit (int mat) { return std::uint64_t { 1 } << mat; }

struct Dims
{
    float W, L, H, end;
    explicit Dims (const Params& p) : W (p.width), L (p.length), H (p.height), end (p.length + beyond) {}
    // Escala dos adereços: cresce menos que a sala, para um banheiro enorme não virar casa de boneca.
    float prop (float w, float l, float h) const
    {
        const float k = juce::jmin (W / w, L / l, H / h);
        return k < 1.0f ? juce::jmax (0.45f, k) : juce::jmin (4.5f, std::pow (k, 0.7f));
    }
};

// Texto ou desenho em preto e branco para pintar sobre uma superfície (u, v em 0..1, v para baixo).
class Stencil
{
public:
    Stencil (int width, int height, const std::function<void (juce::Graphics&)>& paint) : w (width), h (height), data (static_cast<std::size_t> (width * height))
    {
        juce::Image image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            g.setColour (juce::Colours::white);
            paint (g);
        }
        const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                data[static_cast<std::size_t> (y * w + x)] = pixels.getPixelColour (x, y).getFloatAlpha();
    }
    float operator() (float u, float v) const
    {
        const float x = u * static_cast<float> (w) - 0.5f, y = v * static_cast<float> (h) - 0.5f;
        const int ix = floorInt (x), iy = floorInt (y);
        const float fx = x - static_cast<float> (ix), fy = y - static_cast<float> (iy);
        return mix (mix (at (ix, iy), at (ix + 1, iy), fx), mix (at (ix, iy + 1), at (ix + 1, iy + 1), fx), fy);
    }

private:
    int w, h;
    std::vector<float> data;
    float at (int x, int y) const { return x < 0 || y < 0 || x >= w || y >= h ? 0.0f : data[static_cast<std::size_t> (y * w + x)]; }
};

inline juce::Font stencilFont (float height) { return juce::Font (juce::FontOptions (height, juce::Font::bold)); }

//==============================================================================
// Quanto de uma linha repetida (largura, período) cabe num pixel de tamanho fw: nunca serrilha.
inline float lines (float x, float period, float width, float fw)
{
    const float t = x / period, d = std::abs (t - static_cast<float> (floorInt (t + 0.5f))) * period;
    const float sharp = sat ((0.5f * (width + fw) - d) / fw) * juce::jmin (1.0f, width / fw);
    return mix (sharp, width / period, sat (2.0f * fw / period - 0.6f));
}

// O jeito de cada cenário mostrar os nove materiais.
struct Look
{
    V3 tileA = rgb (0xd6e6e2), tileB = rgb (0xc2d8d4), grout = rgb (0x8fa3a0);
    float tile = 0.2f;        // lado do azulejo, em metros
    bool checker = false;
    V3 tint { 1, 1, 1 };
    float pane = 1.2f;        // vidraça
    V3 frame = rgb (0x55606a);
    const std::function<V3 (V3)>* outside = nullptr; // o que se vê pelo vidro
    float brick = 1.0f, plank = 0.16f;
};

inline void cover (int material, const Fragment& f, Surface& m, const Look& k)
{
    const auto& noise = NoiseMap::get();
    const auto n = f.normal;
    V3 ua { 1, 0, 0 }, va { 0, 0, 1 };
    const bool level = std::abs (n.z) > 0.7f;
    if (level)
        va = { 0, 1, 0 };
    else if (std::abs (n.x) > std::abs (n.y))
        ua = { 0, 1, 0 };
    const float u = dot (f.pos, ua), v = dot (f.pos, va), fu = f.cover (ua), fv = f.cover (va), fw = juce::jmax (fu, fv);
    const auto bump = [&] (float du, float dv) { m.normal = norm (m.normal - ua * du - va * dv); };
    const auto near = [&] (float cell) { return sat (1.3f - fw / cell); };

    switch (material)
    {
        case concrete:
        {
            const auto a = noise (u * 0.05f, v * 0.05f), b = noise (u * 0.31f + 0.3f, v * 0.31f), c = noise (u * 1.7f, v * 1.7f);
            m.albedo = mix (rgb (0x6c6f6e), rgb (0xa09f98), a.h) * (0.75f + 0.5f * mix (0.5f, b.h, near (0.5f)));
            if (! level) // escorridos
                m.albedo = m.albedo * (1.0f - 0.35f * sat (noise.h (u * 0.45f, v * 0.03f) * 1.9f - 1.0f));
            const float seam = level ? juce::jmax (lines (u, 3.0f, 0.014f, fu), lines (v, 3.0f, 0.014f, fv)) : juce::jmax (lines (u, 2.4f, 0.016f, fu), lines (v, 1.2f, 0.012f, fv));
            const float crack = near (0.12f) * sat (1.0f - std::abs (b.h - 0.52f) / (0.008f + 1.2f * fw)) * step (0.55f, 0.75f, a.h);
            m.albedo = m.albedo * ((1.0f - 0.55f * seam) * (1.0f - 0.5f * crack) * (0.9f + 0.2f * mix (0.5f, c.h, near (0.08f))));
            bump ((b.dx * near (0.4f) + c.dx * near (0.08f)) * 0.10f, (b.dy * near (0.4f) + c.dy * near (0.08f)) * 0.10f);
            m.gloss = 0.25f;
            m.specular = level ? 0.35f : 0.12f;
            break;
        }
        case brick:
        {
            const float bh = 0.085f * k.brick, bw = 0.26f * k.brick, row = v / bh;
            const int j = floorInt (row);
            const float across = u / bw + ((j & 1) != 0 ? 0.5f : 0.0f);
            const int i = floorInt (across);
            const float x = (across - static_cast<float> (i)) * bw, y = (row - static_cast<float> (j)) * bh, joint = 0.012f * k.brick;
            const float mortar = juce::jmax (lines (x, bw, joint, fu), lines (y, bh, joint, fv)), detail = near (bh * 1.5f);
            const float r = hash (i, j, 1), age = noise.h (u * 0.08f, v * 0.08f);
            const auto tone = mix (mix (rgb (0x7d3a2a), rgb (0xb2613f), r), rgb (0x5a2f28), r > 0.86f ? 0.8f : 0.0f);
            const auto c = noise (u * 1.3f, v * 1.3f);
            m.albedo = mix (mix (rgb (0x8f4c37), tone, detail) * (0.8f + 0.4f * c.h), rgb (0x9a8c7c) * 0.75f, mortar) * (0.65f + 0.7f * age);
            const float ex = sat (juce::jmin (x, bw - x) / (joint * 1.6f)), ey = sat (juce::jmin (y, bh - y) / (joint * 1.6f));
            bump (detail * ((x < bw * 0.5f ? 0.7f : -0.7f) * (1.0f - ex) + c.dx * 0.12f + (r - 0.5f) * 0.12f), detail * ((y < bh * 0.5f ? 0.7f : -0.7f) * (1.0f - ey) + c.dy * 0.12f));
            m.gloss = 0.2f;
            m.specular = 0.15f;
            break;
        }
        case wood:
        {
            // Tábuas em pé nas paredes, ao longo da sala no piso e no teto.
            const float w = k.plank, t = u / w, piece = 15.0f * w;
            const int i = floorInt (t);
            const float along = v + hash (i, 7) * piece;
            const int j = floorInt (along / piece);
            const float r = hash (i, j, 3), gap = juce::jmax (lines (u, w, 0.05f * w, fu), lines (along, piece, 0.05f * w, fv));
            const auto g = noise (u * 1.9f + r * 5.0f, v * 0.13f + r), fine = noise (u * 6.0f + r, v * 0.4f);
            const float ring = 0.5f + 0.5f * std::sin (g.h * 26.0f);
            m.albedo = mix (rgb (0x6b4426), rgb (0xb98350), 0.25f + 0.5f * r + 0.25f * mix (0.5f, ring, near (0.05f))) * ((0.8f + 0.4f * mix (0.5f, fine.h, near (0.03f))) * (1.0f - 0.8f * gap));
            bump ((g.dx * 0.05f - (fract (t) - 0.5f) * 0.14f) * near (w), 0);
            m.gloss = 0.5f;
            m.specular = 0.25f;
            break;
        }
        case glass:
        {
            const float bar = juce::jmax (lines (u, k.pane, 0.04f * k.pane, fu), lines (v, k.pane, 0.04f * k.pane, fv));
            const int i = floorInt (u / k.pane + 0.5f), j = floorInt (v / k.pane + 0.5f);
            const auto a = noise (u * 0.12f, v * 0.12f);
            const float r = hash (i, j, 2), rim = 1.0f - sat (dot (f.normal, f.view)), dust = 0.25f + 0.75f * a.h;
            bump ((r - 0.5f) * 0.07f + a.dx * 0.015f, (hash (j, i, 4) - 0.5f) * 0.07f + a.dy * 0.015f);
            const auto seen = k.outside != nullptr && n.z < 0.7f ? (*k.outside) (-f.view) * 0.8f : rgb (0x1d3a46) * (0.5f + r);
            m.albedo = mix (rgb (0x9fc4cc) * (0.16f * dust), k.frame, bar);
            m.emission = (seen * (0.9f - 0.45f * rim * rim) + rgb (0x8fc6d6) * (0.05f * dust)) * (1.0f - bar);
            m.gloss = 0.95f;
            m.specular = 0.7f;
            break;
        }
        case tile:
        {
            const float s = k.tile;
            const int i = floorInt (u / s), j = floorInt (v / s);
            const float x = fract (u / s) * s, y = fract (v / s) * s, joint = juce::jmax (0.005f, 0.035f * s), grout = juce::jmax (lines (x, s, joint, fu), lines (y, s, joint, fv));
            const float r = hash (i, j, 5), detail = near (s);
            const auto pair = k.checker ? (((i + j) & 1) != 0 ? k.tileA : k.tileB) : mix (k.tileA, k.tileB, r);
            const auto a = noise (u * 0.15f, v * 0.15f);
            m.albedo = mix (mix (mix (k.tileA, k.tileB, 0.5f), pair, k.checker ? sat (2.0f * detail) : detail) * (0.86f + 0.2f * r * detail), k.grout, grout) * (0.82f + 0.3f * a.h);
            const float ex = juce::jmin (x, s - x), ey = juce::jmin (y, s - y), edge = joint * 1.5f, lip = 0.5f * detail * sat (1.5f * edge / fw - 0.4f);
            bump (detail * ((r - 0.5f) * 0.05f + 0) + (x < s * 0.5f ? lip : -lip) * (1.0f - sat (ex / edge)), detail * ((hash (j, i, 6) - 0.5f) * 0.05f + 0) + (y < s * 0.5f ? lip : -lip) * (1.0f - sat (ey / edge)));
            m.gloss = 0.88f;
            m.specular = 0.75f * (1.0f - grout);
            break;
        }
        case plaster:
        {
            const auto a = noise (u * 0.06f, v * 0.06f), b = noise (u * 0.55f, v * 0.55f);
            m.albedo = mix (rgb (0xb9ab92), rgb (0xd8ccb4), a.h) * (0.86f + 0.28f * mix (0.5f, b.h, near (0.3f)));
            m.albedo = mix (m.albedo, rgb (0x8d7a66), 0.6f * step (0.80f, 0.84f, a.h + 0.10f * (b.h - 0.5f))); // reboco caído
            bump (b.dx * 0.07f * near (0.3f), b.dy * 0.07f * near (0.3f));
            m.gloss = 0.1f;
            m.specular = 0.05f;
            break;
        }
        case carpet:
        {
            const auto a = noise (u * 2.3f, v * 2.3f), b = noise (u * 0.2f, v * 0.2f);
            const float diamond = juce::jmax (lines (u + v, 1.1f, 0.07f, fu + fv), lines (u - v, 1.1f, 0.07f, fu + fv));
            m.albedo = mix (mix (rgb (0x4f2440), rgb (0x74365a), b.h), rgb (0xb98a52), 0.75f * diamond) * (0.6f + 0.8f * mix (0.5f, a.h, near (0.06f)));
            bump (a.dx * 0.3f * near (0.06f), a.dy * 0.3f * near (0.06f));
            m.gloss = 0.0f;
            m.specular = 0.0f;
            break;
        }
        case curtain:
        {
            const float wave = u * 17.0f + 2.5f * noise.h (u * 0.2f, v * 0.03f), flat = near (0.3f);
            const float fold = std::sin (wave) + 0.35f * std::sin (wave * 2.3f + 1.0f);
            m.albedo = mix (rgb (0x4c0d18), rgb (0xa52734), 0.5f + 0.37f * fold * flat);
            bump (1.1f * std::cos (wave) * flat, 0);
            m.gloss = 0.3f;
            m.specular = 0.12f;
            break;
        }
        default: // espuma acústica em cunhas
        {
            const float s = 0.3f;
            const bool turned = ((floorInt (u / (2.0f * s)) + floorInt (v / (2.0f * s))) & 1) != 0;
            const float t = fract ((turned ? v : u) / s * 3.0f), wedge = std::abs (t * 2.0f - 1.0f), slope = (t < 0.5f ? 1.0f : -1.0f) * near (0.12f);
            const float gap = juce::jmax (lines (u, 2.0f * s, 0.012f, fu), lines (v, 2.0f * s, 0.012f, fv));
            m.albedo = mix (rgb (0x23262d), rgb (0x5b6270), mix (0.5f, 1.0f - wedge, near (0.12f))) * (1.0f - 0.6f * gap);
            bump (turned ? 0.0f : slope, turned ? slope : 0.0f);
            m.gloss = 0.05f;
            m.specular = 0.03f;
            break;
        }
    }
    m.albedo = m.albedo * k.tint;
}

inline bool soft (int material) { return material == carpet || material == curtain || material == foam; }

// Poças: onde há água, alisa o relevo e reflete.
inline void puddle (const Fragment& f, Surface& m, float scale, float level, float amount = 1.0f)
{
    const auto& n = NoiseMap::get();
    const float h = n.h (f.pos.x * scale + 0.37f, f.pos.y * scale + 0.11f) + 0.06f * (n.h (f.pos.x * scale * 6.0f, f.pos.y * scale * 6.0f) - 0.5f);
    const float wet = step (level + 0.10f, level, h) * amount, water = step (level + 0.02f, level - 0.01f, h) * amount;
    m.albedo = m.albedo * (1.0f - 0.5f * wet);
    m.normal = norm (mix (m.normal, f.normal, water));
    m.gloss = mix (m.gloss, 0.9f, wet);
    m.specular = mix (m.specular, 0.8f, wet);
    m.mirror = juce::jmax (m.mirror, 0.35f * wet + 0.65f * water);
    m.blur = mix (0.9f, 0.18f, water);
}

inline void metal (Surface& m, V3 colour, float gloss = 0.7f)
{
    m.albedo = colour;
    m.gloss = gloss;
    m.specular = 0.9f;
    // Um céu falso refletido, para o metal não ficar chapado.
    m.emission = colour * (0.05f + 0.16f * sat (m.normal.z) + 0.10f * sat (1.0f - std::abs (m.normal.z) * 4.0f));
}

enum Base { mWalls, mFloor, mCeiling, mFirst };

// Piso, paredes dos lados e teto retos, até atrás da câmera.
inline void shell (Mesh& m, const Dims& d, bool floor, bool sides, bool ceiling)
{
    if (floor)
        m.quad ({ 0, 0, 0 }, { d.W, 0, 0 }, { d.W, d.end, 0 }, { 0, d.end, 0 }, mFloor);
    if (sides)
    {
        m.quad ({ 0, 0, 0 }, { 0, d.end, 0 }, { 0, d.end, d.H }, { 0, 0, d.H }, mWalls);
        m.quad ({ d.W, d.end, 0 }, { d.W, 0, 0 }, { d.W, 0, d.H }, { d.W, d.end, d.H }, mWalls);
    }
    if (ceiling)
        m.quad ({ 0, 0, d.H }, { 0, d.end, d.H }, { d.W, d.end, d.H }, { d.W, 0, d.H }, mCeiling);
    m.quad ({ 0, d.end, 0 }, { d.W, d.end, 0 }, { d.W, d.end, d.H }, { 0, d.end, d.H }, mWalls);
}

// Parede da frente (y = 0) com um vão retangular.
inline void frontWithOpening (Mesh& m, const Dims& d, float x0, float x1, float z0, float z1)
{
    const auto part = [&] (float a, float b, float c, float e) {
        if (b - a > 0.001f && e - c > 0.001f)
            m.quad ({ a, 0, c }, { b, 0, c }, { b, 0, e }, { a, 0, e }, mWalls);
    };
    part (0, x0, 0, d.H);
    part (x1, d.W, 0, d.H);
    part (x0, x1, 0, z0);
    part (x0, x1, z1, d.H);
}

inline Stage newStage (const Dims& d)
{
    Stage s;
    s.roomSize = { d.W, d.L, d.H };
    return s;
}

//==============================================================================
// Ajudantes do que se move.
struct Live
{
    juce::Graphics& g;
    const ArenaView& v;
    const juce::Graphics::ScopedSaveState keep;
    // Os pontos são tão macios que a ampliação simples não aparece, e custa a metade.
    Live (juce::Graphics& graphics, const ArenaView& view) : g (graphics), v (view), keep (graphics) { g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); }

    // Ponto macio já na cor pedida (guardado: pintar com máscara a cada quadro sai caro no JUCE).
    static juce::Image dot (juce::Colour colour)
    {
        static std::mutex lock;
        const std::lock_guard<std::mutex> guard (lock);
        static std::vector<std::pair<juce::uint32, juce::Image>> cache;
        const auto key = colour.withAlpha (1.0f).getARGB() & 0xfff8f8f8u;
        for (const auto& c : cache)
            if (c.first == key)
                return c.second;
        if (cache.size() > 48)
            cache.clear();
        juce::Image i (juce::Image::ARGB, 96, 96, true, juce::SoftwareImageType());
        for (int y = 0; y < 96; ++y)
            for (int x = 0; x < 96; ++x)
            {
                const float dx = (static_cast<float> (x) + 0.5f) / 48.0f - 1.0f, dy = (static_cast<float> (y) + 0.5f) / 48.0f - 1.0f;
                const float a = sat (1.0f - std::sqrt (dx * dx + dy * dy));
                i.setPixelAt (x, y, juce::Colour (key).withAlpha (a * a * (3.0f - 2.0f * a)));
            }
        cache.emplace_back (key, i);
        return cache.back().second;
    }

    void glow (juce::Point<float> c, float rx, float ry, juce::Colour colour, float alpha) const
    {
        const auto area = juce::Rectangle<float> (2.0f * rx, 2.0f * ry).withCentre (c);
        if (alpha < 0.004f || rx < 0.3f || ! area.intersects (v.bounds))
            return;
        g.setOpacity (juce::jmin (1.0f, alpha));
        g.drawImage (dot (colour), area);
    }

    // Halo em metros num ponto da sala, com teto de tamanho para não pesar.
    void glowAt (V3 p, float radius, juce::Colour colour, float alpha, float stretch = 1.0f) const
    {
        const Vec3 w { p.x, p.y, p.z };
        if (! v.inFront (w))
            return;
        const float r = juce::jmin (radius * v.pixelsPerMetre (w), 0.085f * v.bounds.getWidth());
        glow (v.project (w), r, r * stretch, colour, alpha);
    }

    void speck (V3 p, float size, juce::Colour colour, float alpha) const
    {
        const Vec3 w { p.x, p.y, p.z };
        if (alpha < 0.01f || ! v.inFront (w))
            return;
        const auto c = v.project (w);
        const float r = juce::jlimit (0.5f, 4.0f, size * v.pixelsPerMetre (w));
        if (! v.bounds.contains (c))
            return;
        if (r > 1.6f)
            return glow (c, 2.0f * r, 2.0f * r, colour, alpha);
        g.setColour (colour.withAlpha (juce::jmin (1.0f, 0.55f * alpha))); // miúdo demais para ter borda macia
        g.fillRect (juce::Rectangle<float> (1.7f * r, 1.7f * r).withCentre (c));
    }

    // Poeira flutuando num trecho da sala.
    void dust (V3 lo, V3 hi, int count, float size, juce::Colour colour, float alpha, V3 wind) const
    {
        const auto t = static_cast<float> (v.time);
        for (int i = 0; i < count; ++i)
        {
            const float a = hash (i, 1), b = hash (i, 2), c = hash (i, 3), q = hash (i, 4);
            const V3 k { fract (a + t * wind.x + 0.02f * std::sin (t * (0.3f + q) + 9.0f * a)), fract (b + t * wind.y), fract (c + t * wind.z + 0.02f * std::sin (t * (0.4f + a) + 9.0f * q)) };
            const float edge = sat (6.0f * juce::jmin (k.z, 1.0f - k.z)) * sat (6.0f * juce::jmin (k.y, 1.0f - k.y));
            speck ({ mix (lo.x, hi.x, k.x), mix (lo.y, hi.y, k.y), mix (lo.z, hi.z, k.z) }, size * (0.5f + q), colour, alpha * edge * (0.5f + 0.5f * std::sin (t * (0.7f + 1.5f * q) + 20.0f * b)));
        }
    }

    // Gota que cai e abre um anel no chão. phase 0..1.
    void drip (V3 top, float phase, juce::Colour colour) const
    {
        constexpr float fall = 0.35f;
        if (phase < fall)
        {
            const float k = phase / fall;
            speck ({ top.x, top.y, top.z * (1.0f - k * k) }, 0.02f, colour, 0.9f);
            speck ({ top.x, top.y, top.z * (1.0f - 0.92f * k * k) }, 0.012f, colour, 0.45f);
            return;
        }
        const float k = (phase - fall) / (0.8f * (1.0f - fall));
        const Vec3 c { top.x, top.y, 0.01 };
        if (k > 1.0f || ! v.inFront (c))
            return;
        const double r = 0.05 + 0.7 * k;
        juce::Path ring;
        for (int i = 0; i <= 20; ++i)
        {
            const double a = juce::MathConstants<double>::twoPi * i / 20.0;
            const Vec3 q { c.x + r * std::cos (a), c.y + r * std::sin (a), 0.01 };
            if (! v.inFront (q))
                return;
            if (i == 0)
                ring.startNewSubPath (v.project (q));
            else
                ring.lineTo (v.project (q));
        }
        g.setColour (colour.withAlpha (0.55f * (1.0f - k)));
        g.strokePath (ring, juce::PathStrokeType (juce::jlimit (0.6f, 2.0f, 0.02f * v.pixelsPerMetre (c))));
    }
};

//==============================================================================
// Banheiro
struct BathPlan
{
    float b, tubX, tubY, tubHalf, tubDeep, tubTop, winX0, winX1, winZ0, winZ1, showerX, showerZ, sinkY;
    explicit BathPlan (const Dims& d)
    {
        b = d.prop (2.2f, 2.9f, 2.4f);
        tubHalf = juce::jmin (0.84f * b, 0.42f * d.W);
        tubDeep = 0.36f * b;
        tubTop = 0.58f * b;
        tubX = 0.5f * d.W;
        tubY = tubDeep + 0.10f * b;
        winX0 = tubX - 0.52f * b;
        winX1 = tubX + 0.52f * b;
        winZ0 = juce::jmin (1.18f * b, 0.52f * d.H);
        winZ1 = juce::jmin (winZ0 + 0.92f * b, d.H - 0.22f * b);
        showerX = tubX - 0.62f * tubHalf;
        showerZ = juce::jmin (2.12f * b, d.H - 0.2f * b);
        sinkY = juce::jmin (1.5f * b, 0.55f * d.L);
    }
    V3 lamp (const Dims& d) const { return { 0.5f * d.W, 0.52f * d.L, d.H - 0.30f * b }; }
};

inline void backBathroom (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const BathPlan q (d);
    const float b = q.b, W = d.W;
    enum { pane = mFirst, enamel, brass, cloth, towel, mirror, frameMat, bulb, leaf, duck, beak, clay, trim };
    auto s = newStage (d);
    auto& m = s.mesh;
    shell (m, d, true, true, true);
    frontWithOpening (m, d, q.winX0, q.winX1, q.winZ0, q.winZ1);

    // Janela: vidro fosco recuado, moldura e travessas.
    m.quad ({ q.winX0, -0.10f * b, q.winZ0 }, { q.winX1, -0.10f * b, q.winZ0 }, { q.winX1, -0.10f * b, q.winZ1 }, { q.winX0, -0.10f * b, q.winZ1 }, pane);
    for (int i = 0; i <= 3; ++i)
    {
        const float x = mix (q.winX0, q.winX1, static_cast<float> (i) / 3.0f), t = (i % 3 == 0 ? 0.035f : 0.016f) * b;
        m.boxTo ({ x - t, -0.10f * b, q.winZ0 }, { x + t, 0.025f * b, q.winZ1 }, trim);
    }
    for (int i = 0; i <= 2; ++i)
    {
        const float z = mix (q.winZ0, q.winZ1, static_cast<float> (i) / 2.0f), t = (i != 1 ? 0.035f : 0.016f) * b;
        m.boxTo ({ q.winX0 - 0.03f * b, -0.10f * b, z - t }, { q.winX1 + 0.03f * b, (i == 0 ? 0.10f : 0.03f) * b, z + t }, trim);
    }

    // Banheira de pés, com borda enrolada.
    std::vector<juce::Point<float>> tub { { 0.0f, 0.10f }, { 0.55f, 0.10f }, { 0.76f, 0.14f }, { 0.88f, 0.26f }, { 0.94f, 0.42f }, { 0.97f, 0.54f }, { 1.05f, 0.55f },
                                          { 1.075f, 0.575f }, { 1.05f, 0.60f }, { 0.98f, 0.60f }, { 0.92f, 0.56f }, { 0.88f, 0.40f }, { 0.74f, 0.22f }, { 0.0f, 0.18f } };
    for (auto& p : tub)
        p *= b;
    m.lathe ({ q.tubX, q.tubY, 0 }, tub, 40, enamel, q.tubHalf / (1.075f * b), q.tubDeep / (1.075f * b));
    for (const float fx : { -0.6f, 0.6f })
        for (const float fy : { -0.55f, 0.6f })
        {
            const V3 foot { q.tubX + fx * q.tubHalf, q.tubY + fy * q.tubDeep, 0.05f * b };
            m.ball (foot, 0.05f * b, 10, brass);
            m.tube (foot, foot + V3 { 0.03f * b * fx, 0, 0.15f * b }, 0.022f * b, 0.05f * b, 8, brass);
        }

    // Chuveiro: coluna de latão, torneiras e disco de chuva.
    const float px = q.showerX, headX = px + 0.28f * b;
    m.path ({ { px, 0.05f * b, 0.62f * b }, { px, 0.05f * b, q.showerZ - 0.05f * b }, { px, 0.10f * b, q.showerZ }, { headX, q.tubY, q.showerZ }, { headX, q.tubY, q.showerZ - 0.08f * b } }, 0.016f * b, 8, brass);
    m.tube ({ headX, q.tubY, q.showerZ - 0.08f * b }, { headX, q.tubY, q.showerZ - 0.115f * b }, 0.05f * b, 0.15f * b, 20, brass, 0, true, true);
    m.tube ({ px - 0.12f * b, 0.06f * b, 0.72f * b }, { px + 0.12f * b, 0.06f * b, 0.72f * b }, 0.022f * b, 0.022f * b, 8, brass, 0, true, true);
    for (const float k : { -0.12f, 0.12f })
        m.tube ({ px + k * b, 0.06f * b, 0.72f * b }, { px + k * b, 0.15f * b, 0.72f * b }, 0.035f * b, 0.03f * b, 8, brass, 0, true, true);
    m.path ({ { px, 0.06f * b, 0.70f * b }, { px, 0.2f * b, 0.70f * b }, { px, 0.23f * b, 0.64f * b } }, 0.018f * b, 8, brass);

    // Trilho em arco e cortina puxada para a direita.
    const float railZ = juce::jmin (q.showerZ - 0.02f * b, d.H - 0.12f * b), railX = q.tubHalf * 1.02f, railY = q.tubDeep * 1.12f;
    std::vector<V3> rail;
    for (int i = 0; i <= 24; ++i)
    {
        const float a = 3.1415927f * static_cast<float> (i) / 24.0f;
        rail.push_back ({ q.tubX + railX * std::cos (a), q.tubY + railY * std::sin (a), railZ });
    }
    m.path (rail, 0.012f * b, 6, brass);
    for (const float sx : { -1.0f, 1.0f })
        m.tube ({ q.tubX + sx * railX, q.tubY, railZ }, { q.tubX + sx * railX, 0, railZ }, 0.012f * b, 0.012f * b, 6, brass);
    m.grid (90, 10, cloth, [&] (float u, float z) {
        const float a = 0.02f + 0.80f * u * (0.86f + 0.14f * z), wave = 0.035f * b * std::sin (u * 62.0f) * (0.7f + 0.5f * z);
        return V3 { q.tubX + (railX + wave) * std::cos (a), q.tubY + (railY + wave) * std::sin (a), mix (railZ, 0.16f * b, z) };
    });

    // Pia, espelho e arandelas na parede direita.
    const float sy = q.sinkY;
    std::vector<juce::Point<float>> sink { { 0.13f, 0 }, { 0.12f, 0.05f }, { 0.07f, 0.12f }, { 0.06f, 0.55f }, { 0.12f, 0.68f }, { 0.27f, 0.76f }, { 0.29f, 0.84f }, { 0.27f, 0.85f }, { 0.2f, 0.78f }, { 0, 0.75f } };
    for (auto& p : sink)
        p *= b;
    m.lathe ({ W - 0.27f * b, sy, 0 }, sink, 26, enamel, 0.93f, 1.15f);
    m.path ({ { W - 0.08f * b, sy, 0.84f * b }, { W - 0.08f * b, sy, 1.0f * b }, { W - 0.2f * b, sy, 1.02f * b }, { W - 0.22f * b, sy, 0.95f * b } }, 0.016f * b, 8, brass);
    const float mz0 = 1.18f * b, mz1 = juce::jmin (1.92f * b, d.H - 0.15f * b), my = 0.36f * b;
    const V3 fr[4] { { W - 0.02f * b, sy - my, mz0 }, { W - 0.02f * b, sy + my, mz0 }, { W - 0.02f * b, sy + my, mz1 }, { W - 0.02f * b, sy - my, mz1 } };
    m.quad (fr[0], fr[1], fr[2], fr[3], mirror);
    for (int i = 0; i < 4; ++i)
        m.beam (fr[i], fr[(i + 1) % 4], 0.022f * b, frameMat);
    for (const float k : { -1.0f, 1.0f })
    {
        const V3 at { W - 0.13f * b, sy + k * (my + 0.14f * b), 0.5f * (mz0 + mz1) };
        m.tube ({ W, at.y, at.z - 0.12f * b }, at + V3 { 0, 0, -0.09f * b }, 0.014f * b, 0.014f * b, 8, brass);
        m.ball (at, 0.07f * b, 16, bulb);
        s.lights.push_back ({ at + V3 { -0.05f * b, 0, 0 }, rgb (0xffc488) * (0.55f * b * b), 5.0f * b, 0.012f });
    }

    // Parede esquerda: toalheiro aquecido e prateleira com planta e frascos.
    const float ty = juce::jmin (1.35f * b, 0.5f * d.L);
    for (const float k : { -0.26f, 0.26f })
        m.tube ({ 0.09f * b, ty + k * b, 0.45f * b }, { 0.09f * b, ty + k * b, 1.45f * b }, 0.018f * b, 0.018f * b, 8, brass, 0, true, true);
    for (int i = 0; i < 7; ++i)
        m.tube ({ 0.09f * b, ty - 0.26f * b, (0.5f + 0.15f * static_cast<float> (i)) * b }, { 0.09f * b, ty + 0.26f * b, (0.5f + 0.15f * static_cast<float> (i)) * b }, 0.012f * b, 0.012f * b, 6, brass);
    for (const float side : { 0.115f, 0.06f })
        m.grid (10, 8, towel, [&] (float u, float z) { return V3 { (side + 0.008f * std::sin (u * 21.0f) + 0.012f * z) * b, ty + (u - 0.5f) * 0.42f * b, mix (1.42f, side > 0.1f ? 0.78f : 0.95f, z) * b }; });
    const float shelfZ = juce::jmin (1.62f * b, 0.72f * d.H), shelfY = 0.72f * b;
    m.boxTo ({ 0, shelfY - 0.3f * b, shelfZ }, { 0.2f * b, shelfY + 0.3f * b, shelfZ + 0.03f * b }, frameMat);
    m.lathe ({ 0.11f * b, shelfY + 0.14f * b, shelfZ + 0.03f * b }, { { 0, 0 }, { 0.055f * b, 0 }, { 0.075f * b, 0.12f * b }, { 0.08f * b, 0.13f * b }, { 0, 0.12f * b } }, 14, clay);
    const float bottles[3][3] { { -0.22f, 0.032f, 0.17f }, { -0.13f, 0.026f, 0.24f }, { -0.05f, 0.036f, 0.12f } };
    float kind = 1;
    for (const auto& t : bottles)
        m.lathe ({ 0.1f * b, shelfY + t[0] * b, shelfZ + 0.03f * b }, { { 0, 0 }, { t[1] * b, 0 }, { t[1] * b, t[2] * 0.7f * b }, { 0.012f * b, t[2] * 0.82f * b }, { 0.012f * b, t[2] * b }, { 0, t[2] * b } }, 12, clay, 1, 1, kind++);
    juce::Random rnd (4);
    for (int i = 0; i < 60; ++i)
    {
        const float a = rnd.nextFloat() * 6.2831853f, fall = rnd.nextFloat(), reach = (0.05f + 0.10f * rnd.nextFloat()) * b;
        const V3 c { 0.11f * b + reach * std::cos (a) * 0.9f, shelfY + 0.14f * b + reach * std::sin (a), shelfZ + (0.24f - 0.55f * fall * fall) * b };
        const V3 out { std::cos (a) * 0.06f * b, std::sin (a) * 0.06f * b, -0.03f * b }, side { -std::sin (a) * 0.028f * b, std::cos (a) * 0.028f * b, 0 };
        m.quad (c - side * 0.3f, c + out * 0.5f - side, c + out, c + out * 0.5f + side, leaf, rnd.nextFloat());
    }

    // Patinho na borda e luminária no teto.
    const V3 dk { q.tubX + 0.30f * q.tubHalf, q.tubY + 0.94f * q.tubDeep, q.tubTop + 0.045f * b };
    m.ball (dk, 0.055f * b, 14, duck, 0, 0.8f);
    m.ball (dk + V3 { -0.035f * b, 0.01f * b, 0.065f * b }, 0.034f * b, 12, duck);
    m.tube (dk + V3 { -0.06f * b, 0.012f * b, 0.062f * b }, dk + V3 { -0.092f * b, 0.016f * b, 0.055f * b }, 0.014f * b, 0.004f * b, 6, beak);
    const auto lamp = q.lamp (d);
    m.tube (lamp + V3 { 0, 0, 0.1f * b }, { lamp.x, lamp.y, d.H }, 0.012f * b, 0.012f * b, 8, brass);
    m.tube (lamp + V3 { 0, 0, 0.09f * b }, lamp + V3 { 0, 0, 0.14f * b }, 0.07f * b, 0.03f * b, 14, brass, 0, true, true);
    m.ball (lamp, 0.12f * b, 20, bulb);
    const float spread = juce::jmax (d.W, 0.6f * d.L, d.H);
    s.lights.push_back ({ lamp + V3 { 0, 0, -0.1f * b }, rgb (0xffd2a0) * (0.20f * spread * spread), 2.6f * spread, juce::jmin (0.006f, 0.02f / spread) });
    // Claridade da janela, espalhada.
    s.lights.push_back ({ { q.tubX, 0.35f * b, 0.5f * (q.winZ0 + q.winZ1) }, rgb (0x8fe0ea) * (0.75f * b * b), 4.5f * b, 0.02f });

    // Rodapé, faixa e roda-teto, contornando a sala.
    const float dado = juce::jmin (1.12f * b, 0.5f * d.H);
    for (int i = 0; i < 3; ++i)
    {
        const float z = i == 0 ? 0.0f : (i == 1 ? dado : d.H - 0.09f * b), h = (i == 0 ? 0.12f : (i == 1 ? 0.045f : 0.09f)) * b, t = (i == 2 ? 0.07f : 0.025f) * b;
        m.boxTo ({ 0, 0, z }, { t, d.end, z + h }, trim, i == 1 ? 1.0f : 0.0f);
        m.boxTo ({ W - t, 0, z }, { W, d.end, z + h }, trim, i == 1 ? 1.0f : 0.0f);
        m.boxTo ({ 0, 0, z }, { W, t, z + h }, trim, i == 1 ? 1.0f : 0.0f);
    }

    Look walls, floor, ceiling;
    walls.tile = 0.15f * b;
    walls.tileA = rgb (0x5fa9a4);
    walls.tileB = rgb (0x3f8a8a);
    walls.grout = rgb (0xa9c8c2);
    floor.tile = 0.24f * b;
    floor.checker = true;
    floor.tileA = rgb (0xdcd8cc);
    floor.tileB = rgb (0x1d2628);
    floor.grout = rgb (0x59605e);
    ceiling.tile = 0.3f * b;
    static const std::function<V3 (V3)> steam = [] (V3 dir) { return mix (rgb (0x2c7480), rgb (0xbfeef0), sat (0.4f + dir.z)) * 0.6f; };
    walls.outside = ceiling.outside = floor.outside = &steam;
    const auto p = v.p;
    s.paint = [=, &walls, &floor, &ceiling] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        switch (f.mat)
        {
            case mWalls:
                cover (p.walls, f, o, walls);
                if (p.walls == tile && f.pos.z > dado) // em cima, azulejo creme
                    o.albedo = mix (o.albedo, rgb (0xe6d9bc) * (0.35f + 1.6f * o.albedo.y), 0.88f);
                // Umidade que escorre perto da banheira.
                o.albedo = o.albedo * (1.0f - 0.3f * sat (1.0f - f.pos.y / (1.6f * b)) * n.h (f.pos.x * 0.9f + f.pos.y, f.pos.z * 0.06f));
                break;
            case mFloor:
                cover (p.floor, f, o, floor);
                o.mirror = p.floor == tile || p.floor == glass ? 0.8f : (soft (p.floor) ? 0.0f : 0.25f);
                o.blur = 0.55f;
                o.ripple = 0.04f;
                if (! soft (p.floor))
                    puddle (f, o, 0.20f / b, 0.30f);
                break;
            case mCeiling: cover (p.ceiling, f, o, ceiling); break;
            case pane:
            {
                const float sunny = sat (1.0f - length (V3 { f.u - 0.72f, f.v - 0.78f, 0 }) * 1.25f), glassy = n.h (f.u * 0.7f, f.v * 0.7f);
                o.albedo = { 0, 0, 0 };
                o.emission = mix (rgb (0x4fb4c4), rgb (0xfff0c8) * 2.0f, sunny * sunny) * (0.85f + 0.55f * glassy);
                o.emission = mix (o.emission, rgb (0x2f7a58) * 0.9f, 0.6f * step (0.50f, 0.62f, n.h (f.u * 0.55f + 0.2f, f.v * 0.45f) + 0.45f * (0.6f - f.v)));
                break;
            }
            case enamel:
            {
                const float rim = 1.0f - sat (dot (f.normal, f.view));
                o.albedo = rgb (0xe2e0d8);
                o.gloss = 0.93f;
                o.specular = 0.8f;
                o.emission = rgb (0x7fc4c8) * (0.10f * rim * rim);
                break;
            }
            case brass: metal (o, rgb (0xd19a45)); break;
            case frameMat: o.albedo = rgb (0x7a4a26) * (0.7f + 0.6f * n.h (f.pos.y * 0.6f, f.pos.z * 4.0f)); o.gloss = 0.6f; break;
            case trim: o.albedo = f.seed > 0.5f ? rgb (0x1f3a40) : rgb (0xd8d0ba); o.gloss = 0.7f; o.specular = 0.35f; break;
            case cloth:
                o.albedo = mix (rgb (0xf0d9c0), rgb (0xe06a55), std::abs (fract (f.v * 5.0f) - 0.5f) < 0.10f ? 1.0f : 0.0f);
                o.through = 0.55f;
                o.specular = 0.05f;
                break;
            case towel:
                o.albedo = (f.v > 0.72f && f.v < 0.80f ? rgb (0xf2e6d0) : rgb (0xe2694e)) * (0.8f + 0.4f * n.h (f.u * 9.0f, f.v * 9.0f));
                o.specular = 0;
                break;
            case mirror: o.albedo = { 0.01f, 0.012f, 0.012f }; o.gloss = 0.97f; o.specular = 0.4f; o.mirror = 0.88f; o.emission = rgb (0x9fd8d8) * 0.03f; break;
            case bulb: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xffd9a6) * (2.6f + 2.0f * sat (dot (f.normal, f.view))); break;
            case leaf: o.albedo = mix (rgb (0x3f7d3a), rgb (0x8fc056), f.seed); o.through = 0.7f; break;
            case duck: o.albedo = rgb (0xffc61c); o.gloss = 0.8f; o.specular = 0.5f; break;
            case beak: o.albedo = rgb (0xf07818); break;
            case clay: o.albedo = f.seed < 0.5f ? rgb (0xc9704a) : (f.seed < 1.5f ? rgb (0x4f86b0) : (f.seed < 2.5f ? rgb (0xe0b04a) : rgb (0xb8566e))); o.gloss = 0.7f; o.specular = 0.4f; break;
            default: break;
        }
    };
    s.mirrorMat = mirror;
    s.mirrorAt = { W - 0.02f * b, 0, 0 };
    s.mirrorNormal = { -1, 0, 0 };
    s.floorMirror = true;
    s.notInFloor = bit (mFloor);
    s.sun = true;
    s.sunDirection = norm ({ -0.12f, 0.82f, -0.62f });
    s.sunColour = rgb (0xffe6b4) * 3.0f;
    s.sunHaze = 0.055f / b;
    s.noShadow = bit (pane) | bit (trim) | bit (cloth);
    s.skyLight = rgb (0x9cc4c4) * 0.26f;
    s.groundLight = rgb (0x8a7a66) * 0.22f;
    s.fog = rgb (0x8fc8c8) * 0.4f;
    s.fogDensity = 0.035f / b;
    s.occlusion = 0.34f * b;
    s.exposure = 0.62f;
    s.bloom = 0.30f;
    s.contrast = 0.35f;
    s.vignette = 0.62f;
    Renderer::draw (g, v, s);
}

inline void liveBathroom (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const BathPlan q (d);
    const Live l { g, v };
    const float b = q.b;
    const auto t = static_cast<float> (v.time);
    // Vapor que sobe da banheira.
    for (int i = 0; i < 7; ++i)
    {
        const float k = fract (hash (i, 11) + t * (0.045f + 0.02f * hash (i, 12)));
        const float x = q.tubX + (hash (i, 13) - 0.5f) * 1.7f * q.tubHalf + 0.12f * b * std::sin (t * 0.35f + 7.0f * hash (i, 14));
        l.glowAt ({ x, q.tubY + 0.2f * b * hash (i, 15), q.tubTop + k * (d.H - q.tubTop) * 0.9f }, (0.22f + 0.3f * k) * b, juce::Colour (0xffe6fbfa), (0.13f + 0.12f * v.tail) * std::sin (3.1415927f * k));
    }
    // Pingos do chuveiro.
    for (int i = 0; i < 4; ++i)
    {
        const float k = fract (t * 0.55f + 0.27f * static_cast<float> (i)) / 0.45f;
        if (k < 1.0f)
            l.speck ({ q.showerX + (0.28f + (hash (i, 21) - 0.5f) * 0.2f) * b, q.tubY, mix (q.showerZ - 0.13f * b, q.tubTop, k * k) }, 0.010f * b, juce::Colour (0xffe0ffff), 0.8f);
    }
    l.glowAt (q.lamp (d), 0.5f * b, juce::Colour (0xffffd9a0), 0.10f + 0.25f * v.hit + 0.12f * v.tail);
    l.dust ({ 0.15f * d.W, 0.2f * d.L, 0.2f * d.H }, { 0.85f * d.W, 0.8f * d.L, 0.9f * d.H }, 16, 0.004f * b, juce::Colour (0xfffff4d8), 0.5f, { 0.004f, 0.01f, 0.012f });
}

//==============================================================================
// Túnel
struct TunnelPlan
{
    float k, spring, kerb, kerbTop, gap;
    explicit TunnelPlan (const Dims& d)
    {
        k = d.prop (7.0f, 14.0f, 4.5f);
        spring = 0.44f * d.H;
        kerb = juce::jmin (1.0f * k, 0.15f * d.W);
        kerbTop = 0.24f * k;
        gap = juce::jmax (d.L / 8.0f, 3.4f * k);
    }
    // Abóbada: a de 0 (esquerda) a 1 (direita).
    V3 arch (const Dims& d, float a, float y, float inset = 0) const
    {
        const float w = 3.1415927f * a, c = std::cos (w), s = std::sin (w);
        const auto shape = [] (float x) { return (x < 0 ? -1.0f : 1.0f) * std::pow (std::abs (x), 0.86f); };
        return { d.W * 0.5f - (d.W * 0.5f - inset) * shape (c), y, spring + (d.H - spring - inset) * shape (juce::jmax (0.0f, s)) };
    }
    float lampY (int i) const { return (static_cast<float> (i) + 0.65f) * gap; }
};

inline V3 mountainSky (V3 dir)
{
    const float front = juce::jmax (0.05f, std::abs (dir.y)), az = 3.2f * dir.x / front, up = 3.2f * dir.z / front;
    const auto& n = NoiseMap::get();
    auto c = mix (rgb (0xffc9a0) * 1.9f, rgb (0x4d7fc0) * 1.1f, sat (up * 3.2f));
    c = mix (c, rgb (0xfff0d0) * 3.0f, sat (1.0f - 5.0f * length (V3 { az - 0.05f, up - 0.16f, 0 })));
    const float far = 0.05f + 0.16f * n.h (az * 0.55f + 0.1f, 0.2f), mid = 0.015f + 0.13f * n.h (az * 0.9f + 0.6f, 0.7f);
    if (up < far)
        c = mix (rgb (0x8a86b8), rgb (0xf0b8a8), sat (1.0f - up / far)) * 1.1f;
    if (up < mid)
        c = mix (rgb (0x3a4468), rgb (0x8a7890), sat (1.0f - up / juce::jmax (0.001f, mid))) * 0.9f;
    return up < -0.002f ? rgb (0x3a3a48) * 0.7f : c;
}

inline void backTunnel (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const TunnelPlan q (d);
    const float k = q.k, W = d.W;
    enum { kerbMat = mFirst, sodium, steel, cable, signGreen, sosBox, rib, fan, signalRed, signalGreen, black, outRoad, door };
    auto s = newStage (d);
    auto& m = s.mesh;
    m.quad ({ 0, 0, 0 }, { W, 0, 0 }, { W, d.end, 0 }, { 0, d.end, 0 }, mFloor);
    m.quad ({ 0, 0, 0 }, { 0, d.end, 0 }, { 0, d.end, q.spring }, { 0, 0, q.spring }, mWalls);
    m.quad ({ W, d.end, 0 }, { W, 0, 0 }, { W, 0, q.spring }, { W, d.end, q.spring }, mWalls);
    m.grid (28, 1, mCeiling, [&] (float a, float y) { return q.arch (d, a, y * d.end); });
    m.quad ({ 0, d.end, 0 }, { W, d.end, 0 }, { W, d.end, d.H }, { 0, d.end, d.H }, mWalls);

    // Portal: anel de pedra na saída e a estrada que segue lá fora.
    m.grid (28, 1, rib, [&] (float a, float t) { return q.arch (d, a, 0.02f, t * 0.35f * k); });
    for (const float x : { 0.0f, W - 0.35f * k })
        m.boxTo ({ x, -0.3f, 0 }, { x + 0.35f * k, 0.02f, q.spring }, rib);
    m.quad ({ -90, -260, -0.02f }, { 90, -260, -0.02f }, { 90, 0, -0.02f }, { -90, 0, -0.02f }, outRoad);

    // Calçadas de serviço com corrimão e cabos na parede.
    for (int side = 0; side < 2; ++side)
    {
        const float x0 = side == 0 ? 0.0f : W - q.kerb, x1 = x0 + q.kerb, edge = side == 0 ? x1 - 0.1f * k : x0 + 0.1f * k, in = side == 0 ? 0.09f * k : W - 0.09f * k;
        m.boxTo ({ x0, 0, 0 }, { x1, d.end, q.kerbTop }, kerbMat);
        for (float y = 1.2f * k; y < d.end; y += 2.4f * k)
            m.tube ({ edge, y, q.kerbTop }, { edge, y, q.kerbTop + 0.85f * k }, 0.024f * k, 0.024f * k, 6, steel);
        for (const float z : { 0.45f, 0.85f })
            m.tube ({ edge, 0, q.kerbTop + z * k }, { edge, d.end, q.kerbTop + z * k }, 0.024f * k, 0.024f * k, 6, steel);
        for (int i = 0; i < 4; ++i)
        {
            const float z = q.spring - (0.10f + 0.12f * static_cast<float> (i)) * k;
            m.tube ({ in, 0, z }, { in, d.end, z }, 0.035f * k, 0.035f * k, 6, cable, static_cast<float> (i));
        }
    }

    // Luminárias de sódio aos pares e um arco de concreto a cada vão.
    const int total = static_cast<int> (d.end / q.gap) + 1;
    for (int i = 0; i < total; ++i)
    {
        const float y = q.lampY (i);
        for (const float a : { 0.29f, 0.71f })
        {
            const auto c = q.arch (d, a, y, 0.16f * k);
            const auto out = norm (c - q.arch (d, a, y));
            const V3 along { 0, 0.62f * k, 0 };
            const auto h = norm (cross (out, { 0, 1, 0 })) * (0.17f * k), top = c - out * (0.10f * k);
            m.quad (c - h - along, c + h - along, c + h + along, c - h + along, sodium);
            m.quad (top - h - along, c - h - along, c - h + along, top - h + along, steel);
            m.quad (top + h - along, c + h - along, c + h + along, top + h + along, steel);
            m.quad (top - h + along, c - h + along, c + h + along, top + h + along, steel);
        }
        if (y < d.L + 2.0f)
            s.lights.push_back ({ { 0.5f * W, y, 0.70f * d.H }, rgb (0xffbc74) * (0.24f * W * d.H), 2.3f * juce::jmax (q.gap, d.H), 0 });
        const float ry = (static_cast<float> (i) + 0.15f) * q.gap, rw = 0.16f * k;
        m.grid (24, 1, rib, [&] (float a, float t) { return q.arch (d, a, ry + (t - 0.5f) * 2.0f * rw, 0.10f * k); });
        m.grid (24, 1, rib, [&] (float a, float t) { return q.arch (d, a, ry + rw, t * 0.10f * k); });
        for (const float x : { 0.0f, W })
            m.box ({ x, ry, 0 }, 0.10f * k, rw, q.spring, rib);
    }

    // Ventilador de teto: um só, com grade (dois lado a lado pareciam olhos).
    {
        const float y = 0.44f * d.L, r = 0.33f * k, z = d.H - 0.62f * k, half = 0.9f * k;
        for (const float x : { 0.5f * W })
        {
            m.tube ({ x, y - half, z }, { x, y + half, z }, r, r, 18, fan);
            m.tube ({ x, y + half, z }, { x, y + half + 0.12f * k, z }, r, 1.12f * r, 18, fan);
            m.tube ({ x, y + 0.40f * half, z }, { x, y + 0.41f * half, z }, 0.98f * r, 0.0f, 18, black, 0, false);
            for (const float a : { 0.0f, 0.785f, 1.571f, 2.356f })
            {
                const float dx = r * std::cos (a), dz = r * std::sin (a);
                m.beam ({ x - dx, y + half, z - dz }, { x + dx, y + half, z + dz }, 0.045f * k, steel);
            }
            for (const float e : { -0.6f, 0.6f })
                m.beam ({ x, y + e * half, z + r }, { x, y + e * half, d.H }, 0.03f * k, steel);
        }
    }
    // Semáforo de faixa.
    const float gy = 0.19f * d.L, gz = d.H - 0.85f * k;
    m.beam ({ 0.5f * W - 1.9f * k, gy, gz + 0.36f * k }, { 0.5f * W + 1.9f * k, gy, gz + 0.36f * k }, 0.05f * k, steel);
    for (const float x : { -1.25f, 1.25f })
    {
        const float x0 = 0.5f * W + (x - 0.3f) * k, x1 = x0 + 0.6f * k;
        m.boxTo ({ x0 - 0.04f * k, gy - 0.1f * k, gz - 0.34f * k }, { x1 + 0.04f * k, gy, gz + 0.34f * k }, black);
        m.quad ({ x0, gy + 0.01f, gz + 0.3f * k }, { x1, gy + 0.01f, gz + 0.3f * k }, { x1, gy + 0.01f, gz - 0.3f * k }, { x0, gy + 0.01f, gz - 0.3f * k }, x < 0 ? signalRed : signalGreen);
        m.beam ({ 0.5f * W + x * k, gy, gz + 0.34f * k }, { 0.5f * W + x * k, gy, d.H }, 0.03f * k, steel);
    }
    // Saída de emergência à esquerda e caixa de socorro à direita.
    const float ey = 0.37f * d.L, ez = q.kerbTop;
    m.boxTo ({ 0, ey - 0.62f * k, ez }, { 0.07f * k, ey + 0.62f * k, ez + 1.5f * k }, black);
    m.quad ({ 0.08f * k, ey + 0.52f * k, ez }, { 0.08f * k, ey - 0.52f * k, ez }, { 0.08f * k, ey - 0.52f * k, ez + 1.4f * k }, { 0.08f * k, ey + 0.52f * k, ez + 1.4f * k }, door);
    m.boxTo ({ 0, ey - 0.45f * k, ez + 1.56f * k }, { 0.70f * k, ey - 0.40f * k, ez + 1.92f * k }, black);
    m.quad ({ 0.02f * k, ey - 0.39f * k, ez + 1.92f * k }, { 0.68f * k, ey - 0.39f * k, ez + 1.92f * k }, { 0.68f * k, ey - 0.39f * k, ez + 1.56f * k }, { 0.02f * k, ey - 0.39f * k, ez + 1.56f * k }, signGreen);
    s.lights.push_back ({ { 0.6f * k, ey, ez + 1.6f * k }, rgb (0x30ff9a) * (0.7f * k * k), 3.4f * k, 0.02f });
    m.boxTo ({ W - 0.16f * k, ey - 0.3f * k, ez + 0.6f * k }, { W, ey + 0.3f * k, ez + 1.4f * k }, sosBox);

    s.background = mountainSky;
    s.lights.push_back ({ { 0.5f * W, -1.0f * k, 0.5f * d.H }, rgb (0xb8c8ff) * (0.4f * W * d.H), 3.2f * W, juce::jmin (0.010f, 1.0f / (W * d.H)) });

    static const Stencil sos (128, 128, [] (juce::Graphics& c) { c.setFont (stencilFont (62.0f)); c.drawText ("SOS", 0, 0, 128, 128, juce::Justification::centred); });
    static const Stencil exitSign (256, 128, [] (juce::Graphics& c) {
        c.setFont (stencilFont (76.0f));
        c.drawText ("EXIT", 6, 0, 170, 128, juce::Justification::centred);
        juce::Path a;
        a.addArrow ({ 176, 64, 248, 64 }, 16, 52, 34);
        c.fillPath (a);
    });
    static const Stencil redCross (64, 64, [] (juce::Graphics& c) { c.drawLine (10, 10, 54, 54, 9); c.drawLine (54, 10, 10, 54, 9); });
    static const Stencil arrow (64, 64, [] (juce::Graphics& c) { juce::Path a; a.addArrow ({ 32, 6, 32, 58 }, 9, 40, 24); c.fillPath (a); });

    Look walls, floor, ceiling;
    walls.tile = 0.3f * k;
    walls.tileA = rgb (0xd8d6c8);
    walls.tileB = rgb (0xc2c0b2);
    walls.tint = ceiling.tint = { 0.95f, 0.93f, 0.9f };
    floor.tint = { 0.5f, 0.5f, 0.53f };
    floor.tile = 0.5f * k;
    walls.pane = ceiling.pane = 1.4f * k;
    const auto p = v.p;
    s.paint = [=, &walls, &floor, &ceiling] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        switch (f.mat)
        {
            case mWalls:
                cover (p.walls, f, o, walls);
                // Fuligem embaixo e faixa refletiva.
                o.albedo = o.albedo * (0.5f + 0.5f * sat (f.pos.z / (0.9f * k)));
                if (std::abs (f.pos.z - q.kerbTop - 1.02f * k) < 0.07f * k)
                    o.albedo = mix (rgb (0xe8c030), rgb (0x201c18), lines (f.pos.y + f.pos.z, 0.8f * k, 0.4f * k, f.cover ({ 0, 1, 0 })));
                break;
            case mCeiling: cover (p.ceiling, f, o, ceiling); break;
            case mFloor:
            {
                cover (p.floor, f, o, floor);
                const float x = f.pos.x - 0.5f * W, fx = f.cover ({ 1, 0, 0 }), fy = f.cover ({ 0, 1, 0 });
                const float wear = 0.55f + 0.45f * step (0.25f, 0.5f, n.h (f.pos.x * 0.9f, f.pos.y * 0.9f));
                const float dash = lines (f.pos.y, 6.0f * k, 3.0f * k, fy) * sat ((0.075f * k + 0.5f * fx - std::abs (x)) / fx);
                const float border = sat ((0.06f * k + 0.5f * fx - std::abs (std::abs (x) - (0.5f * W - q.kerb - 0.28f * k))) / fx);
                // Trilhas de pneu, mais lisas e escuras.
                const float lane = std::abs (std::abs (x) - 0.25f * W), track = sat (1.0f - std::abs (lane - 0.75f * k) / (0.35f * k));
                o.albedo = o.albedo * (1.0f - 0.3f * track);
                o.albedo = mix (mix (o.albedo, rgb (0xe9e4d4), dash * wear), rgb (0xf0b428), border * wear);
                o.gloss = 0.55f;
                o.specular = 0.6f;
                if (! soft (p.floor))
                {
                    o.mirror = 0.5f;
                    o.blur = 1.0f;
                    puddle (f, o, 0.11f / k, 0.40f);
                    o.ripple = 0.03f;
                }
                break;
            }
            case kerbMat:
                cover (concrete, f, o, ceiling);
                if (f.normal.z < 0.5f)
                    o.albedo = mix (rgb (0xd8d2c0) * 0.7f, rgb (0x2a2826), lines (f.pos.y, 2.0f * k, 1.0f * k, f.cover ({ 0, 1, 0 })));
                break;
            case rib: cover (concrete, f, o, ceiling); o.albedo = o.albedo * 0.8f; break;
            case sodium: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xffc070) * (5.0f + 3.0f * (1.0f - std::abs (2.0f * f.u - 1.0f))); break;
            case steel: metal (o, rgb (0x8f9296), 0.6f); break;
            case cable: o.albedo = f.seed > 2.5f ? rgb (0x9a3a24) : rgb (0x26282c); o.gloss = 0.4f; break;
            case fan: metal (o, rgb (0x9aa4a8) * (0.7f + 0.3f * n.h (f.pos.y, f.u)), 0.55f); break;
            case black: o.albedo = rgb (0x15171a); o.gloss = 0.5f; break;
            case door: o.albedo = rgb (0x1f8a5a); o.gloss = 0.5f; if (std::abs (f.v - 0.5f) < 0.03f) metal (o, rgb (0xc8ccd0)); break;
            case signGreen: o.albedo = { 0, 0, 0 }; o.emission = mix (rgb (0x0c9a58), rgb (0xeafff2) * 1.6f, exitSign (f.u, f.v)) * 1.7f; break;
            case sosBox:
            {
                const float a = f.normal.x < -0.5f ? sos ((f.pos.y - ey) / (0.6f * k) + 0.5f, 1.0f - (f.pos.z - ez - 0.6f * k) / (0.8f * k)) : 0.0f;
                o.albedo = mix (rgb (0xe85a14), rgb (0xffffff), a);
                o.emission = o.albedo * 0.35f;
                break;
            }
            case signalRed: o.albedo = rgb (0x08080a); o.emission = rgb (0xff2a18) * (5.0f * redCross (f.u, f.v)); break;
            case signalGreen: o.albedo = rgb (0x08080a); o.emission = rgb (0x30ff70) * (4.0f * arrow (f.u, f.v)); break;
            case outRoad:
            {
                const float x = f.pos.x - 0.5f * W;
                o.albedo = std::abs (x) < 0.5f * W ? rgb (0x4a4a52) : mix (rgb (0x4a5a3a), rgb (0x6a6a48), n.h (f.pos.x * 0.05f, f.pos.y * 0.05f));
                if (std::abs (x) < 0.08f * k && fract (f.pos.y / (6.0f * k)) < 0.5f)
                    o.albedo = rgb (0xe8e4d8);
                o.emission = o.albedo * 0.9f;
                break;
            }
            default: break;
        }
    };
    s.floorMirror = true;
    s.notInFloor = bit (mFloor) | bit (outRoad);
    s.skyLight = rgb (0xffb070) * 0.08f;
    s.groundLight = rgb (0xff9850) * 0.10f;
    s.fog = rgb (0xffa860) * 0.45f;
    s.fogDensity = 0.35f / d.L;
    s.occlusion = 0.6f * k;
    s.exposure = 0.72f;
    s.bloom = 0.35f;
    s.contrast = 0.4f;
    s.vignette = 0.7f;
    s.shadows = { 0.000f, 0.0015f, 0.004f };
    Renderer::draw (g, v, s);
}

inline void liveTunnel (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const TunnelPlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    for (int i = 0; q.lampY (i) < d.L; ++i)
    {
        // Uma das lâmpadas está falhando.
        const float flick = i == 2 && hash (static_cast<int> (t * 14.0f), 3) > 0.72f ? 0.0f : 1.0f;
        for (const float a : { 0.29f, 0.71f })
            l.glowAt (q.arch (d, a, q.lampY (i), 0.25f * q.k), 0.9f * q.k, juce::Colour (0xffffb860), flick * (0.10f + 0.03f * std::sin (t * 1.3f + static_cast<float> (i)) + 0.30f * v.tail + 0.35f * v.hit));
    }
    l.glowAt ({ 0.5f * d.W, 0.3f, 0.30f * d.H }, 0.6f * d.W, juce::Colour (0xffcfe0ff), 0.10f + 0.05f * std::sin (t * 0.5f) + 0.2f * v.tail);
    for (int i = 0; i < 3; ++i)
        l.drip ({ d.W * (0.3f + 0.4f * hash (i, 31)), d.L * (0.25f + 0.13f * static_cast<float> (i)), d.H * 0.97f }, fract (t * 0.23f + 0.37f * static_cast<float> (i)), juce::Colour (0xffffd8a0));
    l.dust ({ 0.1f * d.W, 0.05f * d.L, 0.1f * d.H }, { 0.9f * d.W, 0.62f * d.L, 0.8f * d.H }, 34, 0.012f * q.k, juce::Colour (0xffffd090), 0.45f, { 0.004f, 0.02f, 0.003f });
}

//==============================================================================
// Caverna
struct CavePlan
{
    float k, holeR, poolR;
    V3 fall; // pé da queda d'água
    explicit CavePlan (const Dims& d)
    {
        k = d.prop (9.0f, 12.0f, 4.6f);
        fall = { 0.5f * d.W, juce::jmin (0.11f * d.L, 2.6f * k), 0 };
        holeR = juce::jmin (1.5f * k, 0.16f * d.W);
        poolR = juce::jmin (3.4f * k, 0.33f * d.W);
    }
    // Contorno da gruta: a de 0 (pé da parede esquerda) a 1 (pé da direita).
    static V3 ring (const Dims& d, float a, float y, float depth)
    {
        const float w = 3.1415927f * a, c = std::cos (w), s = std::sin (w), r = std::pow (std::pow (std::abs (c), 3.2f) + std::pow (std::abs (s), 3.2f), -1.0f / 3.2f);
        V3 p { d.W * 0.5f * (1.0f - r * c), y, d.H * juce::jlimit (0.0f, 1.0f, r * s) };
        const float scale = 1.1f / juce::jmax (1.2f, juce::jmin (d.W * 0.25f, d.H * 0.5f));
        const float f = fbm3 (p * scale + V3 { 3.1f, 0, 0 }), ridge = std::abs (fbm3 (p * (scale * 0.55f) + V3 { 0, 5, 2 }) - 0.5f);
        p += norm (V3 { d.W * 0.5f - p.x, 0, d.H * 0.42f - p.z }) * (depth * juce::jmin (0.20f * d.W, 0.34f * d.H) * sat (1.55f * f - 0.35f + 0.5f * ridge));
        p.z = juce::jmax (a < 0.02f || a > 0.98f ? -0.1f : 0.0f, p.z);
        return p;
    }
    // Cogumelos luminosos: os mesmos no fundo e na animação.
    static constexpr int mushrooms = 7;
    V3 mushroom (const Dims& d, int i, float& size) const
    {
        const float side = 0.13f + 0.05f * hash (i, 41);
        size = k * (0.65f + 0.6f * hash (i, 42));
        return { d.W * ((i & 1) == 0 ? side : 1.0f - side), d.L * (0.10f + 0.085f * static_cast<float> (i)), 0 };
    }
};

inline void backCave (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const CavePlan q (d);
    const float k = q.k, W = d.W, L = d.L, H = d.H;
    enum { rock = mFirst, water, cap, stem, crystal, fallMat };
    auto s = newStage (d);
    auto& m = s.mesh;
    constexpr int rows = 60;
    const auto rowY = [&] (float t) { return mix (-0.2f, d.end, t); };
    m.grid (18, rows, mWalls, [&] (float u, float t) { return CavePlan::ring (d, 0.30f * u, rowY (t), 1.0f - 0.25f * u); });
    m.grid (18, rows, mWalls, [&] (float u, float t) { return CavePlan::ring (d, 0.70f + 0.30f * u, rowY (t), 0.75f + 0.25f * u); });
    const auto first = m.tris.size();
    m.grid (34, rows, mCeiling, [&] (float u, float t) { return CavePlan::ring (d, 0.30f + 0.40f * u, rowY (t), 0.75f); });
    // Buraco no teto por onde entra a lua.
    const V3 hole { q.fall.x, q.fall.y + 0.2f * k, H };
    m.tris.erase (std::remove_if (m.tris.begin() + static_cast<std::ptrdiff_t> (first), m.tris.end(), [&] (const Triangle& t) {
        const auto c = m.verts[static_cast<std::size_t> (t.a)].p - hole;
        return c.x * c.x + c.y * c.y < q.holeR * q.holeR * (0.75f + 0.5f * noise3 (c * (2.0f / k)));
    }), m.tris.end());
    // Pedra na frente.
    m.grid (44, 26, mWalls, [&] (float u, float z) {
        const V3 p { u * W, 0, z * H };
        return V3 { p.x, juce::jmin (0.10f * L, 1.6f * k) * (1.5f * fbm3 (p * (1.3f / k) + V3 { 9, 9, 0 }) - 0.35f), p.z };
    });
    // Piso: calçada no meio, pedra subindo para os lados, bacia sob a queda.
    const auto ground = [&] (float x, float y) {
        const float rise = step (0.20f, 0.02f, juce::jmin (x, W - x) / W);
        const float basin = step (1.15f, 0.8f, length (V3 { (x - q.fall.x) / q.poolR, (y - q.fall.y - 0.3f * k) / (0.72f * q.poolR), 0 }));
        return rise * k * (0.20f + 0.72f * fbm3 ({ x * 0.9f / k, y * 0.9f / k, 3 })) - 0.10f * k * basin;
    };
    m.grid (40, 64, mFloor, [&] (float u, float t) { const float y = rowY (t); return V3 { u * W, y, ground (u * W, y) - 0.012f }; });
    m.quad ({ q.fall.x - q.poolR, 0, -0.012f * k }, { q.fall.x + q.poolR, 0, -0.012f * k }, { q.fall.x + q.poolR, q.fall.y + q.poolR, -0.012f * k }, { q.fall.x - q.poolR, q.fall.y + q.poolR, -0.012f * k }, water);

    // Estalactites, estalagmites e duas colunas.
    juce::Random rnd (77);
    const auto spike = [&] (V3 base, float len, float radius, bool down, float seed) {
        std::vector<juce::Point<float>> prof;
        for (int i = 0; i <= 7; ++i)
        {
            const float t = static_cast<float> (i) / 7.0f, r = radius * (std::pow (1.0f - t, 1.35f) + 0.03f) * (1.0f + 0.22f * std::sin (t * 19.0f + seed * 30.0f));
            prof.push_back ({ i == 7 ? 0.0f : r, down ? -t * len : t * len });
        }
        m.lathe (base, prof, 9, rock, 1.0f + 0.25f * seed, 1.0f, seed);
    };
    for (int i = 0; i < 84; ++i)
    {
        const float x = W * (0.08f + 0.84f * rnd.nextFloat()), y = L * (0.02f + 0.80f * rnd.nextFloat()), middle = 1.0f - std::abs (2.0f * x / W - 1.0f);
        const float size = 0.13f + 0.36f * rnd.nextFloat() * rnd.nextFloat(), fat = 0.08f + 0.07f * rnd.nextFloat(), seed = rnd.nextFloat();
        if (length (V3 { x - hole.x, y - hole.y, 0 }) < 1.25f * q.holeR)
            continue;
        const auto top = CavePlan::ring (d, 0.5f + 0.55f * (x / W - 0.5f), y, 0.75f);
        const float len = size * H * (1.2f - 0.55f * middle) + 0.12f * H;
        spike ({ x, y, juce::jmin (top.z + 0.12f * H, H) }, len, fat * len + 0.07f * k, true, seed);
    }
    for (int i = 0; i < 22; ++i)
    {
        const float e = 0.03f + 0.13f * rnd.nextFloat(), x = (i & 1) == 0 ? e * W : W - e * W, y = L * (0.03f + 0.72f * rnd.nextFloat());
        const float len = (0.10f + 0.24f * rnd.nextFloat()) * H;
        spike ({ x, y, ground (x, y) - 0.1f * k }, len, 0.16f * len + 0.12f * k, false, rnd.nextFloat());
    }
    for (int i = 0; i < 2; ++i)
    {
        const float x = i == 0 ? 0.17f * W : 0.85f * W, y = i == 0 ? 0.30f * L : 0.16f * L, r = 0.034f * W + 0.12f * k;
        std::vector<juce::Point<float>> prof;
        for (int j = 0; j <= 16; ++j)
        {
            const float t = static_cast<float> (j) / 16.0f, w = std::abs (2.0f * t - 1.0f);
            prof.push_back ({ r * (0.62f + 1.5f * w * w * w) * (1.0f + 0.13f * std::sin (t * 40.0f)), t * (H + 0.2f) - 0.1f });
        }
        m.lathe ({ x, y, 0 }, prof, 18, rock, 1.15f, 0.95f, 0.3f);
    }
    for (int i = 0; i < 46; ++i) // pedras soltas
    {
        const float e = 0.10f + 0.14f * rnd.nextFloat(), x = (i & 1) == 0 ? e * W : W - e * W, y = L * 0.8f * rnd.nextFloat(), r = k * (0.06f + 0.18f * rnd.nextFloat() * rnd.nextFloat());
        m.lathe ({ x, y, ground (x, y) }, { { 0, -0.3f * r }, { r, 0 }, { 0.85f * r, 0.45f * r }, { 0.4f * r, 0.72f * r }, { 0, 0.75f * r } }, 7, rock, 1.0f + 0.5f * rnd.nextFloat(), 1.0f, rnd.nextFloat());
    }

    // Cogumelos e cristais: a luz da gruta.
    for (int c = 0; c < CavePlan::mushrooms; ++c)
    {
        float size;
        const auto at = q.mushroom (d, c, size);
        for (int i = 0; i < 5; ++i)
        {
            const float a = 2.4f * static_cast<float> (i) + static_cast<float> (c), r = (i == 0 ? 0.0f : 0.34f + 0.1f * hash (i, 5)) * size, h = size * (i == 0 ? 0.95f : 0.34f + 0.4f * hash (i, 6));
            const float x = at.x + r * std::cos (a), y = at.y + r * std::sin (a), z = ground (x, y), w = 0.42f * h;
            m.tube ({ x, y, z - 0.05f }, { x + 0.06f * h, y, z + 0.8f * h }, 0.10f * h, 0.055f * h, 9, stem);
            m.lathe ({ x + 0.06f * h, y, z + 0.72f * h }, { { 0.06f * h, 0.06f * h }, { 0.8f * w, 0.0f }, { w, 0.02f * h }, { 0.93f * w, 0.10f * h }, { 0.6f * w, 0.24f * h }, { 0.25f * w, 0.31f * h }, { 0, 0.32f * h } }, 16, cap, 1, 1, hash (i, 8));
        }
        s.lights.push_back ({ { mix (at.x, 0.5f * W, 0.06f), at.y, ground (at.x, at.y) + 0.75f * size }, rgb (0x58ffd0) * (1.9f * k * k), 8.0f * k, 0.004f });
    }
    const auto cluster = [&] (float x, float y, float size, float lean) {
        const V3 at { x, y, ground (x, y) };
        for (int i = 0; i < 9; ++i)
        {
            const float a = 0.7f * static_cast<float> (i), t = 0.25f + 0.45f * rnd.nextFloat(), h = size * (0.45f + 0.65f * rnd.nextFloat()), r = 0.11f * h, seed = rnd.nextFloat();
            const auto dir = norm (V3 { std::cos (a) * t + lean, std::sin (a) * t, 1.0f });
            const auto base = at + V3 { std::cos (a) * 0.16f * size, std::sin (a) * 0.16f * size, -0.1f * size };
            m.tube (base, base + dir * (0.78f * h), 0.8f * r, r, 6, crystal, seed, false);
            m.tube (base + dir * (0.78f * h), base + dir * h, r, 0.0f, 6, crystal, seed, false);
        }
        s.lights.push_back ({ at + V3 { lean * size, 0, 0.8f * size }, rgb (0xb868ff) * (9.0f * k * k), 9.0f * k, 0.004f });
    };
    cluster (0.81f * W, 0.33f * L, 1.35f * k, -0.2f);
    cluster (0.14f * W, 0.045f * L, 1.8f * k, 0.2f);

    // Fio de água que cai do buraco.
    m.grid (8, 14, fallMat, [&] (float u, float t) {
        const float w = 0.55f * k * (0.75f + 0.5f * t);
        return V3 { q.fall.x + (u - 0.5f) * w + 0.03f * k * std::sin (t * 9.0f + u * 5.0f), q.fall.y - 0.25f * k + 0.10f * k * std::sin (3.1f * u), mix (H + 0.1f, 0.0f, t) };
    });
    s.lights.push_back ({ { q.fall.x, q.fall.y + 0.6f * k, 1.0f * k }, rgb (0x9fd8ff) * (6.0f * k * k), 11.0f * k, 0.004f });

    Look look;
    look.tint = { 0.95f, 0.98f, 1.0f };
    look.brick = 1.7f;
    look.tile = 0.4f * k;
    look.tileA = rgb (0x5c8a86);
    look.tileB = rgb (0x416a70);
    look.grout = rgb (0x2c3c3c);
    const auto stone = [k] (const Fragment& f, Surface& o, V3 dark, V3 light) {
        const auto& n = NoiseMap::get();
        const V3 w { std::abs (f.normal.x), std::abs (f.normal.y), std::abs (f.normal.z) };
        const bool side = w.x > w.y && w.x > w.z, top = w.z > w.x && w.z > w.y;
        const V3 ua = side ? V3 { 0, 1, 0 } : V3 { 1, 0, 0 }, va = top ? V3 { 0, 1, 0 } : V3 { 0, 0, 1 };
        const float u = dot (f.pos, ua) / k, t = dot (f.pos, va) / k, close = sat (1.4f - f.distance / (26.0f * k));
        const auto a = n (u * 0.13f, t * 0.13f), b = n (u * 0.62f + 0.4f, t * 0.62f), c = n (u * 2.4f, t * 2.4f);
        const float strata = 0.5f + 0.5f * std::sin (f.pos.z * 9.0f / k + 7.0f * a.h);
        o.albedo = mix (dark, light, sat (0.55f * a.h + 0.45f * b.h)) * ((0.72f + 0.36f * strata) * (0.75f + 0.5f * c.h));
        o.normal = norm (o.normal - ua * (b.dx * 0.32f + c.dx * 0.13f * close) - va * (b.dy * 0.32f + c.dy * 0.13f * close));
        o.gloss = 0.62f;
        o.specular = 0.28f * step (0.35f, 0.7f, a.h) + 0.08f; // rocha molhada em manchas
    };
    const auto p = v.p;
    s.paint = [=, &look] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        const auto surface = [&] (int material) {
            stone (f, o, rgb (0x3c4648), rgb (0xa8a698));
            if (material == concrete)
                return;
            // Outro material encravado na rocha.
            const auto base = o;
            cover (material, f, o, look);
            o.normal = norm (mix (o.normal, base.normal, 0.45f));
            const float bare = step (0.70f, 0.80f, n.h (f.pos.y * 0.07f / k + f.pos.x * 0.05f, f.pos.z * 0.12f / k));
            o.albedo = mix (o.albedo, base.albedo, bare) * (0.75f + 0.5f * n.h (f.pos.y * 0.2f, f.pos.z * 0.2f));
            o.emission = o.emission * 0.6f;
        };
        switch (f.mat)
        {
            case mWalls: surface (p.walls); break;
            case mCeiling: surface (p.ceiling); break;
            case mFloor:
            {
                stone (f, o, rgb (0x38423f), rgb (0x8c8c7c));
                const float e = juce::jmin (f.pos.x, W - f.pos.x) / W + 0.10f * (n.h (f.pos.x * 0.22f / k, f.pos.y * 0.22f / k) - 0.5f);
                const float paved = step (0.17f, 0.22f, e) * step (0.98f, 1.06f, length (V3 { (f.pos.x - q.fall.x) / q.poolR, (f.pos.y - q.fall.y - 0.3f * k) / (0.72f * q.poolR), 0 }));
                if (paved > 0.0f)
                {
                    Surface top;
                    top.normal = f.normal;
                    cover (p.floor, f, top, look);
                    o.albedo = mix (o.albedo, top.albedo * 0.85f, paved);
                    o.normal = norm (mix (o.normal, top.normal, paved));
                    o.emission = top.emission * (0.5f * paved);
                    o.specular = mix (o.specular, top.specular + 0.1f, paved);
                }
                o.albedo = mix (o.albedo, rgb (0x3a5a34) * 0.7f, 0.5f * step (0.60f, 0.78f, n.h (f.pos.x * 0.17f / k, f.pos.y * 0.17f / k + 0.5f))); // limo
                if (f.normal.z > 0.9f && f.pos.z < 0.05f * k && ! soft (p.floor))
                    puddle (f, o, 0.085f / k, 0.43f, step (0.12f, 0.18f, e));
                o.ripple = 0.03f;
                o.blur = juce::jmax (o.blur, 0.4f);
                break;
            }
            case rock: stone (f, o, rgb (0x4a5254), rgb (0xb8b0a0)); o.albedo = o.albedo * (0.8f + 0.3f * f.seed); break;
            case water:
            {
                const auto a = n (f.pos.x * 0.4f / k, f.pos.y * 0.4f / k);
                const float r = length (V3 { f.pos.x - q.fall.x, f.pos.y - q.fall.y + 0.2f * k, 0 }) / k, wave = std::sin (r * 16.0f) * fade (1.1f * r);
                o.albedo = rgb (0x0c3a40) * 0.7f;
                o.emission = rgb (0x18b0a0) * (0.10f + 0.5f * fade (0.9f * r));
                o.normal = norm (V3 { a.dx * 0.05f + 0.16f * wave, a.dy * 0.05f + 0.16f * wave, 1.0f });
                o.gloss = 0.95f;
                o.specular = 0.9f;
                o.mirror = 1.0f;
                o.ripple = 0.10f;
                break;
            }
            case cap:
            {
                const float under = sat (-f.normal.z), spots = step (0.56f, 0.74f, n.h (f.u * 0.6f + f.seed, f.v * 0.4f));
                o.albedo = rgb (0x0f6a5a);
                o.emission = mix (rgb (0x0fae8a) * 0.55f, rgb (0xc8fff0) * 1.3f, juce::jmax (spots * 0.7f, under)) * (0.35f + 0.75f * (1.0f - f.v));
                o.gloss = 0.8f;
                break;
            }
            case stem: o.albedo = rgb (0xb8d8c8); o.emission = rgb (0x50ffd0) * (0.10f + 0.4f * f.v * f.v); break;
            case crystal:
            {
                const float rim = 1.0f - sat (dot (f.normal, f.view));
                o.albedo = rgb (0x5a2aa0);
                o.emission = mix (rgb (0x6a28d0), rgb (0xf0c0ff), 0.5f * f.v * f.v + 0.4f * rim) * (0.25f + 0.45f * f.seed + 0.5f * rim);
                o.gloss = 0.9f;
                o.specular = 0.9f;
                break;
            }
            case fallMat:
            {
                const float streak = n.h (f.u * 1.6f, f.v * 0.18f);
                o.albedo = rgb (0xbfe8ff) * (0.35f + 0.5f * streak);
                o.emission = rgb (0x9fdcff) * (0.35f * streak * streak + 0.05f);
                o.through = 1.0f;
                break;
            }
            default: break;
        }
    };
    // Claridade atrás da câmera, que desenha o primeiro plano.
    s.lights.push_back ({ { 0.42f * W, L + 3.0f, 0.5f * H }, rgb (0xffcfa0) * (0.21f * W * W), 1.2f * W + 0.2f * L + 3.0f, 0 });
    s.background = [] (V3) { return rgb (0xcfe8ff) * 1.1f; };
    s.sun = true;
    s.sunDirection = norm ({ 0.10f, 0.20f, -1.0f });
    s.sunColour = rgb (0xb4dcff) * 4.0f;
    s.sunHaze = 0.022f / k;
    s.noShadow = bit (fallMat);
    s.floorMirror = true;
    s.mirrorSky = 0.35f;
    s.notInFloor = bit (mFloor) | bit (water);
    s.skyLight = rgb (0x7aa8c0) * 0.62f;
    s.groundLight = rgb (0x3a8a98) * 0.75f;
    s.fog = rgb (0x2a7888) * 0.45f;
    s.fogDensity = 0.034f / k;
    s.occlusion = 0.9f * k;
    s.exposure = 1.22f;
    s.bloom = 0.38f;
    s.contrast = 0.4f;
    s.vignette = 0.6f;
    Renderer::draw (g, v, s);
}

inline void liveCave (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const CavePlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    for (int i = 0; i < CavePlan::mushrooms; ++i)
    {
        float size;
        const auto at = q.mushroom (d, i, size);
        l.glowAt ({ at.x, at.y, 0.3f * q.k + 0.75f * size }, 1.0f * size, juce::Colour (0xff50ffd0), 0.06f + 0.05f * std::sin (t * 0.9f + 1.7f * static_cast<float> (i)) + 0.35f * v.tail + 0.3f * v.hit);
    }
    // Água caindo: riscos que descem.
    for (int j = 0; j < 16; ++j)
    {
        const float f = fract (hash (j, 51) + t * (0.8f + 0.3f * hash (j, 52)));
        l.glowAt ({ q.fall.x + (hash (j, 53) - 0.5f) * 0.28f * q.k, q.fall.y - 0.15f * q.k, d.H * (1.0f - f * f) }, 0.05f * q.k, juce::Colour (0xffe4f8ff), 0.45f, 6.0f);
    }
    for (int j = 0; j < 3; ++j)
        l.glowAt ({ q.fall.x + 0.25f * q.k * std::sin (t * 0.7f + 2.0f * static_cast<float> (j)), q.fall.y, 0.12f * q.k }, 0.55f * q.k, juce::Colour (0xffd0f0ff), 0.12f, 0.45f);
    for (int j = 0; j < 5; ++j)
        l.drip ({ d.W * (0.28f + 0.44f * hash (j, 61)), d.L * (0.25f + 0.08f * static_cast<float> (j)), 0.8f * d.H }, fract (t * 0.21f + 0.31f * static_cast<float> (j)), juce::Colour (0xffa8fff0));
    l.dust ({ 0.1f * d.W, 0.05f * d.L, 0.05f * d.H }, { 0.9f * d.W, 0.65f * d.L, 0.7f * d.H }, 34, 0.016f * q.k, juce::Colour (0xff8affdc), 0.7f, { 0.004f, 0.005f, 0.01f });
}

//==============================================================================
// Piscina vazia
struct PoolPlan
{
    float k, rim, lip, lane;
    int lanes;
    explicit PoolPlan (const Dims& d)
    {
        k = d.prop (9.0f, 14.0f, 3.2f);
        rim = 0.70f * d.H;
        lip = juce::jmin (0.42f * k, 0.09f * d.W);
        lanes = juce::jlimit (1, 9, juce::roundToInt (d.W / juce::jmax (1.2f, 2.3f * k)));
        lane = d.W / static_cast<float> (lanes);
    }
};

inline V3 morningSky (V3 dir)
{
    const float up = juce::jmax (0.02f, dir.z), c = NoiseMap::get().h (dir.x / (up + 0.25f) * 0.16f, dir.y / (up + 0.25f) * 0.16f);
    return mix (mix (rgb (0xa8dcf0) * 1.0f, rgb (0x1466d0) * 1.0f, sat (1.7f * up)) * 1.25f, rgb (0xfff6ee) * 1.9f, step (0.60f, 0.86f, c) * 0.75f);
}

inline void backPool (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const PoolPlan q (d);
    const float k = q.k, W = d.W, L = d.L, H = d.H;
    enum { coping = mFirst, chrome, stepMat, blockMat, buoy, ballMat, truss, drain, dryLeaf, upper, rope, lamp };
    auto s = newStage (d);
    auto& m = s.mesh;
    m.quad ({ 0, 0, 0 }, { W, 0, 0 }, { W, d.end, 0 }, { 0, d.end, 0 }, mFloor);
    // Paredes da piscina até a borda; em cima, o salão com janelas corridas.
    const auto ring = [&] (float z0, float z1, int mat) {
        m.quad ({ 0, 0, z0 }, { 0, d.end, z0 }, { 0, d.end, z1 }, { 0, 0, z1 }, mat);
        m.quad ({ W, d.end, z0 }, { W, 0, z0 }, { W, 0, z1 }, { W, d.end, z1 }, mat);
        m.quad ({ 0, 0, z0 }, { W, 0, z0 }, { W, 0, z1 }, { 0, 0, z1 }, mat);
        m.quad ({ 0, d.end, z0 }, { W, d.end, z0 }, { W, d.end, z1 }, { 0, d.end, z1 }, mat);
    };
    ring (0, q.rim, mWalls);
    ring (q.rim, H, upper);
    m.quad ({ 0, 0, H }, { 0, d.end, H }, { W, d.end, H }, { W, 0, H }, mCeiling);
    const float t = 0.09f * k;
    m.boxTo ({ 0, 0, q.rim - t }, { q.lip, d.end, q.rim }, coping);
    m.boxTo ({ W - q.lip, 0, q.rim - t }, { W, d.end, q.rim }, coping);
    m.boxTo ({ 0, 0, q.rim - t }, { W, q.lip * 1.5f, q.rim }, coping);

    // Degraus na frente.
    constexpr int steps = 4;
    const float sw = 0.30f * W, sd = juce::jmin (0.55f * k, 0.03f * L + 0.12f * k), stair = 0.62f * q.rim;
    for (int i = 0; i < steps; ++i)
    {
        const float r = sw * (1.0f - 0.10f * static_cast<float> (i));
        m.boxTo ({ 0.5f * W - r, 0, 0 }, { 0.5f * W + r, sd * static_cast<float> (steps - i), stair * static_cast<float> (i + 1) / static_cast<float> (steps) }, stepMat);
    }
    for (const float side : { -1.0f, 1.0f }) // corrimãos
    {
        const float x = 0.5f * W + side * (sw + 0.12f * k), top = stair + 0.75f * k;
        m.path ({ { x, sd * 4.4f, 0 }, { x, sd * 4.4f, 0.70f * k }, { x, sd * 4.1f, 0.80f * k }, { x, 0.7f * sd, top }, { x, 0.2f * sd, top }, { x, 0.1f * sd, q.rim } }, 0.030f * k, 8, chrome);
    }

    // Blocos de partida numerados.
    for (int i = 0; i < q.lanes; ++i)
    {
        const float x = (static_cast<float> (i) + 0.5f) * q.lane, w = juce::jmin (0.3f * k, 0.32f * q.lane), h = juce::jmin (0.42f * k, 0.6f * (H - q.rim));
        m.boxTo ({ x - w, 0.1f * k, q.rim }, { x + w, q.lip * 1.45f, q.rim + h }, blockMat, static_cast<float> (i + 1));
    }

    // Escadas de inox nas laterais.
    const auto ladder = [&] (bool right, float y) {
        const float in = right ? W - q.lip - 0.07f * k : q.lip + 0.07f * k, out = right ? W - 0.3f * q.lip : 0.3f * q.lip, half = 0.25f * k;
        const float top = juce::jmin (q.rim + 0.62f * k, H - 0.08f * k), bend = 0.8f * top + 0.2f * q.rim;
        for (const float e : { -half, half })
            m.path ({ { out, y + e, q.rim }, { out, y + e, bend }, { mix (out, in, 0.3f), y + e, top }, { mix (out, in, 0.7f), y + e, top }, { in, y + e, bend }, { in, y + e, 0.22f * q.rim } }, 0.026f * k, 8, chrome);
        for (int i = 0; i < 4; ++i)
        {
            const float z = mix (0.3f, 0.86f, static_cast<float> (i) / 3.0f) * q.rim;
            m.boxTo ({ in - 0.05f * k, y - half, z }, { in + 0.05f * k, y + half, z + 0.025f * k }, chrome);
        }
    };
    ladder (false, 0.34f * L);
    ladder (true, 0.27f * L);

    // Boia listrada, bola, corda de raia e folhas secas esquecidas.
    const V3 float0 { 0.10f * W + 0.1f * k, 0.20f * L, 0.52f * k };
    m.grid (32, 10, buoy, [&] (float a, float b) {
        const float w = 6.2831853f * a, z = 6.2831853f * b, c = (0.42f + 0.13f * std::cos (z)) * k, x = c * std::cos (w), y = 0.13f * k * std::sin (z);
        return float0 + V3 { 0.86f * x + 0.30f * y, -0.35f * x + 0.9f * y, 0.96f * c * std::sin (w) };
    });
    m.ball ({ 0.84f * W, 0.17f * L, 0.27f * k }, 0.27f * k, 22, ballMat);
    std::vector<V3> cord;
    juce::Random rnd (21);
    for (int i = 0; i <= 46; ++i)
    {
        const float a = static_cast<float> (i) / 46.0f;
        cord.push_back ({ W * (0.80f + 0.12f * a) + 0.25f * k * std::sin (a * 15.0f), L * (0.36f + 0.16f * a), 0.05f * k });
        m.ball (cord.back(), 0.055f * k, 8, rope, static_cast<float> (i));
    }
    m.path (cord, 0.015f * k, 5, chrome);
    for (int i = 0; i < 110; ++i)
    {
        const float a = rnd.nextFloat() * 6.28f, r = k * (0.05f + 0.05f * rnd.nextFloat());
        const bool pile = i < 65;
        const float px = pile ? 0.04f + 0.16f * rnd.nextFloat() * rnd.nextFloat() : rnd.nextFloat(), py = pile ? 0.02f + 0.16f * rnd.nextFloat() : 0.7f * rnd.nextFloat();
        const V3 c { W * px, L * py, 0.012f + (pile ? 0.05f * k * rnd.nextFloat() : 0.0f) };
        const V3 u { r * std::cos (a), r * std::sin (a), 0.03f * k * rnd.nextFloat() }, w { -0.55f * r * std::sin (a), 0.55f * r * std::cos (a), 0.03f * k * rnd.nextFloat() };
        m.quad (c - u, c + w, c + u, c - w, dryLeaf, rnd.nextFloat());
    }
    m.boxTo ({ 0.5f * W - 0.28f * k, 0.30f * L, 0 }, { 0.5f * W + 0.28f * k, 0.30f * L + 0.56f * k, 0.015f }, drain);

    // Holofotes redondos embutidos, dos que iluminavam a água.
    const auto spot = [&] (V3 c, V3 out) {
        m.tube (c, c + out * (0.05f * k), 0.21f * k, 0.19f * k, 20, chrome, 0, true, true);
        m.tube (c + out * (0.05f * k), c + out * (0.06f * k), 0.15f * k, 0.13f * k, 20, lamp, 0, true, true);
        s.lights.push_back ({ c + out * (0.5f * k), rgb (0x9ff0ff) * (1.6f * k * k), 5.0f * k, 0.03f });
    };
    const float bulbZ = 0.42f * q.rim;
    for (const float e : { -1.0f, 1.0f })
        spot ({ 0.5f * W + e * (sw + 0.5f * (0.5f * W - sw)), 0, bulbZ }, { 0, 1, 0 });
    for (const float y : { 0.22f, 0.46f })
    {
        spot ({ 0, y * L, bulbZ }, { 1, 0, 0 });
        spot ({ W, y * L, bulbZ }, { -1, 0, 0 });
    }

    // Cobertura: tesouras de aço e terças.
    const float gap = juce::jmax (2.2f * k, L / 9.0f), th = juce::jmin (0.34f * k, 0.12f * H), hi = H - 0.04f * k;
    const int cells = juce::jlimit (4, 24, 2 * juce::roundToInt (0.5f * W / (1.5f * th)));
    for (float y = 0.4f * gap; y < d.end; y += gap)
    {
        m.beam ({ 0, y, hi }, { W, y, hi }, 0.032f * k, truss);
        m.beam ({ 0, y, H - th }, { W, y, H - th }, 0.022f * k, truss);
        for (int i = 0; i < cells; ++i)
            m.beam ({ W * static_cast<float> (i) / static_cast<float> (cells), y, (i & 1) != 0 ? H - th : hi }, { W * static_cast<float> (i + 1) / static_cast<float> (cells), y, (i & 1) != 0 ? hi : H - th }, 0.012f * k, truss);
    }
    for (int i = 1; i < 6; ++i)
        m.beam ({ W * static_cast<float> (i) / 6.0f, 0, H - 0.02f * k }, { W * static_cast<float> (i) / 6.0f, d.end, H - 0.02f * k }, 0.02f * k, truss);

    static const Stencil digits (64 * 9, 64, [] (juce::Graphics& c) {
        c.setFont (stencilFont (60.0f));
        for (int i = 0; i < 9; ++i)
            c.drawText (juce::String (i + 1), 64 * i, 0, 64, 64, juce::Justification::centred);
    });
    static const Stencil depth (512, 96, [] (juce::Graphics& c) { c.setFont (stencilFont (92.0f)); c.drawText ("DEEP  3 m", 0, 0, 512, 96, juce::Justification::centred); });

    Look walls, floor, ceiling;
    walls.tile = floor.tile = 0.2f * k;
    walls.tileA = floor.tileA = rgb (0x62b4cc);
    walls.tileB = floor.tileB = rgb (0x3f92b8);
    walls.grout = floor.grout = rgb (0xa4ccd4);
    ceiling.pane = 1.0f * k;
    ceiling.frame = rgb (0xc8d2d6);
    static const std::function<V3 (V3)> sky = morningSky;
    walls.outside = floor.outside = ceiling.outside = &sky;
    const auto p = v.p;
    s.paint = [=, &walls, &floor, &ceiling] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        const bool sideways = std::abs (f.normal.x) > 0.5f;
        const float along = sideways ? f.pos.y : f.pos.x;
        switch (f.mat)
        {
            case mWalls:
            {
                cover (p.walls, f, o, walls);
                // Faixa azul-marinho da linha d'água e marcas de escorrido.
                const float fz = f.cover ({ 0, 0, 1 }), band = sat ((0.10f * k + 0.5f * fz - std::abs (f.pos.z - (q.rim - 0.32f * k))) / fz);
                o.albedo = mix (o.albedo, rgb (0x14406e) * (0.7f + 0.6f * n.h (along, f.pos.z)), 0.9f * band);
                o.albedo = mix (o.albedo, rgb (0x8a7a50) * 0.5f, 0.45f * step (0.55f, 0.85f, n.h (along * 0.35f / k, f.pos.z * 0.07f / k)) * sat (1.2f - f.pos.z / q.rim));
                if (sideways)
                {
                    const float u = (f.pos.y - 0.12f * L) / (2.4f * k);
                    o.albedo = mix (o.albedo, rgb (0xf0f4ea), 0.80f * depth (f.normal.x > 0 ? 1.0f - u : u, 1.0f - (f.pos.z - q.rim + 1.05f * k) / (0.45f * k)));
                }
                break;
            }
            case mFloor:
            {
                cover (p.floor, f, o, floor);
                const float fx = f.cover ({ 1, 0, 0 }), fy = f.cover ({ 0, 1, 0 }), off = std::abs (fract (f.pos.x / q.lane) - 0.5f) * q.lane, end = 5.2f * sd;
                const float line = juce::jmax (sat ((0.13f * k + 0.5f * fx - off) / fx) * sat ((f.pos.y - end) / fy),
                                               sat ((0.5f * k + 0.5f * fx - off) / fx) * sat ((0.13f * k + 0.5f * fy - std::abs (f.pos.y - end)) / fy));
                o.albedo = mix (o.albedo, rgb (0x15406c) * (0.75f + 0.5f * n.h (f.pos.x * 0.8f, f.pos.y * 0.8f)), 0.88f * line);
                o.albedo = mix (o.albedo, rgb (0x6a5a38) * 0.6f, 0.55f * step (0.58f, 0.86f, n.h (f.pos.x * 0.06f / k, f.pos.y * 0.06f / k + 0.3f)));
                if (! soft (p.floor))
                {
                    o.mirror = p.floor == tile || p.floor == glass ? 0.4f : 0.15f;
                    o.blur = 1.0f;
                    puddle (f, o, 0.07f / k, 0.42f);
                    o.ripple = 0.035f;
                }
                break;
            }
            case mCeiling: cover (p.ceiling, f, o, ceiling); if (p.ceiling == glass) o.specular = 0.2f; break;
            case upper:
            {
                const float fa = f.cover (sideways ? V3 { 0, 1, 0 } : V3 { 1, 0, 0 }), fz = f.cover ({ 0, 0, 1 }), z = (f.pos.z - q.rim) / (H - q.rim);
                const float frame = juce::jmax (lines (along, 1.5f * k, 0.10f * k, fa), z < 0.24f || z > 0.90f ? 1.0f : 0.0f, sat ((0.02f * k + fz - std::abs (z - 0.58f) * (H - q.rim)) / fz));
                o.albedo = mix (rgb (0x203038), rgb (0xd8d4c4) * (0.7f + 0.4f * n.h (along * 0.3f, z)), frame);
                o.emission = mix (rgb (0x5fb0d0), rgb (0xfff0cc), sat (0.15f + z * 0.6f)) * (0.6f * (1.0f - frame));
                break;
            }
            case coping: o.albedo = rgb (0xe0d6c0) * ((0.75f + 0.4f * n.h (f.pos.x * 0.3f, f.pos.y * 0.3f)) * (1.0f - 0.5f * lines (f.pos.y + f.pos.x, 0.6f * k, 0.02f * k, f.cover ({ 0, 1, 0 }) + f.cover ({ 1, 0, 0 })))); o.gloss = 0.4f; break;
            case chrome: metal (o, rgb (0xd0dce2), 0.9f); break;
            case truss: o.albedo = rgb (0xd8e0de) * 0.8f; o.gloss = 0.4f; break;
            case stepMat:
                cover (p.floor, f, o, floor);
                if (f.normal.z < 0.5f && fract (f.pos.z * static_cast<float> (steps) / stair - 0.001f) > 0.80f) // borda escura de cada degrau
                    o.albedo = rgb (0x174a7a);
                break;
            case blockMat:
                o.albedo = rgb (0xe8e6dc);
                o.gloss = 0.5f;
                if (f.normal.y > 0.5f)
                    o.albedo = mix (rgb (0x1c5c98), rgb (0xf4f4ea), digits ((juce::jlimit (0.02f, 0.98f, 1.0f - f.u) + f.seed - 1.0f) / 9.0f, 1.0f - f.v));
                break;
            case buoy: o.albedo = fract (f.u * 4.0f) < 0.5f ? rgb (0xe8442c) : rgb (0xf2ece0); o.gloss = 0.7f; o.specular = 0.4f; break;
            case ballMat: { const float w = fract (f.u * 3.0f); o.albedo = w < 0.34f ? rgb (0xf6c02a) : (w < 0.67f ? rgb (0xf2ece0) : rgb (0xe0503a)); o.gloss = 0.85f; o.specular = 0.5f; break; }
            case rope: o.albedo = static_cast<int> (f.seed) % 8 < 4 ? rgb (0xe04a30) : rgb (0xf0ead8); o.gloss = 0.6f; break;
            case lamp: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xd0fbff) * 3.2f; break;
            case drain: o.albedo = rgb (0x3a4448) * (1.0f - 0.9f * lines (f.pos.x, 0.07f * k, 0.035f * k, f.cover ({ 1, 0, 0 }))); o.gloss = 0.6f; break;
            case dryLeaf: o.albedo = mix (rgb (0x8a4a1c), rgb (0xd89a34), f.seed); o.through = 0.4f; break;
            default: break;
        }
    };
    s.sun = true;
    s.sunDirection = norm ({ 0.42f, 0.34f, -0.70f });
    s.sunColour = rgb (0xffe2b0) * 2.4f;
    s.sunHaze = 0.0012f / k;
    s.noShadow = bit (upper) | (p.ceiling == glass ? bit (mCeiling) : 0);
    s.floorMirror = true;
    s.notInFloor = bit (mFloor) | bit (dryLeaf);
    s.lights.push_back ({ { 0.5f * W, 0.30f * L, H * 0.8f }, rgb (0xbfe8f4) * (0.06f * W * W), 1.6f * W, 0 });
    s.skyLight = rgb (0x9ccce0) * 0.36f;
    s.groundLight = rgb (0x68b4cc) * 0.45f;
    s.fog = rgb (0x88bccc) * 0.45f;
    s.fogDensity = 0.09f / L;
    s.occlusion = 0.6f * k;
    const bool open = p.ceiling == glass; // com teto fechado, a luz é a dos holofotes
    s.skyLight = s.skyLight * (open ? 1.0f : 1.5f);
    s.exposure = open ? 0.68f : 0.95f;
    s.bloom = 0.25f;
    s.contrast = 0.4f;
    s.vignette = 0.5f;
    Renderer::draw (g, v, s);
}

inline void livePool (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const PoolPlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    // Reflexos de água que dançam nas paredes, como lembrança da piscina cheia.
    g.setColour (juce::Colour (0xffe8fcff).withAlpha (juce::jmin (0.5f, 0.07f + 0.25f * v.tail + 0.2f * v.hit)));
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 6; ++i)
        {
            const auto w = static_cast<float> (i);
            juce::Path path;
            for (int j = 0; j <= 22; ++j)
            {
                const float y = d.L * (0.02f + 0.55f * static_cast<float> (j) / 22.0f);
                const float z = q.rim * (0.12f + 0.13f * w) + 0.06f * d.H * std::sin (y * 1.7f / q.k + t * 0.8f + 2.1f * w) * std::sin (y * 0.7f / q.k - 0.5f * t + w);
                const Vec3 at { side == 0 ? 0.01 : d.W - 0.01, y, z };
                if (! v.inFront (at))
                    break;
                if (path.isEmpty())
                    path.startNewSubPath (v.project (at));
                else
                    path.lineTo (v.project (at));
            }
            g.strokePath (path, juce::PathStrokeType (1.4f + 0.6f * std::sin (t + w)));
        }
    l.dust ({ 0.1f * d.W, 0.08f * d.L, 0.1f * d.H }, { 0.9f * d.W, 0.62f * d.L, 0.92f * d.H }, 34, 0.008f * q.k, juce::Colour (0xfffff2cc), 0.7f, { 0.006f, 0.006f, -0.006f });
    for (int i = 0; i < 2; ++i)
        l.drip ({ d.W * (0.38f + 0.27f * static_cast<float> (i)), d.L * (0.32f + 0.1f * static_cast<float> (i)), 0.95f * d.H }, fract (t * 0.24f + 0.5f * static_cast<float> (i)), juce::Colour (0xffe0ffff));
}

//==============================================================================
// Lago congelado
struct IcePlan
{
    float k;
    V3 cabin;
    explicit IcePlan (const Dims& d) : k (d.prop (17.0f, 26.0f, 8.0f)), cabin { 0.20f * d.W, 0.20f * d.L, 0 } {}
};

inline V3 auroraSky (V3 dir)
{
    const auto& n = NoiseMap::get();
    const float front = juce::jmax (0.05f, std::abs (dir.y)), az = dir.x / front, up = dir.z / front;
    auto c = mix (rgb (0x1c4a68), rgb (0x050c20), sat (up * 1.15f)) * 0.9f;
    // Estrelas.
    const int ix = floorInt (az * 90.0f), iy = floorInt (up * 90.0f);
    const float star = hash (ix, iy, 6);
    if (star > 0.955f)
    {
        const float dx = fract (az * 90.0f) - 0.2f - 0.6f * hash (ix, iy, 7), dy = fract (up * 90.0f) - 0.2f - 0.6f * hash (ix, iy, 8);
        c += rgb (0xdfeeff) * (sat (1.0f - 42.0f * (dx * dx + dy * dy)) * (star - 0.95f) * 24.0f * sat (up * 5.0f));
    }
    // Cortinas da aurora: borda de baixo ondulada e raios para cima.
    for (int i = 0; i < 3; ++i)
    {
        const auto w = static_cast<float> (i);
        const float base = 0.13f + 0.13f * w + 0.16f * (n.h (az * 0.17f + 0.31f * w, 0.13f + 0.27f * w) - 0.5f) + 0.05f * std::sin (az * (3.1f - 0.6f * w) + 2.0f * w);
        const float h = up - base, ray = 0.35f + 0.9f * n.h (az * (1.1f + 0.3f * w) + 0.2f * h, 0.5f + 0.1f * w), fold = step (0.25f, 0.7f, n.h (az * 0.23f + 0.5f * w, 0.77f));
        if (h > 0)
            c += mix (rgb (0x30ffa0), rgb (0xa050ff), sat (h * 3.4f)) * (0.70f * fade (h * (6.0f - w)) * sat (h * 40.0f) * ray * fold);
    }
    // Lua e montanhas nevadas.
    const float moon = length (V3 { az - 0.42f, up - 0.52f, 0 });
    c += rgb (0xeaf6ff) * (step (0.043f, 0.038f, moon) * 2.2f * (0.75f + 0.4f * n.h (az * 3.0f, up * 3.0f)) + 0.16f * fade (moon * 9.0f));
    const float far = 0.03f + 0.17f * n.h (az * 0.42f + 0.35f, 0.31f) + 0.02f * n.h (az * 2.4f, 0.4f);
    if (up < far)
    {
        const auto slope = n (az * 0.9f + 0.15f, up * 2.2f);
        c = mix (rgb (0x2a5a7a), mix (rgb (0x5a92b4), rgb (0xb8e4f0), sat (0.5f + 0.10f * slope.dx)), sat ((up + 0.05f) / far)) * (0.45f + 0.35f * sat (up / far));
    }
    return c;
}

// Rachaduras: distância às bordas de um mosaico de células irregulares.
inline float crackLines (float x, float y, float w)
{
    const int ix = floorInt (x), iy = floorInt (y);
    float d1 = 9, d2 = 9;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i)
        {
            const float dx = static_cast<float> (ix + i) + 0.1f + 0.8f * hash (ix + i, iy + j, 11) - x, dy = static_cast<float> (iy + j) + 0.1f + 0.8f * hash (ix + i, iy + j, 12) - y, q = dx * dx + dy * dy;
            d2 = juce::jmin (d2, juce::jmax (d1, q));
            d1 = juce::jmin (d1, q);
        }
    return sat (1.0f - (std::sqrt (d2) - std::sqrt (d1)) / w);
}

inline void backIce (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const IcePlan q (d);
    const float k = q.k, W = d.W, L = d.L, H = d.H;
    enum { snow = mFirst, pine, trunk, logs, window, roofSnow, icicle, lantern, post, shard };
    auto s = newStage (d);
    auto& m = s.mesh;
    m.quad ({ -300, -300, 0 }, { W + 300, -300, 0 }, { W + 300, d.end, 0 }, { -300, d.end, 0 }, mFloor);

    // Paredões de gelo lascado: altos perto da câmera, baixando para a frente.
    const auto sideTop = [&] (float y) { return H * juce::jlimit (0.30f, 1.0f, 0.42f + 0.62f * y / L + 0.22f * (noise3 ({ y * 0.35f / k, 3, 1 }) - 0.5f)); };
    for (int side = 0; side < 2; ++side)
        m.grid (40, 12, mWalls, [&] (float u, float z) {
            const float y = mix (-0.12f * L, d.end, u), in = side == 0 ? 1.0f : -1.0f;
            const V3 p { side == 0 ? 0.0f : W, y, z * sideTop (y) };
            const float f = fbm3 (p * (0.42f / k) + V3 { 4, 2, 8 }), chip = noise3 (p * (1.1f / k));
            return p + V3 { in * juce::jmin (0.13f * W, 3.4f * k) * (1.25f * f + 0.3f * chip - 0.30f) * (1.15f - 0.5f * z), 0, z * 0.13f * H * (f - 0.5f) };
        }, static_cast<float> (side), true);
    // Na frente, blocos soltos com um vão no meio.
    juce::Random rnd (31);
    for (int i = 0; i < 26; ++i)
    {
        const float u = static_cast<float> (i) / 25.0f, open = sat (std::abs (2.0f * u - 1.0f) * 1.5f - 0.35f);
        const float h = H * (0.03f + 0.34f * open * (0.5f + 0.5f * rnd.nextFloat())), r = 0.045f * W * (0.7f + 0.6f * rnd.nextFloat()), lean = rnd.nextFloat() - 0.5f, seed = rnd.nextFloat();
        const V3 base { W * u + 0.02f * W * lean, -0.4f * r, -0.05f * h }, top { base.x + 0.5f * r * lean, -0.5f * r, h };
        m.tube (base, top, r, 0.55f * r, 6, mWalls, seed, false, true);
        m.tube (top, top + V3 { 0.2f * r, 0, 0.35f * r }, 0.55f * r, 0.0f, 6, mWalls, seed, false);
    }

    // Teto: abas de gelo que avançam dos lados, com sincelos; o meio fica aberto para a aurora.
    const auto ledge = [&] (float u, int side) { return W * (0.07f + 0.17f * fbm3 ({ mix (0.12f * L, d.end, u) * 0.5f / k, 7.0f * static_cast<float> (side + 1), 2 })) * sat (3.5f * u + 0.15f); };
    for (int side = 0; side < 2; ++side)
        m.grid (30, 3, mCeiling, [&] (float u, float t) {
            const float y = mix (0.12f * L, d.end, u), x = t * ledge (u, side);
            return V3 { side == 0 ? x : W - x, y, H - 0.06f * H * (1.0f - t) * noise3 ({ y / k, x / k, 5 }) + 0.05f * H * t };
        }, 0, true);
    for (int i = 0; i < 90; ++i)
    {
        const float u = rnd.nextFloat(), x = ledge (u, i & 1) * (0.35f + 0.65f * rnd.nextFloat()), len = H * (0.03f + 0.13f * rnd.nextFloat() * rnd.nextFloat());
        const V3 a { (i & 1) == 0 ? x : W - x, mix (0.12f * L, d.end, u), 1.03f * H };
        m.tube (a, a + V3 { 0, 0, -len - 0.05f * H }, 0.022f * len + 0.10f * k, 0.0f, 6, icicle);
    }

    // Neve acumulada no pé das paredes.
    for (int side = 0; side < 2; ++side)
        m.grid (40, 8, snow, [&] (float u, float t) {
            const float y = mix (-0.1f * L, d.end, u), x = t * W * (0.10f + 0.08f * noise3 ({ y * 0.3f / k, 2.0f + static_cast<float> (side), 9 }));
            const float h = k * (1.6f + 1.0f * noise3 ({ y * 0.5f / k, 6, 4 })) * juce::square (1.0f - t) * (0.8f + 0.4f * noise3 ({ x / k, y / k, 1 })) - 0.03f;
            return V3 { side == 0 ? x : W - x, y, h };
        });

    // Pinheiros nevados.
    const auto tree = [&] (float x, float y, float h) {
        m.tube ({ x, y, 0 }, { x, y, 0.25f * h }, 0.035f * h, 0.03f * h, 7, trunk);
        for (int i = 0; i < 7; ++i)
        {
            const float t = static_cast<float> (i) / 7.0f, r = 0.27f * h * (1.0f - 0.86f * t);
            m.lathe ({ x, y, h * (0.14f + 0.72f * t) }, { { 0.1f * r, 0.05f * h }, { r, -0.055f * h }, { 0.62f * r, 0.055f * h }, { 0.22f * r, 0.17f * h }, { 0.0f, 0.23f * h } }, 11, pine, 1, 1, hash (i, static_cast<int> (x * 10.0f)));
        }
    };
    for (int i = 0; i < 16; ++i)
    {
        const float e = 0.03f + 0.14f * rnd.nextFloat(), y = L * (0.015f + 0.032f * static_cast<float> (i)), x = i % 2 == 0 ? e * W : W - e * W, h = juce::jmin (0.5f * W, k * (3.0f + 2.8f * rnd.nextFloat()));
        if (length (V3 { x - q.cabin.x, y - q.cabin.y, 0 }) > 3.4f * k)
            tree (x, y, h);
    }

    // Cabana com luz acesa, píer e lampião.
    {
        const float cx = q.cabin.x, cy = q.cabin.y, hx = 1.7f * k, hy = 1.4f * k, h = 1.75f * k, a = -0.35f, c = std::cos (a), n = std::sin (a), base = 0.35f * k;
        const auto at = [&] (float x, float y, float z) { return V3 { cx + x * c - y * n, cy + x * n + y * c, base + z }; };
        m.box ({ cx, cy, 0 }, hx + 0.35f * k, hy + 0.5f * k, base, logs, a, 2);
        m.box ({ cx, cy, base }, hx, hy, h, logs, a);
        for (const float e : { -1.0f, 1.0f })
        {
            const float ex = 1.2f * hx, ey = e * 1.34f * hy;
            m.quad (at (-ex, ey, 0.88f * h), at (ex, ey, 0.88f * h), at (ex, 0, 1.75f * h), at (-ex, 0, 1.75f * h), post);
            m.quad (at (-ex, ey, 1.02f * h), at (ex, ey, 1.02f * h), at (ex, 0, 1.90f * h), at (-ex, 0, 1.90f * h), roofSnow);
            m.quad (at (-ex, ey, 0.86f * h), at (ex, ey, 0.86f * h), at (ex, ey, 1.02f * h), at (-ex, ey, 1.02f * h), roofSnow);
            for (const float x : { -ex, ex })
                m.quad (at (x, ey, 0.86f * h), at (x, 0, 1.73f * h), at (x, 0, 1.90f * h), at (x, ey, 1.02f * h), roofSnow);
            const auto nrm = norm (at (e, 0, 0) - at (0, 0, 0));
            const int i = m.vert (at (e * hx, -hy, h), nrm);
            m.vert (at (e * hx, hy, h), nrm);
            m.vert (at (e * hx, 0, 1.78f * h), nrm);
            m.tri (i, i + 1, i + 2, logs);
        }
        for (const float x : { -0.62f, 0.62f })
            m.quad (at ((x - 0.26f) * hx, hy + 0.02f * k, 0.38f * h), at ((x + 0.26f) * hx, hy + 0.02f * k, 0.38f * h), at ((x + 0.26f) * hx, hy + 0.02f * k, 0.78f * h), at ((x - 0.26f) * hx, hy + 0.02f * k, 0.78f * h), window);
        m.quad (at (-0.20f * hx, hy + 0.02f * k, 0), at (0.20f * hx, hy + 0.02f * k, 0), at (0.20f * hx, hy + 0.02f * k, 0.8f * h), at (-0.20f * hx, hy + 0.02f * k, 0.8f * h), trunk);
        m.quad (at (hx + 0.02f * k, 0.40f * hy, 0.38f * h), at (hx + 0.02f * k, -0.40f * hy, 0.38f * h), at (hx + 0.02f * k, -0.40f * hy, 0.80f * h), at (hx + 0.02f * k, 0.40f * hy, 0.80f * h), window);
        m.box (at (-0.55f * hx, -0.3f * hy, 1.2f * h), 0.22f * k, 0.22f * k, h, post, a);
        s.lights.push_back ({ at (0, hy + 0.9f * k, 0.7f * h), rgb (0xff9a40) * (7.0f * k * k), 7.5f * k, 0.010f });
        s.lights.push_back ({ at (hx + 0.9f * k, 0, 0.7f * h), rgb (0xff9a40) * (5.5f * k * k), 6.5f * k, 0.008f });
        const float px = cx + 1.5f * k, py = cy + 2.0f * k;
        for (int i = 0; i < 13; ++i)
            m.box ({ px + 0.28f * k * static_cast<float> (i), py + 0.03f * k * static_cast<float> (i), 0.34f * k }, 0.125f * k, 0.55f * k, 0.06f * k, logs, 0.1f, 3.0f + hash (i, 9));
        for (int i = 0; i < 3; ++i)
            for (const float e : { -0.5f, 0.5f })
            {
                const V3 foot { px + 1.6f * k * static_cast<float> (i), py + e * k + 0.16f * k * static_cast<float> (i), -0.1f };
                m.tube (foot, { foot.x, foot.y, 0.62f * k }, 0.07f * k, 0.06f * k, 7, trunk);
            }
        const V3 lamp { px + 3.35f * k, py + 0.75f * k, 0 };
        m.tube (lamp, lamp + V3 { 0, 0, 1.7f * k }, 0.05f * k, 0.04f * k, 7, trunk);
        m.beam (lamp + V3 { 0, 0, 1.66f * k }, lamp + V3 { 0.35f * k, 0, 1.66f * k }, 0.025f * k, trunk);
        m.box (lamp + V3 { 0.3f * k, 0, 1.28f * k }, 0.09f * k, 0.09f * k, 0.24f * k, lantern);
        s.lights.push_back ({ lamp + V3 { 0.3f * k, 0.1f * k, 1.35f * k }, rgb (0xffa850) * (3.0f * k * k), 6.0f * k, 0.02f });
    }
    // Lascas de gelo fincadas na beira direita.
    for (int i = 0; i < 16; ++i)
    {
        const float x = W * (0.80f + 0.13f * rnd.nextFloat()), y = L * (0.12f + 0.40f * rnd.nextFloat()), h = k * (0.8f + 2.3f * rnd.nextFloat() * rnd.nextFloat()), seed = rnd.nextFloat();
        const float lx = rnd.nextFloat() - 0.7f, ly = 0.6f * (rnd.nextFloat() - 0.5f);
        const V3 a { x, y, -0.1f }, dir = norm (V3 { lx, ly, 1.7f });
        m.tube (a, a + dir * (0.75f * h), 0.20f * h, 0.17f * h, 5, shard, seed, false);
        m.tube (a + dir * (0.75f * h), a + dir * h + V3 { 0.05f * h, 0, 0 }, 0.17f * h, 0.0f, 5, shard, seed, false);
    }

    Look look;
    look.tint = { 0.80f, 0.92f, 1.05f };
    look.pane = 2.2f * k;
    look.brick = 2.2f * k;
    look.plank = 0.5f * k;
    look.tile = 1.0f * k;
    static const std::function<V3 (V3)> sky = auroraSky;
    look.outside = &sky;
    const auto ice = [k] (const Fragment& f, Surface& o, float bright) {
        const auto& n = NoiseMap::get();
        const float u = std::abs (f.normal.x) > std::abs (f.normal.y) ? f.pos.y : f.pos.x;
        const auto a = n (u * 0.05f / k, f.pos.z * 0.09f / k), b = n (u * 0.4f / k, f.pos.z * 0.16f / k);
        const float rim = 1.0f - sat (dot (f.normal, f.view)), facet = hash (floorInt (f.normal.x * 24.0f), floorInt (f.normal.y * 24.0f), floorInt (f.normal.z * 24.0f));
        const float cap = step (0.55f, 0.85f, f.normal.z + 0.25f * (b.h - 0.5f));
        o.albedo = mix (mix (rgb (0x2f7ba4), rgb (0xa8dcec), sat (0.75f * a.h + 0.35f * b.h - 0.1f)) * 0.8f, rgb (0xe6f2fa), cap);
        o.emission = mix (rgb (0x0a4a78), rgb (0x4fc4e0), sat (0.25f * facet + 0.6f * b.h * rim)) * (bright * (1.0f - cap) * (0.16f + 0.30f * facet * a.h + 0.25f * rim * rim));
        o.normal = norm (o.normal + V3 { b.dx * 0.10f, b.dx * 0.10f, b.dy * 0.12f });
        o.gloss = 0.86f;
        o.specular = 0.6f;
        o.through = 0.35f;
    };
    const auto p = v.p;
    s.paint = [=, &look] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        const auto surface = [&] (int material) {
            ice (f, o, 1.0f);
            if (material == glass)
                return;
            const auto base = o;
            cover (material, f, o, look);
            const float frost = juce::jmax (step (0.5f, 0.8f, f.normal.z), 0.75f * step (0.58f, 0.75f, n.h (f.pos.y * 0.06f / k, f.pos.z * 0.09f / k)));
            o.albedo = mix (o.albedo, base.albedo, frost);
            o.emission = o.emission * 0.4f + base.emission * (0.25f + 0.6f * frost);
        };
        switch (f.mat)
        {
            case mWalls: surface (p.walls); break;
            case mCeiling: surface (p.ceiling); break;
            case icicle: ice (f, o, 1.4f); o.emission += rgb (0x60d8e8) * 0.10f; break;
            case shard: ice (f, o, 2.0f + 2.0f * f.seed); break;
            case mFloor:
            {
                const float x = f.pos.x / k, y = f.pos.y / k, fw = f.cover ({ 0, 1, 0 }) / k;
                const auto a = n (x * 0.045f, y * 0.045f), b = n (x * 0.31f, y * 0.31f);
                const float wx = x + 0.7f * (a.h - 0.5f), wy = y + 0.7f * (b.h - 0.5f), close = sat (1.5f - 0.5f * fw);
                const float big = close * crackLines (wx * 0.16f, wy * 0.16f, 0.022f + 0.35f * fw), small = close * crackLines (wx * 0.55f + 3.0f, wy * 0.55f, 0.035f + 0.6f * fw) * step (0.42f, 0.62f, a.h);
                // A mesma rachadura mais funda, deslocada pelo olhar: dá espessura ao gelo.
                const float deep = close * crackLines ((wx - 0.5f * f.view.x) * 0.16f, (wy - 0.5f * f.view.y) * 0.16f, 0.07f + 0.35f * fw);
                const float drift = step (0.60f, 0.74f, a.h + 0.18f * (b.h - 0.5f));
                if (p.floor == tile || p.floor == glass)
                {
                    o.albedo = mix (rgb (0x0d3450), rgb (0x2f7c98), b.h * 0.6f + 0.3f * a.h);
                    o.emission = rgb (0x0f5a78) * (0.10f + 0.16f * deep);
                }
                else
                {
                    cover (p.floor, f, o, look);
                    o.albedo = mix (o.albedo, rgb (0x4f9ab8), 0.35f);
                }
                o.albedo = mix (o.albedo, rgb (0xd8f0fa), sat (0.85f * big + 0.45f * small));
                o.emission += rgb (0x70c8e0) * (0.10f * big);
                o.normal = norm (V3 { b.dx * 0.03f, b.dy * 0.03f, 1.0f });
                o.gloss = 0.93f;
                o.specular = 0.7f * (1.0f - 0.8f * drift);
                o.mirror = (soft (p.floor) ? 0.25f : 0.85f) * (1.0f - drift);
                o.blur = 0.25f + 0.5f * b.h;
                o.ripple = 0.05f;
                o.albedo = mix (o.albedo, rgb (0xdcecf8) * (0.8f + 0.3f * b.h), drift);
                break;
            }
            case snow: case roofSnow:
            {
                const auto b = n (f.pos.x * 0.35f / k, f.pos.y * 0.35f / k);
                o.albedo = rgb (0xdeecf8) * (0.85f + 0.25f * b.h);
                o.normal = norm (o.normal + V3 { b.dx * 0.10f, b.dy * 0.10f, 0 });
                o.specular = 0.1f;
                o.through = 0.2f;
                break;
            }
            case pine:
                o.albedo = mix (rgb (0x1a4238), rgb (0xdcecf6), 0.92f * step (0.20f, 0.55f, f.normal.z + 0.6f * (n.h (f.u * 2.0f + f.seed, f.v) - 0.5f)));
                o.specular = 0.05f;
                o.emission = rgb (0x2a7a78) * (0.55f * sat (0.55f - f.normal.z)); // por baixo dos galhos, o claro da neve
                break;
            case trunk: o.albedo = rgb (0x4a3224); break;
            case post: o.albedo = rgb (0x6a5a50) * (0.6f + 0.7f * n.h (f.pos.x, f.pos.z * 2.0f)); break;
            case logs:
            {
                const float r = fract (f.pos.z / (0.24f * k)) * 2.0f - 1.0f;
                o.albedo = mix (rgb (0x54331f), rgb (0x8a5a34), n.h (f.pos.x * 0.8f, f.pos.z * 3.0f)) * (f.seed >= 2.0f ? 0.9f : 0.65f + 0.45f * std::sqrt (juce::jmax (0.0f, 1.0f - r * r)));
                if (f.seed < 2.0f)
                    o.normal = norm (o.normal + V3 { 0, 0, 0.8f * r });
                if (f.normal.z > 0.7f)
                    o.albedo = mix (o.albedo, rgb (0xdcecf6), 0.6f);
                break;
            }
            case window:
            {
                const bool bar = std::abs (f.u - 0.5f) < 0.04f || std::abs (f.v - 0.5f) < 0.05f || f.u < 0.06f || f.u > 0.94f || f.v < 0.07f || f.v > 0.93f;
                o.albedo = rgb (0x3a2416);
                if (! bar)
                    o.emission = rgb (0xffb050) * (2.6f + 1.4f * f.v);
                break;
            }
            case lantern: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xffc068) * 5.0f; break;
            default: break;
        }
    };
    s.background = auroraSky;
    s.sun = true; // a lua, vinda da frente e do alto
    s.sunDirection = norm ({ -0.38f, 0.62f, -0.62f });
    s.sunColour = rgb (0xa8d0ff) * 0.95f;
    s.noShadow = bit (mWalls) | bit (mCeiling) | bit (icicle) | bit (mFloor);
    s.floorMirror = true;
    s.notInFloor = bit (mFloor);
    s.skyLight = rgb (0x4fb0a8) * 0.42f;
    s.groundLight = rgb (0x2a6a90) * 0.30f;
    s.fog = rgb (0x3f88a4) * 0.5f;
    s.fogDensity = 0.20f / L;
    s.fogTop = 0.5f * H;
    s.occlusion = 0.9f * k;
    s.exposure = 0.95f;
    s.bloom = 0.35f;
    s.contrast = 0.35f;
    s.vignette = 0.55f;
    Renderer::draw (g, v, s);
}

inline void liveIce (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const IcePlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    // Aurora: manchas altas e macias que correm devagar pelo céu.
    const auto horizon = v.project ({ 0.5 * d.W, 0, 0 });
    const float unit = v.bounds.getWidth();
    for (int i = 0; i < 9; ++i)
    {
        const float a = static_cast<float> (i) / 8.0f, x = horizon.x + unit * (a - 0.5f) * 0.62f + 0.02f * unit * std::sin (t * 0.23f + 3.0f * a);
        const float y = horizon.y - unit * (0.21f + 0.035f * std::sin (t * 0.17f + 5.0f * a) + 0.02f * std::sin (9.0f * a - 0.3f * t));
        const float beat = 0.5f + 0.5f * std::sin (t * (0.5f + 0.13f * static_cast<float> (i % 4)) + 2.4f * static_cast<float> (i));
        l.glow ({ x, y }, 0.022f * unit, 0.085f * unit, juce::Colour (i % 3 == 1 ? 0xffa070ff : 0xff50ffb0), (0.04f + 0.10f * beat) * (1.0f + 1.8f * v.tail) + 0.12f * v.hit);
    }
    l.glowAt ({ q.cabin.x, q.cabin.y + 1.6f * q.k, 1.3f * q.k }, 2.0f * q.k, juce::Colour (0xffffb060), 0.12f + 0.04f * std::sin (t * 7.0f) * std::sin (t * 3.1f) + 0.25f * v.tail);
    l.dust ({ 0, 0.05f * d.L, 0 }, { d.W, 0.76f * d.L, 0.7f * d.H }, 70, 0.022f * q.k, juce::Colour (0xffeaf6ff), 0.9f, { 0.010f, 0.004f, -0.035f });
}

//==============================================================================
// Galpão
struct WarehousePlan
{
    float k, bay, lampZ;
    int bays;
    explicit WarehousePlan (const Dims& d)
    {
        k = d.prop (13.0f, 18.0f, 6.5f);
        bays = juce::jlimit (3, 9, juce::roundToInt (d.L / (3.2f * k)));
        bay = d.L / static_cast<float> (bays);
        lampZ = 0.70f * d.H;
    }
    float lampY (int i) const { return bay * (static_cast<float> (i) + 0.5f); }
    int lamps() const { return juce::jmin (bays, 5); }
};

inline V3 duskSky (V3 dir)
{
    const float up = sat (dir.z * 1.3f), c = NoiseMap::get().h (dir.x * 0.3f, dir.z * 0.5f);
    return mix (rgb (0xffa860), rgb (0x5a7ea8), up) * (0.9f + 0.7f * c);
}

inline void backWarehouse (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const WarehousePlan q (d);
    const float k = q.k, W = d.W, L = d.L, H = d.H;
    enum { steel = mFirst, truss, shutter, crate, carton, barrel, cone, shade, bulb, pane, outside, rackPost, rackBeam, pallet, crane, hook, pipe, tarp, drop };
    auto s = newStage (d);
    auto& m = s.mesh;
    m.quad ({ 0, 0, 0 }, { W, 0, 0 }, { W, d.end, 0 }, { 0, d.end, 0 }, mFloor);

    // Portão de enrolar, entreaberto.
    const float dw = juce::jmin (0.21f * W, 2.4f * k), dh = juce::jmin (0.62f * H, 3.7f * k), gap = 0.27f * dh, x0 = 0.5f * W - dw, x1 = 0.5f * W + dw;
    frontWithOpening (m, d, x0, x1, 0, dh);
    m.quad ({ x0, -0.12f * k, gap }, { x1, -0.12f * k, gap }, { x1, -0.12f * k, dh }, { x0, -0.12f * k, dh }, shutter);
    m.boxTo ({ x0, -0.16f * k, gap - 0.09f * k }, { x1, -0.08f * k, gap }, steel);
    m.boxTo ({ x0 - 0.2f * k, 0, dh }, { x1 + 0.2f * k, 0.55f * k, dh + 0.55f * k }, steel);
    for (const float x : { x0, x1 })
        m.boxTo ({ x - 0.09f * k, 0, 0 }, { x + 0.09f * k, 0.14f * k, dh }, steel);
    m.quad ({ x0 - 3 * k, -6 * k, 0 }, { x1 + 3 * k, -6 * k, 0 }, { x1 + 3 * k, 0, 0 }, { x0 - 3 * k, 0, 0 }, outside);
    s.lights.push_back ({ { 0.5f * W, 0.7f * k, 0.45f * gap }, rgb (0x9fd4ff) * (5.5f * k * k), 9.0f * k, 0.008f });

    // Parede direita cheia; na esquerda, fita de janelas altas.
    const float w0 = 0.60f * H, w1 = 0.80f * H;
    m.quad ({ W, d.end, 0 }, { W, 0, 0 }, { W, 0, H }, { W, d.end, H }, mWalls);
    m.quad ({ 0, 0, 0 }, { 0, d.end, 0 }, { 0, d.end, w0 }, { 0, 0, w0 }, mWalls);
    m.quad ({ 0, 0, w1 }, { 0, d.end, w1 }, { 0, d.end, H }, { 0, 0, H }, mWalls);
    m.quad ({ 0, 0, w0 }, { 0, d.end, w0 }, { 0, d.end, w1 }, { 0, 0, w1 }, pane);
    m.quad ({ 0, d.end, 0 }, { W, d.end, 0 }, { W, d.end, H }, { 0, d.end, H }, mWalls);

    // Telhado com claraboias: entre as tesouras, duas aberturas por vão.
    const float sky0 = 0.20f * W, sky1 = 0.40f * W, sky2 = 0.60f * W, sky3 = 0.80f * W;
    const auto roof = [&] (float xa, float xb, float ya, float yb) { m.quad ({ xa, ya, H }, { xa, yb, H }, { xb, yb, H }, { xb, ya, H }, mCeiling); };
    roof (0, sky0, 0, d.end);
    roof (sky1, sky2, 0, d.end);
    roof (sky3, W, 0, d.end);
    for (float y = 0; y < d.end; y += q.bay)
        for (const auto x : { sky0, sky2 })
        {
            const float ya = y + 0.26f * q.bay, yb = y + 0.74f * q.bay;
            roof (x, x + 0.20f * W, y, ya);
            roof (x, x + 0.20f * W, yb, y + q.bay);
            m.quad ({ x, ya, H + 0.03f }, { x, yb, H + 0.03f }, { x + 0.2f * W, yb, H + 0.03f }, { x + 0.2f * W, ya, H + 0.03f }, pane, 1);
        }

    // Pilares em I, tesouras e terças.
    const float th = 0.10f * H, hi = H - 0.05f * k, lo = H - th - 0.05f * k;
    const int cells = juce::jlimit (6, 20, 2 * juce::roundToInt (0.5f * W / (1.5f * th)));
    for (int i = 0; static_cast<float> (i) * q.bay < d.end; ++i)
    {
        const float y = juce::jmax (0.12f * k, static_cast<float> (i) * q.bay);
        for (int side = 0; side < 2; ++side)
        {
            const float in = side == 0 ? 1.0f : -1.0f, x = side == 0 ? 0.0f : W, f = 0.16f * k;
            const auto slab = [&] (float a, float b, float half) { m.boxTo ({ juce::jmin (x + in * a, x + in * b), y - half, 0 }, { juce::jmax (x + in * a, x + in * b), y + half, hi }, steel); };
            slab (0.02f * k, 0.07f * k, f);
            slab (0.07f * k, 0.36f * k, 0.025f * k);
            slab (0.36f * k, 0.41f * k, f);
            m.boxTo ({ x + (in > 0 ? 0.0f : -0.55f * k), y - 0.27f * k, 0 }, { x + (in > 0 ? 0.55f * k : 0.0f), y + 0.27f * k, 0.12f * k }, steel);
        }
        m.beam ({ 0, y, hi }, { W, y, hi }, 0.055f * k, truss);
        m.beam ({ 0, y, lo }, { W, y, lo }, 0.045f * k, truss);
        for (int c = 0; c < cells; ++c)
            m.beam ({ W * static_cast<float> (c) / static_cast<float> (cells), y, (c & 1) != 0 ? lo : hi }, { W * static_cast<float> (c + 1) / static_cast<float> (cells), y, (c & 1) != 0 ? hi : lo }, 0.024f * k, truss);
    }
    for (const float x : { 0.1f, 0.2f, 0.4f, 0.5f, 0.6f, 0.8f, 0.9f })
        m.beam ({ x * W, 0, H - 0.04f * k }, { x * W, d.end, H - 0.04f * k }, 0.035f * k, truss);
    for (int side = 0; side < 2; ++side) // trilho da ponte rolante
    {
        const float x = side == 0 ? 0.48f * k : W - 0.48f * k;
        m.beam ({ x, 0, 0.845f * H }, { x, d.end, 0.845f * H }, 0.09f * k, steel);
    }
    const float craneY = 1.5f * q.bay, craneZ = 0.845f * H + 0.10f * k;
    m.boxTo ({ 0.4f * k, craneY - 0.12f * k, craneZ }, { W - 0.4f * k, craneY + 0.12f * k, craneZ + 0.42f * k }, crane);
    const float hx = 0.72f * W, hz = craneZ - 0.24f * H;
    m.boxTo ({ hx - 0.32f * k, craneY - 0.25f * k, craneZ - 0.16f * k }, { hx + 0.32f * k, craneY + 0.25f * k, craneZ + 0.05f * k }, steel);
    for (const float e : { -0.05f, 0.05f })
        m.tube ({ hx + e * k, craneY, craneZ }, { hx + e * k, craneY, hz }, 0.013f * k, 0.013f * k, 5, steel);
    m.box ({ hx, craneY, hz - 0.22f * k }, 0.12f * k, 0.07f * k, 0.24f * k, hook);
    {
        std::vector<V3> bend;
        for (int i = 0; i <= 10; ++i)
        {
            const float a = 1.5f - 4.4f * static_cast<float> (i) / 10.0f;
            bend.push_back ({ hx + 0.13f * k * std::cos (a), craneY, hz - 0.37f * k + 0.13f * k * std::sin (a) });
        }
        m.path (bend, 0.032f * k, 7, hook);
    }

    // Porta-paletes à direita, com caixas.
    juce::Random rnd (907);
    const auto heap = [&] (V3 at, float width, float deep, float tall) {
        m.boxTo ({ at.x - 0.5f * deep, at.y - 0.5f * width, at.z }, { at.x + 0.5f * deep, at.y + 0.5f * width, at.z + 0.09f * k }, pallet, rnd.nextFloat());
        const int kind = rnd.nextInt (4), rows = juce::jmax (1, juce::roundToInt (tall / (0.42f * k)));
        const float z0 = at.z + 0.09f * k;
        if (kind == 0)
            m.box ({ at.x, at.y, z0 }, 0.46f * deep, 0.44f * width, tall * 0.92f, crate, 0, rnd.nextFloat());
        else if (kind == 1)
            m.box ({ at.x, at.y, z0 }, 0.46f * deep, 0.46f * width, tall * 0.8f, tarp, 0.03f, rnd.nextFloat());
        else
            for (int r = 0; r < rows; ++r)
                for (int c = 0; c < 2; ++c)
                    if (r + 1 < rows || rnd.nextFloat() < 0.65f)
                        m.box ({ at.x, at.y + (static_cast<float> (c) - 0.5f) * 0.47f * width, z0 + tall * static_cast<float> (r) / static_cast<float> (rows) }, 0.42f * deep, 0.225f * width, 0.97f * tall / static_cast<float> (rows), carton, 0.08f * (rnd.nextFloat() - 0.5f), rnd.nextFloat());
    };
    const float deep = juce::jmin (1.05f * k, 0.10f * W), rx = W - 0.5f * k - 0.5f * deep, level = juce::jmin (1.35f * k, 0.235f * H);
    const int racks = juce::jmax (2, juce::roundToInt (0.62f * L / (2.4f * k)));
    const float rack = 0.62f * L / static_cast<float> (racks);
    for (int i = 0; i <= racks; ++i)
        for (const float e : { -0.5f, 0.5f })
            m.box ({ rx + e * deep, 0.03f * L + rack * static_cast<float> (i), 0 }, 0.04f * k, 0.05f * k, 3.25f * level, rackPost);
    for (int z = 1; z <= 3; ++z)
        for (const float e : { -0.5f, 0.5f })
            m.boxTo ({ rx + e * deep - 0.03f * k, 0.03f * L, level * static_cast<float> (z) - 0.13f * k }, { rx + e * deep + 0.03f * k, 0.65f * L, level * static_cast<float> (z) }, rackBeam);
    for (int i = 0; i < racks; ++i)
        for (int z = 0; z < 4; ++z)
            for (int c = 0; c < 2; ++c)
                if (rnd.nextFloat() < (z == 3 ? 0.55f : 0.88f))
                    heap ({ rx, 0.03f * L + rack * (static_cast<float> (i) + 0.27f + 0.46f * static_cast<float> (c)), level * static_cast<float> (z) + 0.01f }, 0.43f * rack, 0.95f * deep, level * (0.45f + 0.25f * rnd.nextFloat()));

    // Caixotes, tambores e cones à esquerda.
    const float lx = juce::jmin (1.25f * k, 0.12f * W);
    const auto stack = [&] (float y, float size, int tall) {
        for (int i = 0; i < tall; ++i)
            m.box ({ lx + 0.07f * size * (hash (i, 71) - 0.5f), y, 1.01f * size * static_cast<float> (i) }, 0.5f * size, 0.5f * size, size, crate, 0.35f * (hash (i, static_cast<int> (y * 9.0f)) - 0.5f), 0.2f + 0.7f * hash (i, 73));
    };
    stack (0.05f * L, 1.25f * k, 2);
    stack (0.05f * L + 1.45f * k, 1.15f * k, 1);
    stack (0.30f * L, 1.35f * k, 2);
    stack (0.30f * L + 1.55f * k, 1.0f * k, 1);
    stack (0.52f * L, 1.2f * k, 3);
    const auto drum = [&] (float x, float y, float seed) {
        const float r = 0.29f * k, h = 0.88f * k;
        std::vector<juce::Point<float>> prof { { 0, 0 }, { r, 0 } };
        for (int i = 1; i < 12; ++i)
            prof.push_back ({ r * (i % 4 == 0 ? 1.05f : 1.0f), h * static_cast<float> (i) / 12.0f });
        prof.insert (prof.end(), { { 1.03f * r, h }, { 0.93f * r, h }, { 0.92f * r, 0.97f * h }, { 0, 0.97f * h } });
        m.lathe ({ x, y, 0 }, prof, 22, barrel, 1, 1, seed);
    };
    for (int i = 0; i < 5; ++i)
        drum (lx + 0.62f * k * static_cast<float> (i % 2) - 0.2f * k, 0.19f * L + 0.60f * k * static_cast<float> (i / 2) + 0.2f * k * static_cast<float> (i % 2), hash (i, 81));
    const auto pylon = [&] (float x, float y) {
        m.box ({ x, y, 0 }, 0.19f * k, 0.19f * k, 0.035f * k, cone, 0.4f, 1);
        m.lathe ({ x, y, 0.03f * k }, { { 0.145f * k, 0 }, { 0.03f * k, 0.52f * k }, { 0, 0.53f * k } }, 18, cone);
    };
    pylon (0.24f * W, 0.13f * L);
    pylon (0.755f * W, 0.10f * L);
    pylon (0.225f * W, 0.42f * L);

    // Luminárias industriais: uma fileira no meio.
    for (int i = 0; i < q.lamps(); ++i)
    {
        const float r = 0.36f * k;
        for (const float x : { 0.33f * W, 0.67f * W })
        {
            const V3 at { x, q.lampY (i), q.lampZ };
            m.tube (at + V3 { 0, 0, 0.30f * k }, { at.x, at.y, H }, 0.012f * k, 0.012f * k, 5, steel);
            m.lathe (at, { { 0.96f * r, 0.0f }, { r, 0.0f }, { 0.9f * r, 0.09f * k }, { 0.5f * r, 0.21f * k }, { 0.2f * r, 0.25f * k }, { 0.18f * r, 0.36f * k }, { 0, 0.37f * k } }, 20, shade);
            m.ball (at + V3 { 0, 0, 0.03f * k }, 0.13f * k, 12, bulb);
            if (i < 4)
                s.lights.push_back ({ at + V3 { 0, 0, -0.12f * k }, rgb (0xffb468) * (5.2f * k * k), 7.0f * k, i < 3 ? 0.006f : 0.0f });
        }
    }
    // Tubulação na parede esquerda.
    for (int i = 0; i < 2; ++i)
    {
        const float z = 0.50f * H + 0.24f * k * static_cast<float> (i);
        m.tube ({ 0.5f * k, 0, z }, { 0.5f * k, d.end, z }, 0.085f * k, 0.085f * k, 10, pipe, static_cast<float> (i));
    }

    static const Stencil number (256, 256, [] (juce::Graphics& c) { c.setFont (stencilFont (250.0f)); c.drawText ("07", 0, 0, 256, 256, juce::Justification::centred); });
    static const Stencil fragile (256, 128, [] (juce::Graphics& c) {
        c.setFont (stencilFont (54.0f));
        c.drawText ("FRAGILE", 6, 8, 244, 60, juce::Justification::centred);
        c.fillRect (20, 78, 216, 5);
        c.setFont (stencilFont (28.0f));
        c.drawText ("HANDLE WITH BASS", 0, 88, 256, 36, juce::Justification::centred);
    });

    Look look;
    look.brick = 1.5f * juce::jmin (1.6f, k);
    look.plank = 0.24f * k;
    look.tile = 0.5f * k;
    look.pane = 1.3f * k;
    look.frame = rgb (0x2c3438);
    look.tint = { 0.86f, 0.90f, 0.94f };
    static const std::function<V3 (V3)> sky = duskSky;
    look.outside = &sky;
    const auto p = v.p;
    s.paint = [=, &look] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        const auto planks = [&] (V3 a, V3 b) { // tábuas de caixote com moldura
            const float t = f.v * 5.0f, joint = juce::jmin (fract (t), 1.0f - fract (t)), rim = juce::jmin (juce::jmin (f.u, 1.0f - f.u), juce::jmin (f.v, 1.0f - f.v)), diag = std::abs (f.u - f.v) * 0.7071f;
            const bool frame = rim < 0.11f || diag < 0.055f;
            const float g2 = n.h ((frame ? f.u + f.v : f.u) * 0.5f + f.seed, t * 0.9f + f.seed * 7.0f), r = hash (floorInt (t), static_cast<int> (f.seed * 99.0f));
            o.albedo = mix (a, b, 0.6f * g2 + 0.4f * r) * (frame ? 1.15f : 0.80f * (joint < 0.05f ? 0.35f : 1.0f));
            if ((rim > 0.10f && rim < 0.125f) || (! (rim < 0.11f) && diag > 0.05f && diag < 0.068f))
                o.albedo = o.albedo * 0.45f; // sombra da moldura
            o.gloss = 0.2f;
        };
        switch (f.mat)
        {
            case mWalls:
            {
                cover (p.walls, f, o, look);
                // Rodapé pintado e fuligem subindo.
                const float along = std::abs (f.normal.x) > 0.5f ? f.pos.y : f.pos.x, fz = f.cover ({ 0, 0, 1 }), top = 1.15f * k;
                const float paint = sat ((top + 0.03f * k * n.h (along, 0.2f) - f.pos.z) / fz) * step (0.30f, 0.42f, n.h (along * 0.55f / k, f.pos.z * 0.6f / k));
                o.albedo = mix (o.albedo, rgb (0x2d5f68) * (0.7f + 0.5f * n.h (along * 0.2f, f.pos.z)), 0.8f * paint);
                if (f.normal.y > 0.5f && std::abs (f.pos.x - 0.5f * W) < dw + 0.62f * k && f.pos.z < dh + 0.35f * k) // faixa zebrada em volta do portão
                {
                    const float stripe = lines (f.pos.x + f.pos.z, 0.56f * k, 0.28f * k, f.cover ({ 1, 0, 0 }) + fz);
                    o.albedo = mix (rgb (0x1c1c1c), rgb (0xf0b020), stripe) * (0.65f + 0.5f * n.h (f.pos.x * 0.6f, f.pos.z * 0.6f));
                }
                o.albedo = o.albedo * (0.70f + 0.45f * n.h (along * 0.06f / k, f.pos.z * 0.02f / k));
                break;
            }
            case mFloor:
            {
                cover (p.floor, f, o, look);
                const float fx = f.cover ({ 1, 0, 0 }), fy = f.cover ({ 0, 1, 0 }), wear = step (0.34f, 0.46f, n.h (f.pos.x * 0.35f / k, f.pos.y * 0.35f / k));
                const float side = std::abs (f.pos.x - 0.5f * W), off = std::abs (side - 0.285f * W);
                const float line = sat ((0.06f * k + 0.5f * fx - off) / fx) * sat ((f.pos.y - 0.9f * k) / fy);
                o.albedo = mix (o.albedo, rgb (0xf2b024) * 0.85f, 0.85f * line * wear);
                if (f.pos.y < 0.9f * k && side < 0.285f * W + 0.06f * k)
                    o.albedo = mix (o.albedo, mix (rgb (0x1a1a1a), rgb (0xf0b020), lines (f.pos.x + f.pos.y, 0.7f * k, 0.35f * k, fx + fy)), 0.8f * wear);
                o.albedo = o.albedo * (1.0f - 0.60f * step (0.66f, 0.80f, n.h (f.pos.x * 0.12f / k + 0.4f, f.pos.y * 0.12f / k))); // óleo
                if (! soft (p.floor))
                {
                    o.mirror = 0.22f;
                    o.blur = 1.0f;
                    puddle (f, o, 0.075f / k, 0.36f);
                    o.ripple = 0.03f;
                }
                break;
            }
            case mCeiling:
                cover (p.ceiling, f, o, look);
                o.albedo = o.albedo * (0.55f + 0.45f * std::abs (std::sin (f.pos.x * 9.0f / k)) * sat (1.4f - f.cover ({ 1, 0, 0 }) * 5.0f / k));
                o.emission = o.emission * 0.5f;
                break;
            case pane:
            {
                const float a = f.seed > 0 ? f.pos.x : f.pos.z, b = f.pos.y, fa = f.cover (f.seed > 0 ? V3 { 1, 0, 0 } : V3 { 0, 0, 1 }), fb = f.cover ({ 0, 1, 0 });
                const float bar = juce::jmax (lines (a, 0.65f * k, 0.05f * k, fa), lines (b, 0.8f * k, 0.05f * k, fb)), dirt = n.h (a * 0.3f / k, b * 0.3f / k);
                const float r = hash (floorInt (a / (0.65f * k) + 0.5f), floorInt (b / (0.8f * k) + 0.5f), 4);
                o.albedo = rgb (0x20282c);
                o.emission = duskSky (-f.view) * ((f.seed > 0 ? 1.15f : 0.62f) * (1.0f - bar) * (0.45f + 0.75f * dirt) * (r > 0.9f ? 0.25f : 0.8f + 0.3f * r));
                break;
            }
            case outside: o.albedo = rgb (0x9fb4c0); o.emission = rgb (0xb8e0ff) * 0.9f; break;
            case shutter:
            {
                const float slat = 0.16f * k, t = fract (f.pos.z / slat), rust = step (0.60f, 0.85f, n.h (f.pos.x * 0.35f / k, f.pos.z * 0.09f / k));
                o.albedo = mix (rgb (0x4f7f8c), rgb (0x8a4a2a), 0.65f * rust) * (0.65f + 0.45f * t);
                const float nu = (0.5f * W + 0.95f * k - f.pos.x) / (1.9f * k), nv = (f.pos.z - gap - 0.18f * (dh - gap)) / (0.68f * (dh - gap));
                o.albedo = mix (o.albedo, rgb (0xf0ead8) * 0.9f, 0.85f * number (1.0f - nu, 1.0f - nv) * (0.75f + 0.25f * t));
                o.normal = norm (V3 { 0, 1.0f, 0.9f * (t - 0.4f) });
                o.gloss = 0.5f;
                o.specular = 0.4f;
                break;
            }
            case steel: o.albedo = mix (rgb (0x39545c), rgb (0x7a4428), 0.7f * step (0.62f, 0.82f, n.h (f.pos.y * 0.3f + f.pos.x * 0.3f, f.pos.z * 0.15f))); o.gloss = 0.5f; o.specular = 0.35f; break;
            case truss: o.albedo = rgb (0x40545c); o.gloss = 0.5f; o.specular = 0.3f; break;
            case crane:
            {
                const bool end = f.pos.x < 1.3f * k || f.pos.x > W - 1.3f * k;
                o.albedo = end && fract ((f.pos.x + f.pos.z) / (0.5f * k)) < 0.5f ? rgb (0x1c1c1c) : rgb (0xf0a818) * (0.75f + 0.4f * n.h (f.pos.x * 0.3f, f.pos.z));
                o.gloss = 0.6f;
                o.specular = 0.4f;
                break;
            }
            case hook: o.albedo = rgb (0xe8a020); o.gloss = 0.7f; o.specular = 0.5f; break;
            case rackPost: o.albedo = rgb (0x1f5fb0) * (0.8f + 0.4f * n.h (f.pos.y, f.pos.z)) * (fract (f.pos.z / (0.12f * k)) < 0.25f ? 0.5f : 1.0f); o.gloss = 0.5f; break;
            case rackBeam: o.albedo = rgb (0xf07020) * (0.85f + 0.3f * n.h (f.pos.y * 0.4f, 0.1f)); o.gloss = 0.5f; break;
            case pallet: o.albedo = rgb (0xa87c4c) * (std::abs (f.normal.z) < 0.5f && fract (f.u * 3.0f + 0.1f) > 0.2f && f.v > 0.25f && f.v < 0.7f ? 0.2f : 0.9f); break;
            case crate:
                planks (rgb (0x7a5028), rgb (0xc89458));
                if (std::abs (f.normal.z) < 0.5f && f.seed > 0.35f)
                    o.albedo = mix (o.albedo, rgb (0x2a1a10), 0.75f * fragile ((0.8f - f.u) / 0.6f, (0.80f - f.v) / 0.30f));
                break;
            case carton:
            {
                const float tape = std::abs (f.u - 0.5f) < 0.055f ? 1.0f : 0.0f;
                o.albedo = mix (mix (rgb (0xa87848), rgb (0xd0a470), f.seed), rgb (0xe0c890), 0.6f * tape) * (0.8f + 0.3f * n.h (f.u * 0.3f + f.seed, f.v * 0.3f));
                if (f.u > 0.62f && f.u < 0.88f && f.v > 0.2f && f.v < 0.45f && std::abs (f.normal.z) < 0.5f)
                    o.albedo = rgb (0xe8e4d8);
                break;
            }
            case tarp:
            {
                const float fold = n.h (f.u * 0.9f + f.seed, f.v * 0.2f);
                o.albedo = mix (rgb (0x1f6a6a), rgb (0x3fa098), fold);
                o.normal = norm (o.normal + V3 { fold - 0.5f, 0.5f * (fold - 0.5f), 0.2f });
                o.gloss = 0.6f;
                o.specular = 0.4f;
                break;
            }
            case barrel:
            {
                const auto paint = f.seed < 0.35f ? rgb (0x2a6cb0) : (f.seed < 0.7f ? rgb (0xc83c28) : rgb (0xe0a828));
                o.albedo = mix (paint, rgb (0x70402a), 0.7f * step (0.58f, 0.75f, n.h (f.u * 0.8f + f.seed, f.v * 0.5f))) * (0.8f + 0.3f * n.h (f.u, f.v));
                o.gloss = 0.7f;
                o.specular = 0.6f;
                break;
            }
            case cone:
                o.albedo = f.seed > 0 ? rgb (0x2a2a2a) : ((f.v > 0.22f && f.v < 0.36f) || (f.v > 0.10f && f.v < 0.15f) ? rgb (0xf4f0e8) : rgb (0xff5a18));
                o.emission = o.albedo * 0.05f;
                o.gloss = 0.6f;
                break;
            case shade: o.albedo = rgb (0x2c5c50); o.emission = rgb (0xffc078) * (f.normal.z < -0.2f ? 0.8f : 0.0f); o.gloss = 0.8f; o.specular = 0.6f; break;
            case bulb: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xffd8a0) * 6.0f; break;
            case pipe: o.albedo = (f.seed > 0 ? rgb (0xb03c28) : rgb (0x5c7a80)) * (0.7f + 0.5f * n.h (f.pos.y * 0.3f, f.u)); o.gloss = 0.7f; o.specular = 0.5f; break;
            default: break;
        }
    };
    s.background = duskSky;
    s.sun = true;
    s.sunDirection = norm ({ 0.34f, 0.12f, -0.80f });
    s.sunColour = rgb (0xffb878) * 2.6f;
    s.sunHaze = 0.0038f / k;
    s.noShadow = bit (pane) | bit (outside);
    s.floorMirror = true;
    s.notInFloor = bit (mFloor);
    s.skyLight = rgb (0x6aa4c4) * 0.66f;
    s.groundLight = rgb (0x7aa0b4) * 0.62f;
    s.fog = rgb (0x5a8494) * 0.32f;
    s.fogDensity = 0.28f / L;
    s.occlusion = 0.8f * k;
    s.exposure = 0.95f;
    s.bloom = 0.32f;
    s.contrast = 0.45f;
    s.vignette = 0.55f;
    s.shadows = rgb (0x08202a) * 0.35f;
    Renderer::draw (g, v, s);
}

inline void liveWarehouse (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const WarehousePlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    for (int i = 0; i < q.lamps(); ++i)
        for (int side = 0; side < 2; ++side)
        {
            const float faulty = i == 1 && side == 1 && fract (t * 0.23f) > 0.93f ? 0.2f : 1.0f; // uma lâmpada que pisca
            l.glowAt ({ (side == 0 ? 0.33f : 0.67f) * d.W, q.lampY (i), q.lampZ }, 0.8f * q.k, juce::Colour (0xffffb868), faulty * (0.12f + 0.03f * std::sin (t * 2.1f + 1.3f * static_cast<float> (i)) + 0.32f * v.tail + 0.35f * v.hit));
        }
    for (int i = 0; i < 4; ++i) // névoa rasteira no portão
    {
        const float a = fract (0.25f * static_cast<float> (i) + 0.025f * t);
        l.glowAt ({ d.W * (0.36f + 0.28f * a), 0.8f * q.k, 0.35f * q.k }, 1.3f * q.k, juce::Colour (0xffb8e0ff), 0.16f * std::sin (3.1416f * a), 0.35f);
    }
    l.dust ({ 0.15f * d.W, 0.05f * d.L, 0.05f * d.H }, { 0.85f * d.W, 0.66f * d.L, 0.9f * d.H }, 60, 0.012f * q.k, juce::Colour (0xffffdca8), 0.8f, { 0.005f, 0.004f, -0.007f });
}

//==============================================================================
// Estufa
struct GreenPlan
{
    float k, eave, bay, bed, bedTop;
    int bays;
    const Dims d;
    explicit GreenPlan (const Dims& dims) : d (dims)
    {
        k = d.prop (4.6f, 8.0f, 3.6f);
        eave = 0.66f * d.H;
        bays = juce::jlimit (3, 12, juce::roundToInt (d.L / (1.35f * k)));
        bay = d.L / static_cast<float> (bays);
        bed = juce::jmin (0.95f * k, 0.21f * d.W);
        bedTop = 0.42f * k;
    }
    float roof (float x) const { return mix (d.H, eave, std::abs (2.0f * x / d.W - 1.0f)); }
    static constexpr int bulbs = 26;
    V3 bulb (int i) const // cordão de luzes em zigue-zague de um lado ao outro
    {
        const float t = static_cast<float> (i) / static_cast<float> (bulbs - 1), y = d.L * (0.06f + 0.72f * t), w = 6.5f * t;
        const float x = std::abs (fract (0.5f * w) * 2.0f - 1.0f), sag = fract (w);
        return { d.W * mix (0.12f, 0.88f, x), y, eave * 1.02f - 0.42f * k * 4.0f * sag * (1.0f - sag) * 0.6f };
    }
};

inline V3 gardenView (V3 dir)
{
    const auto& n = NoiseMap::get();
    const float front = juce::jmax (0.08f, std::abs (dir.y)), az = dir.x / front, up = dir.z / front;
    auto c = mix (mix (rgb (0xffc070) * 1.4f, rgb (0xe89a98) * 0.9f, sat (up * 2.4f)), rgb (0x3a86b8) * 0.9f, sat (up * 1.7f - 0.22f));
    c += rgb (0xffc890) * (0.45f * step (0.5f, 0.8f, n.h (az * 0.13f, up * 0.35f)) * sat (up * 3.0f));
    const float d2 = (az + 0.28f) * (az + 0.28f) + (up - 0.20f) * (up - 0.20f);
    c += rgb (0xffe0a0) * (2.6f * fade (d2 * 60.0f) + 0.45f * fade (d2 * 8.0f)); // sol baixo
    // Copas de árvores desfocadas, em duas camadas.
    const float far = 0.05f + 0.20f * n.h (az * 0.35f + 0.2f, 0.63f), close = -0.02f + 0.24f * n.h (az * 0.55f + 0.7f, 0.21f);
    c = mix (c, rgb (0x86a458) * (0.5f + 0.5f * n.h (az * 0.8f, up * 0.8f)), step (far + 0.03f, far - 0.03f, up));
    return mix (c, mix (rgb (0x2c5630), rgb (0x7c9c40), n.h (az * 1.3f, up * 1.3f)) * 0.55f, step (close + 0.02f, close - 0.02f, up));
}

inline void backGreenhouse (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const GreenPlan q (d);
    const float k = q.k, W = d.W, L = d.L, H = d.H, eave = q.eave, bed = q.bed;
    enum { iron = mFirst, plank, soil, leaf, stalk, petal, pot, bulb, can, rope };
    auto s = newStage (d);
    auto& m = s.mesh;
    m.quad ({ 0, 0, 0 }, { W, 0, 0 }, { W, d.end, 0 }, { 0, d.end, 0 }, mFloor);
    // Paredes até o beiral, frontão e duas águas de telhado.
    m.quad ({ 0, 0, 0 }, { 0, d.end, 0 }, { 0, d.end, eave }, { 0, 0, eave }, mWalls);
    m.quad ({ W, d.end, 0 }, { W, 0, 0 }, { W, 0, eave }, { W, d.end, eave }, mWalls);
    for (const float y : { 0.0f, d.end })
    {
        m.quad ({ 0, y, 0 }, { W, y, 0 }, { W, y, eave }, { 0, y, eave }, mWalls);
        const V3 nrm { 0, y > 0 ? -1.0f : 1.0f, 0 };
        const int i = m.vert ({ 0, y, eave }, nrm);
        m.vert ({ W, y, eave }, nrm);
        m.vert ({ 0.5f * W, y, H }, nrm);
        m.tri (i, i + 1, i + 2, mWalls);
    }
    m.quad ({ 0, 0, eave }, { 0, d.end, eave }, { 0.5f * W, d.end, H }, { 0.5f * W, 0, H }, mCeiling);
    m.quad ({ W, d.end, eave }, { W, 0, eave }, { 0.5f * W, 0, H }, { 0.5f * W, d.end, H }, mCeiling);

    // Ferragem branca: pórticos, terças, cumeeira e mãos-francesas curvas.
    const float thick = 0.032f * k;
    for (int i = 0; static_cast<float> (i) * q.bay < d.end; ++i)
    {
        const float y = juce::jmax (0.03f * k, static_cast<float> (i) * q.bay);
        for (int side = 0; side < 2; ++side)
        {
            const float x = side == 0 ? 0.03f * k : W - 0.03f * k, in = side == 0 ? 1.0f : -1.0f;
            m.beam ({ x, y, 0 }, { x, y, eave }, thick, iron);
            m.beam ({ x, y, eave }, { 0.5f * W, y, H - 0.03f * k }, thick, iron);
            const float r = juce::jmin (0.20f * W, 0.32f * eave);
            V3 last { x, y, eave - r };
            for (int j = 1; j <= 7; ++j)
            {
                const float a = 1.5708f * static_cast<float> (j) / 7.0f;
                const V3 p { x + in * r * (1.0f - std::cos (a)), y, eave - r + (q.roof (r) - eave + r) * std::sin (a) };
                m.tube (last, p, 0.016f * k, 0.016f * k, 6, iron);
                last = p;
            }
        }
    }
    for (const float t : { 0.0f, 0.5f, 1.0f })
        for (const float x : { 0.5f * t * W, W - 0.5f * t * W })
            m.beam ({ x, 0, q.roof (x) - 0.03f * k }, { x, d.end, q.roof (x) - 0.03f * k }, 0.75f * thick, iron);
    // Porta dupla com bandeira em leque.
    {
        const float hw = juce::jmin (0.62f * k, 0.22f * W), dz = juce::jmin (1.95f * k, 0.82f * eave), y = 0.05f * k;
        for (const float x : { -1.0f, 0.0f, 1.0f })
            m.beam ({ 0.5f * W + x * hw, y, 0 }, { 0.5f * W + x * hw, y, dz }, 1.1f * thick, iron);
        for (const float z : { 0.03f, 0.30f, 0.65f, 1.0f })
            m.beam ({ 0.5f * W - hw, y, z * dz }, { 0.5f * W + hw, y, z * dz }, 0.9f * thick, iron);
        const float r = juce::jmin (hw, 0.9f * (H - dz));
        for (int j = 0; j < 12; ++j)
        {
            const float a = 3.1416f * static_cast<float> (j) / 12.0f, b = 3.1416f * static_cast<float> (j + 1) / 12.0f;
            m.beam ({ 0.5f * W + hw * std::cos (a), y, dz + r * std::sin (a) }, { 0.5f * W + hw * std::cos (b), y, dz + r * std::sin (b) }, thick, iron);
            if (j % 3 == 0 && j > 0)
                m.beam ({ 0.5f * W, y, dz }, { 0.5f * W + hw * std::cos (a), y, dz + r * std::sin (a) }, 0.6f * thick, iron);
        }
    }

    // Canteiros altos de madeira dos dois lados.
    const float bedEnd = d.end;
    for (int side = 0; side < 2; ++side)
    {
        const float a = side == 0 ? 0.0f : W - bed, b = a + bed, face = side == 0 ? b : a;
        m.boxTo ({ a, 0.10f * k, 0 }, { b, bedEnd, q.bedTop }, plank);
        m.boxTo ({ juce::jmin (face, face + (side == 0 ? 1.0f : -1.0f) * 0.05f * k), 0.10f * k, q.bedTop - 0.02f * k }, { juce::jmax (face, face + (side == 0 ? 1.0f : -1.0f) * 0.05f * k), bedEnd, q.bedTop + 0.04f * k }, plank, 1);
        m.quad ({ a, 0.12f * k, q.bedTop + 0.01f }, { b, 0.12f * k, q.bedTop + 0.01f }, { b, bedEnd, q.bedTop + 0.01f }, { a, bedEnd, q.bedTop + 0.01f }, soil);
    }

    // Uma folha: lâmina dobrada na nervura, que nasce em "at" e cai com o peso.
    juce::Random rnd (4242);
    const auto blade = [&] (V3 at, V3 out, float length, float width, float lift, float droop, int steps, int mat, float seed) {
        const V3 side = norm (cross (out, { 0, 0, 1 }));
        V3 p = at, dir = norm (out + V3 { 0, 0, lift });
        const float part = length / static_cast<float> (steps);
        int previous = -1;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = static_cast<float> (i) / static_cast<float> (steps), w = width * std::sin (3.1416f * std::pow (0.04f + 0.96f * t, 0.75f)) + 0.02f * width;
            const auto up = norm (cross (side, dir));
            const V3 nrm = up.z < 0 ? -up : up;
            const int row = m.vert (p - side * w + nrm * (0.28f * w), norm (nrm + side * 0.45f), 0, t);
            m.vert (p, nrm, 0.5f, t);
            m.vert (p + side * w + nrm * (0.28f * w), norm (nrm - side * 0.45f), 1, t);
            if (previous >= 0)
                for (int j = 0; j < 2; ++j)
                {
                    m.tri (previous + j, previous + j + 1, row + j + 1, mat, seed);
                    m.tri (previous + j, row + j + 1, row + j, mat, seed);
                }
            previous = row;
            p += dir * part;
            dir = norm (dir + V3 { 0, 0, -droop / static_cast<float> (steps) });
        }
    };
    const auto around = [] (float a) { return V3 { std::cos (a), std::sin (a), 0 }; };
    // Tipos: 0 folhagem larga, 1 samambaia, 2 moita, 3 flores altas, 4 capim.
    const auto plant = [&] (V3 at, int kind, float size) {
        const float turn = 6.28f * rnd.nextFloat(), seed = 0.15f + 0.7f * rnd.nextFloat();
        const auto tint = [&] { return juce::jlimit (0.0f, 1.0f, seed + 0.25f * (rnd.nextFloat() - 0.5f)); };
        if (kind == 0)
            for (int i = 0; i < 9; ++i)
            {
                const float a = turn + 2.4f * static_cast<float> (i), t = static_cast<float> (i) / 9.0f;
                const auto o = around (a);
                const V3 tip = at + o * (0.22f * size * (0.4f + t)) + V3 { 0, 0, size * (0.75f - 0.45f * t) };
                m.tube (at, tip, 0.014f * size, 0.010f * size, 4, stalk);
                blade (tip, o, 0.55f * size, 0.17f * size, 0.35f, 1.6f, 5, leaf, tint());
            }
        else if (kind == 1)
            for (int i = 0; i < 11; ++i)
            {
                const float a = turn + 0.571f * static_cast<float> (i);
                const auto o = around (a);
                const V3 side = around (a + 1.5708f);
                V3 p = at, dir = norm (o + V3 { 0, 0, 1.5f + 0.5f * rnd.nextFloat() });
                const float shade = tint();
                for (int j = 0; j < 15; ++j)
                {
                    const float t = static_cast<float> (j) / 15.0f, w = size * 0.20f * std::sin (3.1416f * (0.12f + 0.86f * t));
                    const V3 next = p + dir * (0.069f * size);
                    for (const float e : { -1.0f, 1.0f })
                    {
                        const V3 tip = p + side * (e * w) + dir * (0.35f * w) + V3 { 0, 0, -0.15f * w };
                        const V3 nrm = norm (cross (side, dir));
                        const int n0 = m.vert (p, nrm.z < 0 ? -nrm : nrm, 0.5f, t);
                        m.vert (next - dir * (0.012f * size), nrm.z < 0 ? -nrm : nrm, 0.5f, t);
                        m.vert (tip, nrm.z < 0 ? -nrm : nrm, 0.5f + 0.5f * e, t);
                        m.tri (n0, n0 + 1, n0 + 2, leaf, shade);
                    }
                    p = next;
                    dir = norm (dir + V3 { 0, 0, -0.145f });
                }
            }
        else if (kind == 2)
            for (int i = 0; i < 46; ++i)
            {
                const float z = rnd.nextFloat(), a = 6.28f * rnd.nextFloat();
                const auto o = around (a);
                blade (at + o * (0.30f * size * std::sqrt (juce::jmax (0.0f, 1.0f - z * z))) + V3 { 0, 0, 0.12f * size + 0.62f * size * z }, o, 0.22f * size, 0.065f * size, 0.7f * z, 0.9f, 3, leaf, tint());
            }
        else if (kind == 3)
            for (int i = 0; i < 8; ++i)
            {
                const auto o = around (turn + 2.4f * static_cast<float> (i));
                const float h = size * (0.55f + 0.5f * rnd.nextFloat());
                const V3 tip = at + o * (0.20f * size * rnd.nextFloat()) + V3 { 0, 0, h };
                m.tube (at + o * (0.05f * size), tip, 0.010f * size, 0.008f * size, 4, stalk);
                blade (mix (at, tip, 0.4f), o, 0.30f * size, 0.05f * size, 0.6f, 1.2f, 3, leaf, tint());
                const float colour = 1.0f + static_cast<float> (static_cast<int> (seed * 5.0f)) + 0.9f * rnd.nextFloat();
                for (int j = 0; j < 7; ++j)
                    blade (tip, around (0.898f * static_cast<float> (j)), 0.12f * size, 0.04f * size, 0.5f, 0.8f, 2, petal, colour);
                m.ball (tip + V3 { 0, 0, 0.015f * size }, 0.03f * size, 6, petal, 0);
            }
        else
            for (int i = 0; i < 16; ++i)
                blade (at + around (0.7f * static_cast<float> (i)) * (0.05f * size), around (turn + 2.4f * static_cast<float> (i)), size * (0.6f + 0.4f * rnd.nextFloat()), 0.022f * size, 1.6f, 2.0f, 5, leaf, tint());
    };
    // Canteiros: plantas altas junto ao vidro, baixas na beira do caminho.
    const float visible = 0.80f * L;
    const int rows = juce::jlimit (6, 26, juce::roundToInt (visible / (0.42f * k)));
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < rows; ++i)
        {
            const float y = 0.25f * k + (visible - 0.25f * k) * (static_cast<float> (i) + 0.25f + 0.5f * rnd.nextFloat()) / static_cast<float> (rows);
            const float wall = side == 0 ? 0.0f : W, in = side == 0 ? 1.0f : -1.0f;
            const int tall[5] { 0, 1, 3, 0, 4 }, low[5] { 2, 1, 2, 3, 2 };
            plant ({ wall + in * 0.33f * bed, y, q.bedTop }, tall[(i + 2 * side) % 5], k * (0.85f + 0.35f * rnd.nextFloat()));
            plant ({ wall + in * (0.72f + 0.12f * rnd.nextFloat()) * bed, y + 0.12f * k, q.bedTop }, low[(i * 2 + side) % 5], k * (0.42f + 0.16f * rnd.nextFloat()));
        }

    // Bananeiras em vasos de barro, perto da porta.
    const auto vase = [&] (V3 at, float r, float h) { m.lathe (at, { { 0, 0 }, { 0.68f * r, 0 }, { 0.95f * r, 0.80f * h }, { 1.08f * r, 0.80f * h }, { 1.08f * r, h }, { 0.92f * r, h }, { 0.90f * r, 0.9f * h }, { 0, 0.9f * h } }, 20, pot); };
    for (const float e : { -1.0f, 1.0f })
    {
        const V3 at { 0.5f * W + e * juce::jmin (0.29f * W, 0.5f * W - bed - 0.35f * k), 0.42f * k, 0 };
        vase (at, 0.27f * k, 0.46f * k);
        const V3 crown = at + V3 { -0.04f * e * k, 0, 1.15f * k };
        m.tube (at + V3 { 0, 0, 0.3f * k }, crown, 0.055f * k, 0.035f * k, 8, stalk);
        for (int i = 0; i < 9; ++i)
            blade (crown - V3 { 0, 0, 0.05f * k * static_cast<float> (i % 3) }, around (2.4f * static_cast<float> (i) + e), k * (0.75f + 0.25f * hash (i, 5)), 0.15f * k, 1.15f, 2.3f, 7, leaf, 0.35f + 0.4f * hash (i, 6));
    }
    // Vasinhos no chão e regador.
    for (int i = 0; i < 6; ++i)
    {
        const bool left = i % 2 == 0;
        const V3 at { left ? bed + 0.22f * k : W - bed - 0.22f * k, L * (0.16f + 0.085f * static_cast<float> (i)), 0 };
        vase (at, 0.12f * k, 0.20f * k);
        plant (at + V3 { 0, 0, 0.18f * k }, i % 3 == 0 ? 3 : (i % 3 == 1 ? 1 : 2), 0.42f * k);
    }
    {
        const V3 at { W - bed - 0.38f * k, 0.13f * L, 0 };
        m.lathe (at, { { 0, 0 }, { 0.14f * k, 0 }, { 0.13f * k, 0.24f * k }, { 0.09f * k, 0.28f * k }, { 0, 0.27f * k } }, 18, can);
        m.tube (at + V3 { -0.12f * k, 0, 0.06f * k }, at + V3 { -0.34f * k, 0, 0.30f * k }, 0.022f * k, 0.016f * k, 8, can);
        m.tube (at + V3 { -0.33f * k, 0, 0.29f * k }, at + V3 { -0.38f * k, 0, 0.33f * k }, 0.02f * k, 0.05f * k, 10, can, 0, true, true);
        std::vector<V3> arc;
        for (int i = 0; i <= 8; ++i)
            arc.push_back (at + V3 { 0.13f * k * std::cos (0.3927f * static_cast<float> (i) - 0.6f) + 0.03f * k, 0, 0.24f * k + 0.16f * k * std::sin (0.3927f * static_cast<float> (i) - 0.6f) });
        m.path (arc, 0.012f * k, 6, can);
    }

    // Cestos pendurados com ramos que caem.
    for (int i = 0; i < 6; ++i)
    {
        const bool left = i % 2 == 0;
        const float y = L * (0.10f + 0.115f * static_cast<float> (i)), x = left ? 0.25f * W : 0.75f * W, top = q.roof (x) - 0.05f * k, z = top - juce::jmin (0.55f * k, 0.22f * H);
        m.lathe ({ x, y, z - 0.16f * k }, { { 0, 0 }, { 0.10f * k, 0.02f * k }, { 0.18f * k, 0.14f * k }, { 0.17f * k, 0.16f * k }, { 0, 0.15f * k } }, 14, pot);
        for (int j = 0; j < 3; ++j)
            m.tube (V3 { x, y, z } + around (2.09f * static_cast<float> (j)) * (0.17f * k), { x, y, top }, 0.005f * k, 0.005f * k, 4, rope);
        for (int j = 0; j < 22; ++j)
        {
            const auto o = around (2.4f * static_cast<float> (j));
            const V3 at = V3 { x, y, z } + o * (0.13f * k);
            blade (at, o, k * (0.24f + 0.10f * rnd.nextFloat()), 0.045f * k, 0.8f, 2.4f, 4, leaf, 0.3f + 0.6f * rnd.nextFloat());
            if (j % 2 == 0) // ramo pendente
            {
                const float drop = k * (0.25f + 0.45f * rnd.nextFloat());
                for (int l = 0; l < 6; ++l)
                {
                    const float t = static_cast<float> (l) / 6.0f;
                    blade (at + o * (0.07f * k) + V3 { 0, 0, -drop * t }, around (2.4f * static_cast<float> (j + l * 3)), 0.09f * k, 0.026f * k, 0.1f, 1.4f, 2, leaf, 0.45f + 0.4f * t);
                }
            }
            if (j % 5 == 0)
                m.ball (at + o * (0.12f * k) + V3 { 0, 0, 0.06f * k }, 0.03f * k, 7, petal, 1.0f + static_cast<float> (i % 5));
        }
    }
    // Trepadeira na cumeeira e nos beirais.
    for (int i = 0; i < 260; ++i)
    {
        const float y = 0.78f * L * rnd.nextFloat(), pick = rnd.nextFloat(), drop = rnd.nextFloat() * rnd.nextFloat() * 0.38f * k;
        const float x = pick < 0.45f ? 0.5f * W + 0.10f * k * (rnd.nextFloat() - 0.5f) : (pick < 0.72f ? 0.06f * k : W - 0.06f * k);
        const float a = 6.28f * rnd.nextFloat();
        blade ({ x, y, q.roof (x) - 0.05f * k - drop }, around (a), k * (0.12f + 0.07f * rnd.nextFloat()), 0.045f * k, 0.1f, 1.2f, 2, leaf, 0.2f + 0.6f * rnd.nextFloat());
    }

    // Cordão de luzes.
    for (int i = 0; i < GreenPlan::bulbs; ++i)
    {
        const auto at = q.bulb (i);
        if (i > 0)
            m.tube (q.bulb (i - 1) + V3 { 0, 0, 0.05f * k }, at + V3 { 0, 0, 0.05f * k }, 0.006f * k, 0.006f * k, 4, rope);
        m.ball (at, 0.035f * k, 8, bulb, 0, 1.25f);
        if (i % 5 == 2)
            s.lights.push_back ({ at, rgb (0xffc070) * (0.55f * k * k), 3.0f * k, 0.004f });
    }

    Look look;
    look.pane = 0.62f * k;
    look.frame = rgb (0xdfe6dc);
    look.brick = 1.25f * k;
    look.tile = 0.32f * k;
    look.tileA = rgb (0xc08a5a);
    look.tileB = rgb (0xa8683e);
    look.grout = rgb (0x7a6a4c);
    look.plank = 0.17f * k;
    static const std::function<V3 (V3)> view = gardenView;
    look.outside = &view;
    const auto p = v.p;
    s.paint = [=, &look] (const Fragment& f, Surface& o) {
        const auto& n = NoiseMap::get();
        switch (f.mat)
        {
            case mWalls: cover (p.walls, f, o, look); break;
            case mCeiling: cover (p.ceiling, f, o, look); if (p.ceiling == glass) o.specular = 0.25f; break;
            case mFloor:
            {
                cover (p.floor, f, o, look);
                const float edge = juce::jmin (f.pos.x - bed, W - bed - f.pos.x) / k;
                const float green = step (0.52f, 0.72f, n.h (f.pos.x * 0.30f / k, f.pos.y * 0.30f / k) + 0.22f * sat (1.0f - 2.2f * edge) + 0.10f * (n.h (f.pos.x * 1.9f / k, f.pos.y * 1.9f / k) - 0.5f));
                o.albedo = mix (o.albedo, mix (rgb (0x3c5c22), rgb (0x7c9a34), n.h (f.pos.x * 1.1f / k, f.pos.y * 1.1f / k)), 0.72f * green);
                o.specular *= 1.0f - green;
                if (! soft (p.floor))
                {
                    puddle (f, o, 0.16f / k, 0.29f, 1.0f - green);
                    o.ripple = 0.03f;
                }
                break;
            }
            case iron: o.albedo = mix (rgb (0xe6ece2), rgb (0x8a5a38), 0.5f * step (0.66f, 0.85f, n.h (f.pos.y * 0.5f + f.pos.x * 0.5f, f.pos.z * 0.4f))); o.gloss = 0.6f; o.specular = 0.35f; break;
            case plank:
            {
                const float row = f.pos.z / (0.14f * k), t = fract (row);
                const auto a = n (f.pos.y * 0.25f / k + 0.3f * static_cast<float> (floorInt (row)), row * 0.6f);
                o.albedo = mix (rgb (0x6a4426), rgb (0xb07c48), a.h) * (f.seed > 0 || (t > 0.07f && t < 0.95f) ? 0.95f : 0.35f);
                if (lines (f.pos.y, 1.3f * k, 0.09f * k, f.cover ({ 0, 1, 0 })) > 0.5f && f.seed < 0.5f)
                    o.albedo = o.albedo * 0.72f;
                o.gloss = 0.3f;
                break;
            }
            case soil: o.albedo = rgb (0x3a281a) * (0.6f + 0.8f * n.h (f.pos.x * 2.0f / k, f.pos.y * 2.0f / k)); break;
            case leaf:
            {
                const float vein = sat (1.0f - std::abs (f.u - 0.5f) * 16.0f), ribs = 0.5f + 0.5f * std::sin ((f.v * 9.0f - std::abs (f.u - 0.5f) * 5.0f) * 6.28f);
                const auto tone = f.seed < 0.5f ? mix (rgb (0x1f5c34), rgb (0x3f9038), 2.0f * f.seed) : mix (rgb (0x3f9038), rgb (0x9cc848), 2.0f * f.seed - 1.0f);
                o.albedo = mix (tone * (0.82f + 0.22f * ribs), rgb (0xb4d070), 0.35f * vein) * (0.55f + 0.6f * f.v);
                o.through = 0.75f;
                o.gloss = 0.55f;
                o.specular = 0.22f;
                break;
            }
            case stalk: o.albedo = mix (rgb (0x4a6a2a), rgb (0x8a8a48), n.h (f.pos.x, f.pos.z * 3.0f)); break;
            case petal:
            {
                static const V3 colours[6] { rgb (0xffd040), rgb (0xff5a70), rgb (0xff9a30), rgb (0xf060c0), rgb (0xfff0e0), rgb (0xa070f0) };
                o.albedo = colours[juce::jlimit (0, 5, static_cast<int> (f.seed))] * (0.75f + 0.35f * f.v);
                o.through = 0.6f;
                o.emission = o.albedo * 0.05f;
                break;
            }
            case pot: o.albedo = mix (rgb (0xa85630), rgb (0xd08a5c), n.h (f.u * 0.7f, f.v * 0.5f)); o.gloss = 0.3f; break;
            case bulb: o.albedo = { 0, 0, 0 }; o.emission = rgb (0xffcf80) * 5.0f; break;
            case can: metal (o, rgb (0x7fa8a0), 0.75f); break;
            case rope: o.albedo = rgb (0x3a3428); break;
            default: break;
        }
    };
    s.background = gardenView;
    s.sun = true; // fim de tarde, entrando pela esquerda da frente
    s.sunDirection = norm ({ 0.62f, 0.42f, -0.56f });
    s.sunColour = rgb (0xffcc88) * 2.8f;
    s.sunHaze = 0.0042f / k;
    s.noShadow = (p.walls == glass ? bit (mWalls) : 0) | (p.ceiling == glass ? bit (mCeiling) : 0) | bit (bulb) | bit (rope);
    s.floorMirror = true;
    s.notInFloor = bit (mFloor);
    s.skyLight = rgb (0x9cccd0) * 0.62f;
    s.groundLight = rgb (0x8cb088) * 0.42f;
    s.fog = rgb (0xd8c8a0) * 0.40f;
    s.fogDensity = 0.12f / L;
    s.occlusion = 0.35f * k;
    if (p.ceiling != glass) // telhado fechado: noite de jardim, só com as lampadinhas
    {
        for (auto& l : s.lights)
        {
            l.colour = l.colour * 3.5f;
            l.radius *= 1.6f;
        }
        s.skyLight = s.skyLight * 1.5f;
        s.groundLight = s.groundLight * 1.6f;
    }
    s.exposure = 0.78f;
    s.bloom = 0.35f;
    s.contrast = 0.4f;
    s.vignette = 0.6f;
    Renderer::draw (g, v, s);
}

inline void liveGreenhouse (juce::Graphics& g, const ArenaView& v)
{
    const Dims d (v.p);
    const GreenPlan q (d);
    const Live l { g, v };
    const auto t = static_cast<float> (v.time);
    for (int i = 0; i < GreenPlan::bulbs; ++i)
        l.glowAt (q.bulb (i), 0.17f * q.k, juce::Colour (0xffffcc78), 0.20f + 0.10f * std::sin (t * 1.7f + 2.1f * static_cast<float> (i)) + 0.45f * v.tail + 0.35f * v.hit);
    l.dust ({ 0.15f * d.W, 0.05f * d.L, 0.05f * d.H }, { 0.85f * d.W, 0.68f * d.L, 0.8f * d.H }, 46, 0.008f * q.k, juce::Colour (0xfffff0b0), 0.8f, { 0.007f, 0.004f, 0.006f });
    // Borboletas.
    for (int i = 0; i < 3; ++i)
    {
        const auto w = static_cast<float> (i);
        const V3 at { d.W * (0.5f + 0.24f * std::sin (0.31f * t + 2.3f * w)), d.L * (0.24f + 0.09f * w + 0.06f * std::sin (0.47f * t + w)), d.H * (0.42f + 0.09f * std::sin (0.9f * t + 1.9f * w) + 0.02f * std::sin (5.0f * t + w)) };
        const Vec3 c { at.x, at.y, at.z };
        if (! v.inFront (c))
            continue;
        const float size = juce::jlimit (2.5f, 16.0f, 0.085f * q.k * v.pixelsPerMetre (c)), open = 0.35f + 0.65f * std::abs (std::sin (9.0f * t + 1.7f * w));
        juce::Path wings;
        for (const float e : { -1.0f, 1.0f })
        {
            wings.startNewSubPath (0, 0);
            wings.quadraticTo (e * 0.5f * open, -1.0f, e * open, -0.75f);
            wings.quadraticTo (e * 1.05f * open, -0.1f, 0, 0);
            wings.quadraticTo (e * 0.8f * open, 0.1f, e * 0.6f * open, 0.62f);
            wings.quadraticTo (e * 0.15f * open, 0.6f, 0, 0);
        }
        const auto centre = v.project (c);
        g.setColour (juce::Colour (i == 1 ? 0xfff0f4ff : (i == 0 ? 0xffffb040 : 0xff80c8ff)).withAlpha (0.92f));
        g.fillPath (wings, juce::AffineTransform::scale (size).rotated (0.3f * std::sin (0.8f * t + w)).translated (centre.x, centre.y));
    }
}
} // namespace arenab

inline const std::vector<Arena>& arenasB()
{
    using namespace arenab;
    static const std::vector<Arena> list {
        { "bathroom", "Tiled Bathroom", "Everybody sings here", "Tiled Bathroom", 0xff7fe0e0, backBathroom, liveBathroom },
        { "tunnel", "Road Tunnel", "Echoes under the mountain", "Road Tunnel", 0xffffa030, backTunnel, liveTunnel },
        { "cave", "Dub Cave", "Deep, wet and endless", "Dub Cave", 0xff40e0b0, backCave, liveCave },
        { "pool", "Empty Pool", "No water, all splash", "Empty Swimming Pool", 0xff50c8ff, backPool, livePool },
        { "ice", "Frozen Lake", "Sound that never melts", "Frozen Lake", 0xffa8e8ff, backIce, liveIce },
        { "warehouse", "Warehouse", "Concrete and thunder", "Warehouse Kit", 0xffff8040, backWarehouse, liveWarehouse },
        { "greenhouse", "Greenhouse", "Glass, leaves and light", "Greenhouse", 0xffa0e060, backGreenhouse, liveGreenhouse },
    };
    return list;
}
} // namespace sala
