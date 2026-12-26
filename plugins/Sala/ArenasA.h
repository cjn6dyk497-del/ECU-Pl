#pragma once

// Cenários A: catedral, capela, sala de concerto, estúdio, clube, sala de estar e cabine de voz.
// Tudo em metros e proporcional às medidas da sala; o corredor central fica livre para o som.

#include "ArenaPaint.h"

namespace sala
{
namespace arenasADetail
{
using namespace paint;

constexpr V3 axisX { 1.0f, 0.0f, 0.0f }, axisY { 0.0f, 1.0f, 0.0f }, axisZ { 0.0f, 0.0f, 1.0f };

// Superfície da sala com o material escolhido; "concrete" vira cantaria onde o lugar é de pedra.
inline Finish stoneOr (int m) { return m == concrete ? textured (texAshlar) : material (m); }

inline int countFor (float length, float step, int most) { return juce::jlimit (1, most, juce::roundToInt (length / juce::jmax (0.05f, step))); }

// Vitral: a de -1 a 1 na largura, b de 0 a 1 na altura. "fine" mostra o chumbo entre os vidros.
inline V3 stained (float a, float b, float aspect, int seed, float fine)
{
    static const std::array<V3, 7> glass { rgb (0x1d4fd0), rgb (0xd02030), rgb (0xf0b030), rgb (0x2a9a58), rgb (0x5a2fb8), rgb (0x2f9fe0), rgb (0xe8701c) };
    const float y = b * aspect * 2.0f;
    // Medalhões no eixo, losangos em volta e borda fina.
    constexpr float cell = 1.05f;
    const float cy = (std::floor (y / cell) + 0.5f) * cell, r = std::hypot (a, y - cy);
    const int k = static_cast<int> (std::floor (y / cell));
    float line;
    int id;
    if (std::abs (a) > 0.86f)
    {
        const float t = y * 4.0f;
        line = juce::jmin (std::abs (a) - 0.86f, 0.25f * juce::jmin (fract (t), 1.0f - fract (t)));
        id = (static_cast<int> (std::floor (t)) & 1) != 0 ? 2 : 1;
    }
    else if (r < 0.46f)
    {
        const float ang = (std::atan2 (y - cy, a) / (2 * pi) + 1.0f) * 8.0f;
        const bool core = r < 0.2f;
        id = core ? 2 + (k & 1) * 4 : static_cast<int> (hash (static_cast<std::uint32_t> (static_cast<int> (ang) % 2 + k * 3 + seed)) % 7u);
        line = juce::jmin (0.46f - r, std::abs (r - 0.2f), core ? 1.0f : r * 0.7f * juce::jmin (fract (ang), 1.0f - fract (ang)));
    }
    else
    {
        const float p = (a + y) * 2.4f + 40.0f, q = (a - y) * 2.4f + 40.0f;
        const auto h = hash (static_cast<std::uint32_t> (static_cast<int> (p) * 7 + static_cast<int> (std::floor (q)) * 131 + seed * 977));
        id = (h & 3u) != 0 ? ((h >> 4) % 3u == 0 ? 5 : ((h >> 6) & 1u) != 0 ? 4 : 0) : static_cast<int> ((h >> 8) % 7u);
        line = 0.29f * juce::jmin (fract (p), 1.0f - fract (p), juce::jmin (fract (q), 1.0f - fract (q)));
        line = juce::jmin (line, r - 0.46f, 0.86f - std::abs (a));
    }
    const V3 c = glass[static_cast<std::size_t> (id)] * (0.75f + 0.5f * hash01 (static_cast<int> (a * 9.0f + 50.0f), static_cast<int> (y * 9.0f), seed));
    return c * mix (1.0f, smooth (0.012f, 0.035f, line), fine);
}

// Rosácea: pétalas em anéis. a e b de -1 a 1.
inline V3 rose (float a, float b, float fine)
{
    static const std::array<V3, 6> glass { rgb (0x2458e0), rgb (0xe02838), rgb (0xf5bc3c), rgb (0x6a38c8), rgb (0x38a8e8), rgb (0xf07a24) };
    const float r = std::hypot (a, b), ang = std::atan2 (b, a) / (2 * pi) + 1.0f;
    if (r > 1.0f)
        return {};
    float line = 0.2f - r;
    int id = 2;
    if (r >= 0.2f)
    {
        const bool outer = r > 0.62f;
        const float n = outer ? 24.0f : 12.0f, t = ang * n;
        const int k = static_cast<int> (std::floor (t));
        // Cada pétala termina em arco redondo.
        const float r0 = outer ? 0.62f : 0.2f, r1 = outer ? 0.97f : 0.6f, half = r * pi / n, cap = r1 - half, dx = (fract (t) - 0.5f) * 2 * half;
        const float inside = r < cap ? half - std::abs (dx) : half - std::hypot (dx, r - cap);
        if (inside <= 0)
            return glass[4] * 0.12f;
        line = juce::jmin (inside, r - r0);
        id = (k + (outer ? (k & 1) + 1 : 0)) % 5;
        const float jewel = std::hypot (dx, r - mix (r0, r1, 0.62f)), size = half * 0.5f;
        if (jewel < size)
        {
            id = 2;
            line = size - jewel;
        }
        else
            line = juce::jmin (line, jewel - size);
    }
    return glass[static_cast<std::size_t> (id)] * mix (1.0f, smooth (0.006f, 0.022f, line), fine);
}

// Castiçal de pé com vela acesa.
inline void candle (Scene& s, int metalMat, int wax, int flame, V3 at, float height)
{
    s.at (at);
    s.lathe (metalMat, {}, { { 0.13f, 0 }, { 0.11f, 0.03f }, { 0.025f, 0.08f }, { 0.018f, 0.5f * height }, { 0.035f, 0.52f * height }, { 0.018f, 0.55f * height }, { 0.02f, height - 0.05f }, { 0.07f, height }, { 0.0f, height } }, 10);
    s.cylinder (wax, { 0.0f, 0.0f, height }, { 0.0f, 0.0f, height + 0.22f }, 0.027f, 0.025f, 8);
    s.sphere (flame, { 0.0f, 0.0f, height + 0.28f }, { 0.024f, 0.024f, 0.06f }, 6);
    s.home();
}

// Banco de igreja, com encosto para trás (y maior).
inline void pew (Scene& s, int wood, float x0, float x1, float y)
{
    s.box (wood, { x0, y + 0.05f, 0.42f }, { x1, y + 0.47f, 0.47f });
    s.box (wood, { x0, y + 0.45f, 0.42f }, { x1, y + 0.50f, 0.92f });
    s.box (wood, { x0, y + 0.42f, 0.90f }, { x1, y + 0.53f, 0.95f });
    for (const float x : { x0 - 0.03f, x1 - 0.03f })
    {
        s.box (wood, { x, y, 0.0f }, { x + 0.06f, y + 0.55f, 0.62f });
        s.box (wood, { x, y + 0.4f, 0.6f }, { x + 0.06f, y + 0.56f, 1.02f });
    }
}

//==============================================================================
struct Nave // medidas comuns à pintura e ao que se move
{
    float W, L, H, side, bay, spring, arcade, radius;
    explicit Nave (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        side = 0.21f * W;
        bay = juce::jlimit (0.8f, 9.0f, 0.36f * juce::jmin (H, W));
        bay = L / static_cast<float> (countFor (L, bay, 40));
        spring = 0.62f * H;                           // onde nasce a abóbada
        arcade = 0.29f * H;                           // capitel das colunas
        radius = juce::jmin (0.031f * H, 0.09f * bay, 0.027f * W);
    }
    Scene::Opening arch() const { return { 0.5f * bay, 0.5f * bay - 1.25f * radius, 0.0f, arcade, juce::jmin (1.0f, 0.12f * H / bay) }; }
    Scene::Opening clerestory() const { return { 0.5f * bay, 0.24f * bay, 0.56f * H, 0.70f * H, 0.7f }; }
};

inline void cathedralBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Nave n (view.p);
    const float W = n.W, H = n.H, bay = n.bay, R = n.radius, xl = n.side, xr = W - n.side, mid = W * 0.5f;
    const int to = juce::jmin (90, static_cast<int> (std::ceil (s.yBack / bay)));

    auto wallM = stoneOr (view.p.walls), floorM = view.p.floor == tile ? textured (texMarble, { 1.0f, 1.0f, 1.0f }, juce::jlimit (0.5f, 2.0f, W / 14.0f)) : material (view.p.floor);
    floorM.mirror = 0.8f;
    auto vaultM = stoneOr (view.p.ceiling);
    vaultM.bump = 0.6f;
    const int wall = s.add (wallM), pier = s.add (wallM.tinted ({ 1.12f, 1.08f, 1.02f })), rib = s.add (wallM.tinted ({ 1.15f, 1.1f, 1.0f })), floor = s.add (floorM), vault = s.add (vaultM);
    const int wood = s.add (textured (texWood, { 1.35f, 1.08f, 0.9f })), gold = s.add (metal (rgb (0xd8a040), 0.75f));
    const int wax = s.add (plain (rgb (0xf0e4c8))), flame = s.add (glowing ({ 16.0f, 9.0f, 3.2f }));

    s.shell (-1, wall, wall, floor, -1);

    // Arcadas da nave, janelas altas e vitrais
    const auto arch = n.arch(), high = n.clerestory();
    const float thick = 1.2f * R, highTop = high.spring + Scene::archRise (high);
    const float aisleTop = juce::jmin (H * 0.52f, Scene::archTop (arch, 0) + 0.02f * H);
    const Scene::Opening low { 0.5f * bay, 0.2f * bay, 0.1f * H, 0.28f * H, 0.8f };
    const auto windowGlass = [&] (Scene::Opening o, float power, int seed) {
        auto m = glowing ({});
        m.code = [bay, o, power, seed] (Surface& f) {
            const float k = std::floor (f.pos.y / bay), y = f.pos.y - k * bay - o.centre, top = o.spring + Scene::archRise (o);
            const float fine = 1.0f - smooth (0.10f, 0.4f, f.foot / o.half * 4.0f);
            f.glow = stained (y / o.half, (f.pos.z - o.sill) / (top - o.sill), (top - o.sill) / o.half * 0.5f, static_cast<int> (k) + seed, fine) * power;
        };
        return s.add (m);
    };
    const int glassHigh = windowGlass (high, 2.6f, 7), glassLow = windowGlass (low, 1.3f, 3);

    s.casts = false;
    std::vector<Scene::Opening> arches, highs;
    for (int k = 0; k < to; ++k)
    {
        arches.push_back (arch);
        highs.push_back (high);
        arches.back().centre += bay * static_cast<float> (k);
        highs.back().centre += bay * static_cast<float> (k);
    }
    const float len = bay * static_cast<float> (to), split = 0.5f * H;
    for (const bool right : { false, true })
    {
        const float x = right ? xr : xl, out = right ? thick : -thick;
        s.wall (wall, { x, 0.0f, 0.0f }, axisY, len, n.arcade, split, arches, { out, 0.0f, 0.0f }, pier, 8);
        s.wall (wall, { x, 0.0f, 0.0f }, axisY, len, split, H, highs, { out * 0.6f, 0.0f, 0.0f }, pier, 7);
        s.box (rib, { x - 0.35f * R, 0.0f, split - 0.012f * H }, { x + 0.35f * R, len, split + 0.004f * H });
        for (int k = 0; k < to; ++k)
        {
            const auto pane = [&] (int m, Scene::Opening o, float px) {
                o.centre += bay * static_cast<float> (k);
                s.extrude (m, { px, 0.0f, 0.0f }, axisY, axisZ, Scene::archOutline (o, 6), {});
            };
            pane (glassHigh, high, x + out * 0.6f);
            pane (glassLow, low, right ? W - 0.02f : 0.02f);
        }
    }

    // Abóbada de arestas: a altura é a do arco mais alto entre os dois sentidos.
    const auto groin = [&] (float x0, float x1, float base, float top, int nx, int ny) {
        const float xc = 0.5f * (x0 + x1), hx = 0.5f * (x1 - x0);
        const auto height = [&] (float u, float w) { // u, w de -1 a 1
            const auto ogive = [] (float t) {
                constexpr float r = 1.35f;
                const float a = std::abs (t) + r - 1.0f;
                return std::sqrt (juce::jmax (0.0f, r * r - a * a) / (r * r - (r - 1) * (r - 1)));
            };
            return base + (top - base) * juce::jmax (ogive (u), ogive (w));
        };
        for (int k = 0; k < to; ++k)
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i)
                {
                    const auto pt = [&] (int a, int b) {
                        const float u = 2.0f * static_cast<float> (a) / static_cast<float> (nx) - 1.0f, w = 2.0f * static_cast<float> (b) / static_cast<float> (ny) - 1.0f;
                        return V3 (xc + u * hx, bay * (static_cast<float> (k) + 0.5f + 0.5f * w), height (u, w));
                    };
                    const V3 a = pt (i, j), b = pt (i + 1, j), c = pt (i + 1, j + 1), d = pt (i, j + 1);
                    s.quadUV (vault, a, b, c, d, { a.x, a.y }, { b.x, b.y }, { c.x, c.y }, { d.x, d.y });
                }
        // Nervuras: arcos entre os tramos e as duas diagonais.
        const float r = juce::jmin (0.5f * R, 0.02f * (x1 - x0) + 0.02f);
        for (int k = 0; k <= to; ++k)
        {
            const float y = bay * static_cast<float> (k);
            std::vector<V3> over, d1, d2;
            for (int i = -10; i <= 10; ++i)
            {
                const float u = 0.1f * static_cast<float> (i), z = height (u, u) - 0.4f * r;
                over.push_back ({ xc + u * hx, y, height (u, 1.0f) - 0.7f * r });
                d1.push_back ({ xc + u * hx, y + bay * 0.5f * (1 + u), z });
                d2.push_back ({ xc + u * hx, y + bay * 0.5f * (1 - u), z });
            }
            s.tube (rib, over, 1.5f * r, 6);
            if (k < to && s.pixels ({ mid, y, H }) * r > 0.6f)
            {
                s.tube (rib, d1, 0.8f * r, 5);
                s.tube (rib, d2, 0.8f * r, 5);
            }
        }
    };
    groin (xl, xr, n.spring, H, 12, 10);
    groin (0, xl, n.arcade, aisleTop, 6, 6);
    groin (xr, W, n.arcade, aisleTop, 6, 6);

    // Pilares fasciculados: miolo, quatro colunelos, base e capitel; um colunelo sobe até a abóbada.
    s.casts = true;
    for (int k = 0; k <= to; ++k)
        for (const bool right : { false, true })
        {
            const float x = right ? xr : xl, y = bay * static_cast<float> (k), top = n.arcade, inward = right ? -1.0f : 1.0f;
            const int sides = s.pixels ({ x, y, 2.0f }) * R > 12 ? 14 : 8;
            s.cylinder (pier, { x, y, 0.0f }, { x, y, top }, R, R, sides, false);
            for (int c = 0; c < 4; ++c)
            {
                const float a = pi * 0.5f * static_cast<float> (c), dx = std::cos (a) * R, dy = std::sin (a) * R;
                s.cylinder (pier, { x + dx, y + dy, 0.0f }, { x + dx, y + dy, top }, 0.36f * R, 0.36f * R, 8, false);
            }
            s.lathe (pier, { x, y, 0.0f }, { { 1.75f * R, 0 }, { 1.75f * R, 0.5f * R }, { 1.6f * R, 0.6f * R }, { 1.6f * R, 0.9f * R }, { 1.35f * R, 1.1f * R } }, sides);
            s.lathe (pier, { x, y, top - 1.3f * R }, { { 1.3f * R, 0 }, { 1.45f * R, 0.1f * R }, { 1.35f * R, 0.25f * R }, { 1.75f * R, R }, { 1.8f * R, 1.3f * R }, { 0.5f * R, 1.32f * R } }, sides);
            s.cylinder (pier, { x + inward * 0.35f * R, y, top }, { x + inward * 0.35f * R, y, n.spring }, 0.45f * R, 0.45f * R, 8, false);
        }

    // Fundo: parede com rosácea, lancetas e altar
    s.casts = false;
    const float rr = juce::jmin (0.15f * H, 0.2f * (xr - xl)), rz = 0.72f * H, lz0 = 0.2f * H, lz1 = 0.40f * H, lh = 0.055f * (xr - xl);
    std::vector<Scene::Opening> front;
    for (int i = -2; i <= 2; ++i)
        front.push_back ({ mid + 2.7f * lh * static_cast<float> (i), lh, lz0, lz1 + static_cast<float> (2 - std::abs (i)) * 0.018f * H, 0.9f });
    s.wall (wall, {}, axisX, W, 0, H, front, { 0.0f, -0.6f * R, 0.0f }, pier);
    auto lancet = glowing ({});
    lancet.code = [mid, lh, lz0, lz1, H] (Surface& f) {
        const float t = (f.pos.x - mid) / (2.7f * lh), k = std::floor (t + 0.5f), b = (f.pos.z - lz0) / (lz1 - lz0 + 0.12f * H);
        const float fine = 1.0f - smooth (0.10f, 0.5f, f.foot / lh * 3.0f);
        f.glow = stained ((t - k) * 2.7f, b, (lz1 - lz0) / lh * 0.6f, static_cast<int> (k) + 21, fine) * 2.6f;
    };
    const int lancets = s.add (lancet);
    for (const auto& o : front)
        s.extrude (lancets, { 0.0f, -0.6f * R, 0.0f }, axisX, axisZ, Scene::archOutline (o, 6), {});
    auto roseM = glowing ({});
    roseM.code = [mid, rz, rr] (Surface& f) {
        f.glow = rose ((f.pos.x - mid) / rr, (f.pos.z - rz) / rr, 1.0f - smooth (0.02f, 0.08f, f.foot / rr)) * 3.0f;
    };
    const auto ringAt = [&] (float k, int i) { const float a = 2 * pi * static_cast<float> (i) / 40; return P2 { mid + k * rr * std::cos (a), rz + k * rr * std::sin (a) }; };
    std::vector<P2> circle;
    for (int i = 0; i < 40; ++i)
        circle.push_back (ringAt (1.0f, i));
    s.extrude (s.add (roseM), { 0.0f, 0.03f, 0.0f }, axisX, axisZ, circle, {});
    for (const float k : { 1.03f, 1.14f })
    {
        std::vector<V3> ring;
        for (int i = 0; i <= 40; ++i)
            ring.push_back ({ ringAt (k, i).u, 0.05f, ringAt (k, i).v });
        s.tube (rib, ring, 0.05f * rr, 6);
    }

    s.casts = true;
    const float z1 = juce::jlimit (0.25f, 2.2f, juce::jmin (W / 14.0f, H / 9.0f)); // tamanho do altar
    for (int i = 0; i < 3; ++i)
    {
        const float k = 0.4f * static_cast<float> (i);
        s.box (rib, { mid - (3.6f - k) * z1, -0.1f, 0.0f }, { mid + (3.6f - k) * z1, (2.6f - k) * z1, 0.16f * z1 * static_cast<float> (i + 1) });
    }
    const float stepTop = 0.48f * z1;
    const int cloth = s.add (textured (texFabric, rgb (0xe8dcc4) * 1.3f));
    s.box (pier, { mid - 1.4f * z1, 0.5f * z1, stepTop }, { mid + 1.4f * z1, 1.3f * z1, stepTop + 0.95f * z1 });
    s.box (cloth, { mid - 1.5f * z1, 0.45f * z1, stepTop + 0.93f * z1 }, { mid + 1.5f * z1, 1.38f * z1, stepTop + z1 });
    for (int i = -3; i <= 3; ++i)
        if (i != 0)
            candle (s, gold, wax, flame, { mid + 0.42f * z1 * static_cast<float> (i), 0.8f * z1, stepTop + z1 }, 0.35f * z1);

    // Bancos dos dois lados, corredor central livre
    const float open = juce::jmax (1.5f, 0.12f * W), seatIn = xl + 2.2f * R;
    if (mid - open - seatIn > 1.2f && H > 2.4f)
        for (float y = juce::jmax (0.2f * n.L, 3.4f * z1); y < s.yBack - 1.0f; y += 1.15f)
        {
            pew (s, wood, seatIn, mid - open, y);
            pew (s, wood, mid + open, W - seatIn, y);
        }

    // Lampadários
    std::vector<V3> lamps;
    if (H > 3.5f && W > 5)
        for (int k = 1; k < to; k += 2)
        {
            const float y = bay * (static_cast<float> (k) + 0.5f), z = 0.36f * H, r = juce::jmin (0.045f * W, 1.3f);
            if (y > s.eye.y - 4.0f)
                break;
            for (const float x : { mix (xl, mid, 0.42f), mix (xr, mid, 0.42f) })
            {
                std::vector<V3> ring;
                for (int i = 0; i <= 16; ++i)
                    ring.push_back ({ x + r * std::cos (pi * static_cast<float> (i) / 8), y + r * std::sin (pi * static_cast<float> (i) / 8), z });
                s.tube (gold, ring, 0.045f * r + 0.01f, 5);
                s.cylinder (gold, { x, y, z + 1.1f * r }, { x, y, H * 0.95f }, 0.012f, 0.012f, 4, false);
                for (int i = 0; i < 8; ++i)
                {
                    const V3 p = ring[static_cast<std::size_t> (2 * i)];
                    if ((i & 1) == 0)
                        s.cylinder (gold, p, { x, y, z + 1.1f * r }, 0.01f, 0.01f, 4, false);
                    s.cylinder (wax, p, p + axisZ * (0.18f * r), 0.03f * r, 0.03f * r, 6);
                    s.sphere (flame, p + axisZ * (0.25f * r), { 0.045f * r, 0.045f * r, 0.11f * r }, 6);
                }
                lamps.push_back ({ x, y, z });
            }
        }

    // Sol pela direita, filtrado pelas janelas altas
    const V3 dir = unit ({ -1.0f, 0.28f, -1.8f * H / W });
    auto sun = sunlight (dir, rgb (0xffe8c0) * 11.0f);
    sun.shadow = 1024;
    sun.beam = 0.0065f * juce::jlimit (0.5f, 6.0f, 28.0f / W);
    sun.gobo = [dir, xr, bay, high, highTop] (V3 p) -> V3 {
        const float t = (p.x - xr) / dir.x;
        if (t <= 0.0f)
            return {};
        const V3 q = p - dir * t;
        const float k = std::floor (q.y / bay), y = q.y - k * bay - high.centre;
        if (q.z < high.sill || std::abs (y) > high.half || q.z > Scene::archTop (high, y))
            return {};
        const float edge = smooth (0.0f, 0.12f, 1.0f - std::abs (y) / high.half);
        return mix (stained (y / high.half, (q.z - high.sill) / (highTop - high.sill), (highTop - high.sill) / high.half * 0.5f, static_cast<int> (k) + 7, 0.6f), { 0.55f, 0.5f, 0.45f }, 0.22f) * edge;
    };
    s.lights.push_back (sun);

    const float K = juce::jmax (W, H); // as luzes crescem com o lugar
    s.lights.push_back (point ({ mid, 0.12f * K, 0.62f * H }, rgb (0x7f9cff) * (0.055f * K * K), K, 0.1f * K));
    s.lights.push_back (point ({ mid, 1.8f * z1, stepTop + 1.9f * z1 }, rgb (0xffb050) * (11.0f * z1 * z1), 9.0f * z1, 0.5f * z1));
    for (std::size_t i = 0; i < juce::jmin (lamps.size(), std::size_t { 8 }); ++i)
        s.lights.push_back (point (lamps[i] + axisZ * 0.4f, rgb (0xffa850) * (0.02f * K * K), 0.4f * K, 0.5f));
    s.ambientUp = rgb (0x66709a) * 0.55f;
    s.ambientSide = rgb (0x746c78) * 0.48f;
    s.ambientDown = rgb (0x8a6a50) * 0.42f;
    s.fog = rgb (0x4a5578) * 0.75f;
    s.fogDensity = 0.35f / juce::jmax (8.0f, n.L);
    s.contrast = 1.25f;
    s.saturation = 1.1f;
    s.bloom = 0.5f;
    s.occlusionRadius = juce::jlimit (0.2f, 1.0f, 0.05f * H);
    s.render (g);
}

inline void cathedralLive (juce::Graphics& g, const ArenaView& v)
{
    const Nave n (v.p);
    dust (g, v, { n.side, 0.05f * n.L, 0.3f }, { n.W - n.side, 0.6f * n.L, 0.6f * n.H }, 90, rgb (0xffe0b0), 0.5f);
    haloAt (g, v, { n.W * 0.5f, 0.0f, 0.72f * n.H }, 0.3f * n.H, juce::Colour (0xffa9b8ff).withAlpha (0.10f + 0.25f * v.tail + 0.15f * v.hit));
}

//==============================================================================
// Adereços em tamanho real, na origem da peça; usar com Scene::at (lugar, giro, tamanho).
// "Frente" de cada um é +y, para onde está a câmera.

// Letras de traço, para neon e letreiros.
inline void strokes (Scene& s, int m, const char* text, V3 origin, V3 across, V3 up, float size, float radius)
{
    using Line = std::vector<P2>;
    const auto glyph = [] (char c) -> std::vector<Line> {
        switch (c)
        {
            case 'A': return { { { 0, 0 }, { 0.5f, 1 }, { 1, 0 } }, { { 0.2f, 0.38f }, { 0.8f, 0.38f } } };
            case 'B': return { { { 0, 0 }, { 0, 1 }, { 0.65f, 1 }, { 0.88f, 0.85f }, { 0.88f, 0.67f }, { 0.65f, 0.53f }, { 0, 0.53f } }, { { 0.65f, 0.53f }, { 1, 0.35f }, { 1, 0.17f }, { 0.7f, 0 }, { 0, 0 } } };
            case 'C': return { { { 1, 0.82f }, { 0.75f, 1 }, { 0.25f, 1 }, { 0, 0.75f }, { 0, 0.25f }, { 0.25f, 0 }, { 0.75f, 0 }, { 1, 0.18f } } };
            case 'E': return { { { 1, 1 }, { 0, 1 }, { 0, 0 }, { 1, 0 } }, { { 0, 0.52f }, { 0.8f, 0.52f } } };
            case 'I': return { { { 0.5f, 0 }, { 0.5f, 1 } } };
            case 'L': return { { { 0, 1 }, { 0, 0 }, { 0.9f, 0 } } };
            case 'N': return { { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 } } };
            case 'O': return { { { 0.25f, 0 }, { 0, 0.25f }, { 0, 0.75f }, { 0.25f, 1 }, { 0.75f, 1 }, { 1, 0.75f }, { 1, 0.25f }, { 0.75f, 0 }, { 0.25f, 0 } } };
            case 'R': return { { { 0, 0 }, { 0, 1 }, { 0.7f, 1 }, { 1, 0.85f }, { 1, 0.62f }, { 0.7f, 0.47f }, { 0, 0.47f } }, { { 0.55f, 0.47f }, { 1, 0 } } };
            case 'V': return { { { 0, 1 }, { 0.5f, 0 }, { 1, 1 } } };
            default: return {};
        }
    };
    float x = 0;
    for (; *text != 0; ++text)
    {
        const float w = *text == 'I' ? 0.3f : 0.62f, from = *text == 'I' ? 0.35f : 0.0f;
        for (const auto& line : glyph (*text))
        {
            std::vector<V3> pts;
            for (const auto& p : line)
                pts.push_back (origin + across * ((x + (p.u - from) * (*text == 'I' ? 1.0f : w)) * size) + up * (p.v * size));
            s.tube (m, pts, radius, 6);
        }
        x += *text == ' ' ? 0.45f : w + 0.26f;
    }
}

struct Kit // materiais que os adereços dividem
{
    int black, chrome, brass, cream, shell, leather, grille, wood, dark, paper, red;
    explicit Kit (Scene& s, V3 shellColour = rgb (0x7a1420))
    {
        black = s.add (plain (rgb (0x1c1c20), 0.45f));
        chrome = s.add (metal (rgb (0xc8ccd2), 0.8f));
        brass = s.add (metal (rgb (0xd9a441), 0.78f));
        cream = s.add (plain (rgb (0xe6dcc6), 0.3f));
        shell = s.add (plain (shellColour, 0.88f, 0.08f));
        leather = s.add (textured (texLeather, rgb (0x2c2a2c)));
        grille = s.add (textured (texFabric, rgb (0x4a453c), 0.5f));
        wood = s.add (textured (texWood));
        dark = s.add (textured (texWood, { 0.4f, 0.33f, 0.3f }));
        paper = s.add (plain (rgb (0xe9e2d0), 0.1f));
        red = s.add (glowing (rgb (0xff2a18) * 9.0f));
    }
};

inline void tripod (Scene& s, int m, float spread, float top, float radius = 0.009f)
{
    s.cylinder (m, { 0.0f, 0.0f, 0.18f }, { 0.0f, 0.0f, top }, radius, radius, 7, false);
    for (int i = 0; i < 3; ++i)
    {
        const float a = 0.5f + 2 * pi * static_cast<float> (i) / 3;
        s.cylinder (m, { 0.0f, 0.0f, 0.3f }, { spread * std::cos (a), spread * std::sin (a), 0.01f }, radius, radius, 5, false);
    }
}

// Microfone de estúdio num braço: a cápsula fica em (0, 0, z).
inline void studioMic (Scene& s, const Kit& k, float z, float side, bool pop = true)
{
    s.lathe (k.chrome, { 0.0f, 0.0f, z - 0.19f }, { { 0, 0 }, { 0.022f, 0.0f }, { 0.027f, 0.01f }, { 0.027f, 0.10f }, { 0.031f, 0.108f }, { 0.031f, 0.118f } }, 16);
    auto net = metal (rgb (0x9a9da4), 0.5f);
    net.code = [] (Surface& f) { // tela trançada
        const float a = fract ((f.u + f.v) * 260.0f), b = fract ((f.u - f.v) * 260.0f);
        const float fine = 1.0f - smooth (0.0008f, 0.003f, f.foot);
        f.albedo *= mix (0.6f, a < 0.4f || b < 0.4f ? 1.0f : 0.12f, fine);
    };
    const int mesh = s.add (net);
    s.lathe (mesh, { 0.0f, 0.0f, z - 0.072f }, { { 0.031f, 0 }, { 0.033f, 0.02f }, { 0.033f, 0.075f }, { 0.028f, 0.097f }, { 0.015f, 0.108f }, { 0, 0.11f } }, 16);
    for (const float h : { z - 0.17f, z - 0.10f }) // suspensão elástica
    {
        std::vector<V3> ring;
        for (int i = 0; i <= 18; ++i)
            ring.push_back ({ 0.062f * std::cos (pi * static_cast<float> (i) / 9), 0.062f * std::sin (pi * static_cast<float> (i) / 9), h });
        s.tube (k.black, ring, 0.005f, 6);
        for (int i = 0; i < 4; ++i)
        {
            const float a = pi * (0.25f + 0.5f * static_cast<float> (i));
            s.cylinder (k.black, { 0.027f * std::cos (a), 0.027f * std::sin (a), h + 0.02f }, { 0.062f * std::cos (a), 0.062f * std::sin (a), h }, 0.002f, 0.002f, 4, false);
        }
    }
    if (pop)
    {
        std::vector<V3> ring;
        for (int i = 0; i <= 24; ++i)
            ring.push_back ({ 0.085f * std::cos (pi * static_cast<float> (i) / 12), 0.13f, z - 0.02f + 0.085f * std::sin (pi * static_cast<float> (i) / 12) });
        s.tube (k.black, ring, 0.006f, 6);
        s.tube (k.black, { { 0.0f, 0.13f, z - 0.105f }, { 0.01f * side, 0.10f, z - 0.2f }, { 0.02f * side, 0.05f, z - 0.24f } }, 0.004f, 5);
    }
    s.cylinder (k.black, { side * 0.062f, 0.0f, z - 0.135f }, { side * 0.75f, -0.05f, z + 0.12f }, 0.009f, 0.009f, 7);
    s.cylinder (k.black, { side * 0.75f, -0.05f, z + 0.12f }, { side * 1.0f, -0.07f, z + 0.21f }, 0.025f, 0.025f, 8);
    s.at (s.where ({ side * 0.55f, -0.035f, 0.0f }), 0.0f, s.scale());
    tripod (s, k.black, 0.36f, z + 0.05f);
}

inline void amp (Scene& s, const Kit& k, float w, float d, float h, bool lamp = true)
{
    s.cushion (k.leather, { -0.5f * w, -d, 0.03f }, { 0.5f * w, 0.0f, h }, 0.025f, 12);
    s.box (k.grille, { -0.46f * w, -0.01f, 0.08f }, { 0.46f * w, 0.012f, 0.74f * h });
    s.box (k.brass, { -0.46f * w, -0.01f, 0.745f * h }, { 0.46f * w, 0.014f, 0.755f * h });
    s.box (k.brass, { -0.46f * w, -0.01f, 0.79f * h }, { 0.46f * w, 0.010f, 0.94f * h });
    for (int i = 0; i < 6; ++i)
        s.cylinder (k.black, { (-0.36f + 0.12f * static_cast<float> (i)) * w, 0.0f, 0.865f * h }, { (-0.36f + 0.12f * static_cast<float> (i)) * w, 0.028f, 0.865f * h }, 0.014f, 0.012f, 8);
    if (lamp)
        s.sphere (k.red, { 0.40f * w, 0.014f, 0.865f * h }, 0.011f, 8);
}

// Silhueta de corpo de violão ou guitarra; encostada para trás. A frente é +y.
inline void guitar (Scene& s, const Kit& k, int body, bool acoustic)
{
    static const float zs[] { 0, 0.02f, 0.07f, 0.14f, 0.21f, 0.27f, 0.32f, 0.38f, 0.44f, 0.48f, 0.495f }, ws[] { 0.05f, 0.12f, 0.178f, 0.192f, 0.172f, 0.134f, 0.124f, 0.137f, 0.133f, 0.09f, 0.03f };
    std::vector<P2> outline;
    const float fat = acoustic ? 1.0f : 0.86f;
    for (int i = 0; i < 11; ++i) outline.push_back ({ ws[i] * fat, zs[i] });
    for (int i = 10; i >= 0; --i) outline.push_back ({ -ws[i] * fat, zs[i] });
    const V3 up = unit ({ 0.0f, -0.2f, 1.0f }), out = cross (axisX, up) * -1.0f, o { 0.0f, 0.0f, 0.12f };
    s.extrude (body, o, axisX, up, outline, out * (acoustic ? 0.10f : 0.045f), true, true);
    const V3 face = o + out * (acoustic ? 0.10f : 0.045f) + axisY * 0.002f;
    const auto bar = [&] (int m, float z0, float z1, float w0, float w1, float t) {
        const V3 a = face + up * z0, b = face + up * z1;
        s.quad (m, a - axisX * w0 + axisY * t, a + axisX * w0 + axisY * t, b + axisX * w1 + axisY * t, b - axisX * w1 + axisY * t);
        s.quad (m, a - axisX * w0, a - axisX * w0 + axisY * t, b - axisX * w1 + axisY * t, b - axisX * w1);
        s.quad (m, a + axisX * w0, a + axisX * w0 + axisY * t, b + axisX * w1 + axisY * t, b + axisX * w1);
    };
    if (acoustic)
    {
        const V3 c = face + up * 0.325f;
        std::vector<P2> hole;
        for (int i = 0; i < 16; ++i) hole.push_back ({ 0.047f * std::cos (pi * static_cast<float> (i) / 8), 0.047f * std::sin (pi * static_cast<float> (i) / 8) });
        s.extrude (k.black, c, axisX, up, hole, {});
    }
    else
        for (const float z : { 0.16f, 0.26f, 0.34f })
            bar (k.chrome, z, z + 0.03f, 0.04f, 0.04f, 0.008f);
    bar (k.dark, 0.12f, 0.14f, 0.08f, 0.08f, 0.012f);
    bar (k.dark, 0.36f, 0.93f, 0.027f, 0.021f, 0.018f);
    bar (body, 0.93f, 1.08f, 0.026f, 0.036f, 0.012f);
    bar (k.chrome, 0.13f, 0.93f, 0.008f, 0.008f, 0.021f);
    s.tube (k.black, { { -0.14f, 0.13f, 0.01f }, { -0.1f, 0.1f, 0.13f }, { 0.1f, 0.1f, 0.13f }, { 0.14f, 0.13f, 0.01f } }, 0.008f, 5);
    s.tube (k.black, { { 0.0f, -0.18f, 0.01f }, { 0.0f, -0.12f, 0.55f }, { 0.0f, 0.0f, 0.6f } }, 0.008f, 5);
}

inline void cymbal (Scene& s, int m, int stand, V3 c, float r, V3 tilt)
{
    const V3 n = unit (V3 (0.0f, 0.0f, 1.0f) + tilt);
    s.cylinder (m, c, c + n * (0.05f * r + 0.012f), r, 0.18f * r, 22, false);
    s.cylinder (m, c + n * (0.05f * r + 0.012f), c + n * (0.12f * r + 0.012f), 0.18f * r, 0.06f * r, 14);
    s.cylinder (stand, { c.x * 1.0f, c.y - 0.03f, 0.02f }, c + n * 0.05f, 0.011f, 0.009f, 6);
    for (int i = 0; i < 3; ++i)
    {
        const float a = 2 * pi * static_cast<float> (i) / 3 + 0.4f;
        s.cylinder (stand, { c.x, c.y - 0.03f, 0.32f }, { c.x + 0.26f * std::cos (a), c.y - 0.03f + 0.26f * std::sin (a), 0.01f }, 0.008f, 0.008f, 5, false);
    }
}

// Bateria: ocupa uns 2 m de largura, bumbo para +y.
inline void drums (Scene& s, const Kit& k)
{
    const auto drum = [&] (V3 a, V3 b, float r) {
        s.cylinder (k.shell, a, b, r, r, 22, false);
        const V3 n = unit (b - a);
        s.cylinder (k.cream, b, b + n * 0.004f, r * 0.985f, r * 0.985f, 22);
        s.cylinder (k.chrome, b - n * 0.025f, b + n * 0.012f, r * 1.03f, r * 1.03f, 22, false);
        s.cylinder (k.chrome, a - n * 0.012f, a + n * 0.025f, r * 1.03f, r * 1.03f, 22, false);
        const V3 x = unit (cross (std::abs (n.z) < 0.9f ? axisZ : axisX, n)), y = cross (n, x);
        for (int i = 0; i < 8; ++i)
        {
            const V3 d = x * std::cos (pi * static_cast<float> (i) / 4) + y * std::sin (pi * static_cast<float> (i) / 4);
            s.cylinder (k.chrome, a + d * (r * 1.04f), b + d * (r * 1.04f), 0.006f, 0.006f, 4, false);
        }
    };
    drum ({ 0.0f, -0.2f, 0.29f }, { 0.0f, 0.24f, 0.29f }, 0.28f);
    drum ({ -0.2f, -0.02f, 0.66f }, { -0.2f, -0.08f, 0.88f }, 0.155f);
    drum ({ 0.2f, -0.02f, 0.66f }, { 0.2f, -0.08f, 0.88f }, 0.165f);
    drum ({ 0.62f, -0.4f, 0.22f }, { 0.62f, -0.4f, 0.60f }, 0.21f);
    drum ({ -0.5f, -0.5f, 0.52f }, { -0.5f, -0.5f, 0.67f }, 0.18f);
    for (const float a : { 0.6f, 2.7f, 4.8f })
        s.cylinder (k.chrome, { 0.62f + 0.22f * std::cos (a), -0.4f + 0.22f * std::sin (a), 0.0f }, { 0.62f + 0.22f * std::cos (a), -0.4f + 0.22f * std::sin (a), 0.35f }, 0.008f, 0.008f, 5, false);
    s.cylinder (k.chrome, { -0.5f, -0.5f, 0.0f }, { -0.5f, -0.5f, 0.5f }, 0.014f, 0.014f, 6, false);
    cymbal (s, k.brass, k.chrome, { -0.85f, -0.3f, 0.88f }, 0.19f, {});
    cymbal (s, k.brass, k.chrome, { -0.62f, 0.02f, 1.24f }, 0.24f, { 0.12f, 0.22f, 0.0f });
    cymbal (s, k.brass, k.chrome, { 0.72f, 0.0f, 1.16f }, 0.27f, { -0.12f, 0.2f, 0.0f });
    s.cylinder (k.leather, { 0.0f, -0.85f, 0.44f }, { 0.0f, -0.85f, 0.52f }, 0.17f, 0.17f, 14);
    s.cylinder (k.chrome, { 0.0f, -0.85f, 0.0f }, { 0.0f, -0.85f, 0.44f }, 0.02f, 0.02f, 6);
}

// Piano de cauda; teclado para -x, tampa aberta para +y.
inline void grandPiano (Scene& s, const Kit& k)
{
    const int lacquer = s.add (plain (rgb (0x17151a), 0.93f, 0.08f)), harp = s.add (metal (rgb (0xc08a34), 0.6f));
    const std::vector<P2> plan { { -0.7f, -0.75f }, { -0.7f, 0.75f }, { 0.0f, 0.75f }, { 0.45f, 0.62f }, { 0.8f, 0.3f }, { 1.15f, 0.12f }, { 1.38f, -0.1f }, { 1.42f, -0.4f }, { 1.3f, -0.66f }, { 1.0f, -0.75f } };
    s.extrude (lacquer, { 0.0f, 0.0f, 0.68f }, axisX, axisY, plan, axisZ * 0.32f, true, false);
    s.extrude (harp, { 0.0f, 0.0f, 0.95f }, axisX, axisY, plan, {});
    const V3 lift = unit ({ 0.0f, 0.75f, 0.62f });
    s.extrude (lacquer, { 0.0f, -0.75f + 0.75f * lift.y, 1.02f + 0.75f * lift.z }, axisX, lift, plan, { 0.0f, -0.012f, 0.02f }, true, true);
    s.cylinder (k.brass, { 0.5f, 0.55f, 0.98f }, { 0.5f, 0.2f, 1.75f }, 0.012f, 0.012f, 5);
    s.box (lacquer, { -0.98f, -0.75f, 0.62f }, { -0.7f, 0.75f, 0.70f });
    s.box (k.cream, { -0.95f, -0.64f, 0.70f }, { -0.79f, 0.64f, 0.725f });
    for (int i = 0; i < 34; ++i)
        if (i % 7 != 2 && i % 7 != 6)
            s.box (k.black, { -0.88f, -0.62f + 0.0365f * static_cast<float> (i), 0.72f }, { -0.78f, -0.60f + 0.0365f * static_cast<float> (i), 0.74f });
    for (const V3 p : { V3 (-0.6f, -0.6f, 0.0f), V3 (-0.6f, 0.6f, 0.0f), V3 (1.1f, -0.3f, 0.0f) })
        s.lathe (lacquer, p, { { 0.05f, 0 }, { 0.04f, 0.05f }, { 0.055f, 0.3f }, { 0.08f, 0.68f } }, 10);
    s.cushion (k.leather, { -1.55f, -0.35f, 0.42f }, { -1.2f, 0.35f, 0.5f }, 0.03f, 12);
    for (const float y : { -0.28f, 0.28f })
        s.box (lacquer, { -1.5f, y - 0.03f, 0.0f }, { -1.25f, y + 0.03f, 0.43f });
}

inline void plant (Scene& s, int pot, int leaf, float height, int leaves, int seed)
{
    s.lathe (pot, {}, { { 0.13f, 0 }, { 0.18f, 0.3f }, { 0.195f, 0.32f }, { 0.195f, 0.36f }, { 0.165f, 0.36f }, { 0.16f, 0.32f }, { 0, 0.32f } }, 14);
    for (int i = 0; i < leaves; ++i)
    {
        const float a = 2.39996f * static_cast<float> (i), out = 0.22f + 0.4f * hash01 (i, seed, 1), top = height * (0.45f + 0.55f * hash01 (i, seed, 2)), w = 0.035f + 0.03f * hash01 (i, seed, 3);
        const V3 dir (std::cos (a), std::sin (a), 0.0f), sideways = cross (axisZ, dir);
        V3 prev { 0.0f, 0.0f, 0.34f };
        float prevW = 0.006f;
        for (int j = 1; j <= 6; ++j)
        {
            const float t = static_cast<float> (j) / 6;
            const V3 p = dir * (out * t * t * 1.1f) + axisZ * (0.34f + (top - 0.34f) * (1.0f - (1.0f - t) * (1.0f - t)) - 0.25f * out * t * t * t);
            const float half = j == 6 ? 0.001f : w * std::sin (pi * juce::jmin (1.0f, 0.12f + 0.88f * t));
            const V3 n = unit (cross (sideways, p - prev));
            s.tri (leaf, prev - sideways * prevW, prev + sideways * prevW, p + sideways * half, n, n, n, {}, { 2 * prevW, 0 }, { 2 * half, 0.1f });
            s.tri (leaf, prev - sideways * prevW, p + sideways * half, p - sideways * half, n, n, n, {}, { 2 * half, 0.1f }, { 0, 0.1f });
            prev = p;
            prevW = half;
        }
    }
}

// Pessoa em pé, de costas para a câmera; braços: 0 abaixados, 1 um erguido, 2 os dois.
inline void person (Scene& s, int clothes, int skin, int hair, int arms, float detail, bool longHair = false, int trousers = -1)
{
    if (trousers < 0)
        trousers = clothes;
    const int n = detail > 90 ? 12 : 7;
    s.loft (clothes, { { 0.86f, 0.15f, 0.105f }, { 0.98f, 0.165f, 0.115f }, { 1.14f, 0.15f, 0.10f }, { 1.30f, 0.185f, 0.115f }, { 1.40f, 0.20f, 0.10f }, { 1.455f, 0.14f, 0.075f }, { 1.49f, 0.06f, 0.055f } }, n);
    for (const float x : { -1.0f, 1.0f })
    {
        s.cylinder (trousers, { x * 0.10f, 0.0f, 0.0f }, { x * 0.08f, 0.0f, 0.95f }, 0.055f, 0.088f, 7, false);
        s.sphere (trousers, { x * 0.10f, -0.05f, 0.03f }, { 0.05f, 0.12f, 0.04f }, 6);
        if (arms == 2 || (arms == 1 && x > 0))
        {
            s.tube (clothes, { { x * 0.17f, 0.0f, 1.37f }, { x * 0.27f, -0.05f, 1.47f }, { x * 0.33f, -0.1f, 1.58f } }, 0.046f, 6);
            s.tube (skin, { { x * 0.33f, -0.1f, 1.57f }, { x * 0.29f, -0.16f, 1.84f } }, 0.034f, 6);
            s.sphere (skin, { x * 0.285f, -0.17f, 1.89f }, { 0.042f, 0.028f, 0.06f }, 6);
        }
        else
        {
            s.tube (clothes, { { x * 0.17f, 0.0f, 1.385f }, { x * 0.215f, 0.005f, 1.32f }, { x * 0.245f, 0.02f, 1.12f }, { x * 0.24f, -0.03f, 0.92f } }, 0.044f, 7);
            s.sphere (skin, { x * 0.24f, -0.05f, 0.85f }, { 0.033f, 0.035f, 0.055f }, 6);
        }
    }
    s.cylinder (skin, { 0.0f, 0.0f, 1.44f }, { 0.0f, -0.01f, 1.57f }, 0.055f, 0.05f, 7, false);
    s.sphere (skin, { 0.0f, -0.02f, 1.63f }, { 0.078f, 0.095f, 0.115f }, n);
    s.sphere (hair, { 0.0f, 0.018f, 1.665f }, { 0.09f, 0.098f, 0.105f }, n);
    if (longHair)
        s.loft (hair, { { 1.30f, 0.03f, 0.015f }, { 1.36f, 0.075f, 0.03f }, { 1.48f, 0.082f, 0.045f }, { 1.60f, 0.09f, 0.075f }, { 1.67f, 0.088f, 0.09f } }, n, 0.03f);
}

//==============================================================================
struct Chapel
{
    float W, L, H, eaves, bay, k;
    int bays;
    Scene::Opening window;
    explicit Chapel (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        eaves = juce::jmap (juce::jlimit (2.4f, 5.0f, H), 2.4f, 5.0f, 0.80f, 0.60f) * H; // sala baixa: as tesouras sobem
        bays = countFor (L, juce::jlimit (0.7f, 7.0f, 0.52f * juce::jmin (H, W)), 30);
        bay = L / static_cast<float> (bays);
        k = juce::jlimit (0.28f, 2.4f, juce::jmin (W / 8.0f, H / 6.0f));
        window = { 0.5f * bay, 0.17f * bay, 0.20f * H, 0.40f * H, 0.0f };
    }
};

inline void chapelBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Chapel n (view.p);
    const float W = n.W, H = n.H, mid = 0.5f * W, k = n.k, bay = n.bay, depth = 0.05f * juce::jmin (W, bay * 2.0f);
    const int to = juce::jmin (70, static_cast<int> (std::ceil (s.yBack / bay)));
    const Kit kit (s);
    auto floorM = material (view.p.floor);
    if (view.p.floor == tile)
        floorM = textured (texTile, { 0.62f, 0.36f, 0.24f }, 1.4f); // ladrilho de barro
    floorM.mirror = 0.35f;
    const auto wallM = material (view.p.walls), roofM = material (view.p.ceiling);
    const int wall = s.add (wallM), reveal = s.add (wallM.tinted ({ 1.1f, 1.05f, 0.95f })), floor = s.add (floorM), roof = s.add (roofM.tinted ({ 0.8f, 0.72f, 0.66f }));
    const int beam = s.add (textured (texWood, { 0.62f, 0.5f, 0.42f })), bench = s.add (textured (texWood, { 1.15f, 0.95f, 0.78f }));
    const int flame = s.add (glowing ({ 14.0f, 7.8f, 2.6f })), runner = s.add (textured (texFabric, rgb (0x8c2230), 1.0f));

    // Janelas: vidro claro com losangos de chumbo e um pouco de cor
    auto glass = glowing ({});
    const auto o = n.window;
    glass.code = [bay, o, mid] (Surface& f) {
        const float j = std::floor (f.pos.y / bay), y = (f.pos.y - j * bay - o.centre) / o.half, z = (f.pos.z - o.sill) / o.half;
        const float p = fract ((y + z) * 1.6f + 20.0f), q = fract ((y - z) * 1.6f + 20.0f), line = juce::jmin (p, 1.0f - p, juce::jmin (q, 1.0f - q));
        const float fine = 1.0f - smooth (0.05f, 0.3f, f.foot / o.half * 3.0f);
        const int id = static_cast<int> (hash01 (static_cast<int> ((y + z) * 1.6f + 20.0f), static_cast<int> ((y - z) * 1.6f + 20.0f), static_cast<int> (j)) * 5.0f);
        static const std::array<V3, 5> tones { rgb (0xffe9b8), rgb (0xffd890), rgb (0xfff2d4), rgb (0xffc870), rgb (0xe8e0a0) };
        const bool right = f.pos.x > mid;
        const float edge = juce::jmin (smooth (0.03f, 0.09f, line), smooth (0.0f, 0.05f, std::abs (y)));
        f.glow = tones[static_cast<std::size_t> (id)] * ((right ? V3 (0.75f, 0.85f, 1.1f) : V3 (2.8f, 2.4f, 1.8f)) * mix (1.0f, edge, fine));
    };
    const int panes = s.add (glass);

    s.shell (-1, -1, -1, floor, -1);
    s.casts = false;
    std::vector<Scene::Opening> windows;
    for (int i = 0; i < to; ++i)
    {
        windows.push_back (o);
        windows.back().centre += bay * static_cast<float> (i);
    }
    const float len = juce::jmax (s.yBack, bay * static_cast<float> (to));
    for (const bool right : { false, true })
    {
        const float x = right ? W : 0.0f, out = right ? depth : -depth;
        s.wall (wall, { x, 0.0f, 0.0f }, axisY, len, 0, n.eaves, windows, { out, 0.0f, 0.0f }, reveal, 8);
        for (const auto& w : windows)
            s.extrude (panes, { x + out, 0.0f, 0.0f }, axisY, axisZ, Scene::archOutline (w, 8), {});
        s.box (beam, { right ? W - 0.05f * k : 0.0f, 0.0f, 0.0f }, { right ? W : 0.05f * k, len, 0.16f * k }); // rodapé
    }

    // Parede do altar: arco com nicho e uma janela redonda acima
    const Scene::Opening apse { mid, 0.21f * W, 0.0f, 0.34f * H, 0.0f, juce::jmin (1.0f, 0.9f * H / W) };
    const float apseTop = Scene::archTop (apse, 0), eyeZ = juce::jmax (0.755f * H, apseTop + 0.09f * H), eyeR = 0.048f * H;
    s.wall (wall, {}, axisX, W, 0, n.eaves, { apse }, { 0.0f, -0.9f * k, 0.0f }, reveal, 12);
    s.extrude (wall, { 0.0f, 0.0f, n.eaves }, axisX, axisZ, { { 0, 0 }, { W, 0 }, { mid, H - n.eaves } }, {});
    if (apseTop > n.eaves)
        s.wall (wall, { 0.0f, 0.0f, 0.0f }, axisX, W, 0, n.eaves, {}, {}, wall);
    const int nook = s.add (plain (rgb (0x7690b8), 0.15f)); // fundo azul do nicho
    s.extrude (nook, { 0.0f, -0.9f * k, 0.0f }, axisX, axisZ, Scene::archOutline (apse, 12), {});
    std::vector<P2> round;
    std::vector<V3> ring, arch;
    for (int i = 0; i <= 28; ++i)
    {
        const float a = 2 * pi * static_cast<float> (i) / 28;
        if (i < 28)
            round.push_back ({ mid + eyeR * std::cos (a), eyeZ + eyeR * std::sin (a) });
        ring.push_back ({ mid + 1.06f * eyeR * std::cos (a), 0.02f, eyeZ + 1.06f * eyeR * std::sin (a) });
    }
    auto eyeM = glowing ({});
    eyeM.code = [mid, eyeZ, eyeR] (Surface& f) { f.glow = rose ((f.pos.x - mid) / eyeR * 0.6f, (f.pos.z - eyeZ) / eyeR * 0.6f, 0.8f) * V3 (3.2f, 2.6f, 2.0f) + rgb (0xffd890) * 0.6f; };
    s.extrude (s.add (eyeM), { 0.0f, 0.02f, 0.0f }, axisX, axisZ, round, {});
    s.tube (beam, ring, 0.12f * eyeR, 6);
    for (const auto& p : Scene::archCurve (apse, 14))
        arch.push_back ({ p.u, 0.03f * k, p.v });
    arch.insert (arch.begin(), { apse.centre - apse.half, 0.03f * k, 0.0f });
    arch.push_back ({ apse.centre + apse.half, 0.03f * k, 0.0f });
    s.tube (reveal, arch, 0.09f * k, 8);

    // Telhado: forro em duas águas, caibros e tesouras de madeira
    for (const float x : { 0.0f, W })
        s.quadUV (roof, { x, 0.0f, n.eaves }, { x, s.yBack, n.eaves }, { mid, s.yBack, H }, { mid, 0.0f, H }, { 0, 0 }, { s.yBack, 0 }, { s.yBack, 0.5f * W + H - n.eaves }, { 0, 0.5f * W + H - n.eaves });
    s.casts = true;
    const float t = 0.075f * k + 0.012f;
    const auto stick = [&] (V3 a, V3 b, float w) { // viga quadrada de a até b, no plano y = constante
        const V3 d = unit (b - a), side = cross (axisY, d) * w;
        const std::array<V3, 4> c { a - side - axisY * w, a + side - axisY * w, a + side + axisY * w, a - side + axisY * w };
        const V3 l = b - a;
        for (std::size_t i = 0; i < 4; ++i)
            s.quadUV (beam, c[i], c[(i + 1) % 4], c[(i + 1) % 4] + l, c[i] + l, { 0, 0 }, { 2 * w, 0 }, { 2 * w, length (l) }, { 0, length (l) });
    };
    for (int i = 0; i <= to; ++i)
    {
        const float y = juce::jmax (0.02f + t, bay * static_cast<float> (i)), rise = H - n.eaves, tie = n.eaves + 0.05f * rise;
        stick ({ 0.0f, y, tie }, { W, y, tie }, t);
        for (const float side : { -1.0f, 1.0f })
        {
            const float x = mid + side * mid;
            stick ({ x, y, n.eaves }, { mid, y, H - t }, 0.9f * t);
            stick ({ mid, y, tie + 0.12f * rise }, { mid + side * 0.25f * W, y, n.eaves + 0.46f * rise }, 0.6f * t);
            stick ({ x, y, n.eaves - 0.30f * rise }, { x - side * 0.10f * W, y, tie }, 0.6f * t); // mão-francesa
        }
        stick ({ mid, y, tie }, { mid, y, H - t }, 0.8f * t);
    }
    for (const float f : { 0.33f, 0.66f, 1.0f })
        for (const float side : { -1.0f, 1.0f })
            s.box (beam, { mid + side * mid * (1 - f) - 0.6f * t, 0.0f, mix (n.eaves, H, f) - 1.6f * t }, { mid + side * mid * (1 - f) + 0.6f * t, s.yBack, mix (n.eaves, H, f) - 0.2f * t });

    // Altar: degrau, mesa, cruz de madeira, velas e flores
    s.box (beam, { mid - 0.27f * W, -0.8f * k, 0.0f }, { mid + 0.27f * W, 0.9f * k, 0.15f * k });
    s.at ({ mid, 0.0f, 0.15f * k }, 0, k);
    const int linen = s.add (textured (texFabric, rgb (0xf0e8d6) * 1.35f));
    s.box (bench, { -0.8f, -0.45f, 0.0f }, { 0.8f, 0.15f, 0.88f });
    s.box (linen, { -0.86f, -0.5f, 0.86f }, { 0.86f, 0.2f, 0.92f });
    s.box (linen, { -0.35f, 0.16f, 0.35f }, { 0.35f, 0.21f, 0.9f });
    s.box (kit.brass, { -0.02f, 0.21f, 0.48f }, { 0.02f, 0.217f, 0.78f });
    s.box (kit.brass, { -0.09f, 0.21f, 0.64f }, { 0.09f, 0.217f, 0.68f });
    const float cross = juce::jmin (1.35f, (apseTop - 0.15f * k) / k - 1.35f);
    if (cross > 0.3f)
    {
        s.box (beam, { -0.05f, -0.82f, 0.95f }, { 0.05f, -0.74f, 1.05f + cross });
        s.box (beam, { -0.30f * cross, -0.82f, 0.98f + 0.68f * cross }, { 0.30f * cross, -0.74f, 1.08f + 0.68f * cross });
    }
    s.home();
    for (const float x : { -0.6f, -0.42f, 0.42f, 0.6f })
        candle (s, kit.brass, kit.cream, flame, { mid + x * k, -0.15f * k, 1.07f * k }, (std::abs (x) > 0.5f ? 0.34f : 0.24f) * k);
    const int leaf = s.add (plain (rgb (0x3f6a34), 0.25f));
    const std::array<int, 3> petals { s.add (plain (rgb (0xf4eee0) * 1.2f)), s.add (plain (rgb (0xe88a9a))), s.add (plain (rgb (0xf0c050))) };
    for (const float x : { -1.25f, 1.25f })
    {
        s.at ({ mid + x * k, 0.45f * k, 0.15f * k }, 0, k);
        s.lathe (kit.brass, {}, { { 0.1f, 0 }, { 0.05f, 0.12f }, { 0.06f, 0.4f }, { 0.13f, 0.66f }, { 0.14f, 0.7f }, { 0, 0.68f } }, 12);
        for (int i = 0; i < 34; ++i)
        {
            const float a = 2.4f * static_cast<float> (i), b = std::sqrt (static_cast<float> (i) / 34.0f);
            const V3 c (0.26f * b * std::cos (a), 0.26f * b * std::sin (a), 0.82f + 0.24f * std::sqrt (juce::jmax (0.0f, 1.0f - b * b)) + 0.05f * hash01 (i));
            s.sphere (i % 3 == 2 ? leaf : petals[static_cast<std::size_t> (hash (static_cast<std::uint32_t> (i)) % 3u)], c, 0.045f + 0.02f * hash01 (i, 3), 6);
        }
        s.home();
    }

    // Bancos, passadeira estreita e lanternas penduradas
    const float open = juce::jmax (0.95f, 0.13f * W);
    if (mid - open > 1.3f && H > 2.2f)
        for (float y = juce::jmax (0.24f * n.L, 2.2f * k); y < s.yBack - 1.0f; y += 1.05f)
        {
            pew (s, bench, 0.35f, mid - open, y);
            pew (s, bench, mid + open, W - 0.35f, y);
        }
    s.plane (runner, 0.006f, mid - juce::jmin (0.55f, 0.1f * W), mid + juce::jmin (0.55f, 0.1f * W), 0.9f * k, s.yBack);
    std::vector<V3> lamps;
    if (H > 2.6f)
        for (int i = 1; i < to; i += 2)
        {
            const float y = bay * static_cast<float> (i);
            if (y > s.eye.y - 2.0f || lamps.size() >= 8)
                break;
            for (const float x : { 0.24f * W, 0.76f * W })
            {
                const V3 p (x, y, 0.47f * H);
                s.cylinder (kit.black, p + axisZ * (0.3f * k), { x, y, n.eaves + 0.05f * (H - n.eaves) }, 0.008f, 0.008f, 4, false);
                s.at (p, 0, k);
                s.lathe (kit.black, {}, { { 0.0f, 0.3f }, { 0.05f, 0.26f }, { 0.13f, 0.2f }, { 0.13f, 0.19f } }, 8);
                s.lathe (kit.black, { 0.0f, 0.0f, -0.14f }, { { 0.0f, 0 }, { 0.10f, 0.0f }, { 0.10f, 0.03f }, { 0.0f, 0.03f } }, 8);
                for (int j = 0; j < 6; ++j)
                    s.cylinder (kit.black, { 0.095f * std::cos (pi * static_cast<float> (j) / 3), 0.095f * std::sin (pi * static_cast<float> (j) / 3), -0.12f }, { 0.12f * std::cos (pi * static_cast<float> (j) / 3), 0.12f * std::sin (pi * static_cast<float> (j) / 3), 0.2f }, 0.006f, 0.006f, 4, false);
                s.sphere (flame, { 0.0f, 0.0f, 0.02f }, { 0.035f, 0.035f, 0.07f }, 8);
                s.home();
                lamps.push_back (p);
            }
        }

    // Sol baixo pela esquerda
    const V3 dir = unit ({ 1.0f, 0.42f, -0.62f * H / W });
    auto sun = sunlight (dir, rgb (0xffc878) * 9.0f);
    sun.shadow = 1024;
    sun.beam = 0.012f * juce::jlimit (0.15f, 5.0f, 8.0f / W);
    sun.gobo = [dir, bay, o] (V3 p) -> V3 {
        const V3 q = p - dir * (p.x / dir.x);
        const float j = std::floor (q.y / bay), y = q.y - j * bay - o.centre;
        if (q.z < o.sill || std::abs (y) > o.half || q.z > Scene::archTop (o, y) || p.x < 0.02f)
            return {};
        const float a = (y + q.z - o.sill) / o.half * 1.6f + 20.0f, b = (y - q.z + o.sill) / o.half * 1.6f + 20.0f;
        const float line = juce::jmin (fract (a), 1.0f - fract (a), juce::jmin (fract (b), 1.0f - fract (b)));
        const float e = smooth (0.02f, 0.12f, line) * smooth (0.0f, 0.1f, 1.0f - std::abs (y) / o.half);
        return V3 (1.0f, 0.95f, 0.85f) * e;
    };
    s.lights.push_back (sun);
    s.lights.push_back (point ({ mid, 0.35f * k, 2.2f * k }, rgb (0xffb860) * (7.0f * k * k), 7.0f * k, 0.5f * k));
    s.lights.push_back (point ({ 0.12f * W, 0.45f * n.L, 0.35f * H }, rgb (0xffc890) * (0.10f * W * W), 1.3f * W, 0.25f * W)); // luz que volta do sol no chão
    for (const auto& l : lamps)
        s.lights.push_back (point (l, rgb (0xffa040) * (2.2f * k * k), 4.5f * k, 0.25f * k));
    s.ambientUp = rgb (0x9a8a78) * 0.50f;
    s.ambientSide = rgb (0x8d7f74) * 0.46f;
    s.ambientDown = rgb (0xa0703c) * 0.60f;
    s.fog = rgb (0x8a6a48) * 0.5f;
    s.fogDensity = 0.22f / juce::jmax (5.0f, n.L);
    s.contrast = 1.2f;
    s.bloom = 0.5f;
    s.occlusionRadius = juce::jlimit (0.15f, 0.8f, 0.07f * H);
    s.render (g);
}

inline void chapelLive (juce::Graphics& g, const ArenaView& v)
{
    const Chapel n (v.p);
    dust (g, v, { 0.1f * n.W, 0.05f * n.L, 0.2f }, { 0.75f * n.W, 0.7f * n.L, 0.55f * n.H }, 110, rgb (0xffe0a0), 0.65f, 0.7f);
    const float t = static_cast<float> (v.time);
    for (int i = 0; i < 4; ++i)
    {
        static const float xs[] { -0.6f, -0.42f, 0.42f, 0.6f };
        const float flicker = 0.75f + 0.25f * std::sin (t * (7.0f + static_cast<float> (i)) + 3.0f * std::sin (t * 2.3f + static_cast<float> (i)));
        haloAt (g, v, { 0.5f * n.W + xs[i] * n.k, -0.15f * n.k, (1.35f + (i == 0 || i == 3 ? 0.34f : 0.24f)) * n.k }, 0.35f * n.k, juce::Colour (0xffffb050).withAlpha ((0.25f + 0.25f * v.tail + 0.2f * v.hit) * flicker));
    }
}

//==============================================================================
struct Hall
{
    float W, L, H, k, mid, half, stage, spring, squash, depth, apron;
    explicit Hall (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        k = juce::jlimit (0.2f, 1.6f, juce::jmin (W / 18.0f, H / 9.0f)); // tamanho das peças
        mid = 0.5f * W;
        half = 0.30f * W;
        stage = juce::jmin (1.0f, 0.12f * H);
        spring = 0.50f * H;
        squash = juce::jmin (1.0f, 0.13f * H / half);
        depth = juce::jlimit (0.8f, 9.0f, 0.38f * W);
        apron = juce::jmin (0.05f * L, 0.5f * p.sourceY * L);
    }
};

inline void hallBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Hall n (view.p);
    const float W = n.W, H = n.H, L = n.L, k = n.k, mid = n.mid, half = n.half;
    const Kit kit (s);
    auto floorM = view.p.floor == wood ? textured (texParquet, { 0.8f, 0.66f, 0.55f }) : material (view.p.floor);
    floorM.mirror = 0.55f;
    const V3 cream (1.35f, 1.25f, 1.12f);
    const auto wallM = view.p.walls == plaster ? material (plaster).tinted (cream) : material (view.p.walls);
    const auto ceilM = view.p.ceiling == plaster ? material (plaster).tinted (cream) : material (view.p.ceiling);
    const int wall = s.add (wallM), floor = s.add (floorM), ceiling = s.add (ceilM), trim = s.add (wallM.tinted ({ 1.25f, 1.15f, 1.0f }));
    const int gold = s.add (metal (rgb (0xc98f36), 0.62f)), boards = s.add ([] { auto m = textured (texPlanks, { 1.25f, 1.0f, 0.75f }); m.gloss = 0.7f; return m; }());
    const int panel = s.add (textured (texWood, { 1.1f, 0.78f, 0.52f })), velvet = s.add (textured (texFabric, rgb (0xb01824) * 1.2f)), seat = s.add (textured (texFabric, rgb (0xa01a26) * 1.1f));
    const int bulb = s.add (glowing (rgb (0xffd9a0) * 9.0f)), dim = s.add (glowing (rgb (0xffc070) * 3.5f)), dark = s.add (plain (rgb (0x17110f), 0.2f)), skin = s.add (plain (rgb (0x8a5f48))), suit = s.add (plain (rgb (0x201c22), 0.2f));

    const std::array<int, 4> hairs { dark, s.add (plain (rgb (0x3a2418), 0.45f)), s.add (plain (rgb (0x6a4a2c), 0.45f)), s.add (plain (rgb (0x8a8480), 0.4f)) };
    const std::array<int, 4> coats { suit, s.add (plain (rgb (0x2c3450), 0.2f)), s.add (plain (rgb (0x4a2438), 0.2f)), s.add (plain (rgb (0x5a5248), 0.2f)) };

    // Friso dourado das frentes de balcão
    auto frieze = metal (rgb (0xb98a40), 0.5f);
    frieze.code = [k] (Surface& f) {
        const float u = fract (f.u / (0.9f * k)) - 0.5f, v = f.normal.z > 0.9f ? 0.0f : 1.0f;
        const float z = fract (f.pos.z * 3.0f), d = std::abs (std::hypot (u, 0.6f * (z - 0.5f)) - 0.25f);
        const float line = v * smooth (0.07f, 0.03f, d) * (1.0f - smooth (0.1f, 0.4f, f.foot / k * 3.0f));
        f.albedo = mix (rgb (0xe9d6b0), f.albedo * 1.3f, 0.25f + 0.75f * line);
        f.spec = mix (0.04f, 0.6f, line);
    };
    const int front = s.add (frieze);

    s.shell (-1, wall, wall, floor, ceiling);

    // Boca de cena, palco com concha de madeira e órgão
    const Scene::Opening mouth { mid, half, n.stage, n.spring, 0.0f, n.squash };
    const float top = Scene::archTop (mouth, 0), back = -n.depth;
    s.casts = false;
    s.wall (wall, {}, axisX, W, 0, H, { mouth }, { 0.0f, -0.3f * k, 0.0f }, gold, 14);
    for (const float r : { 1.0f, 1.045f, 1.10f })
    {
        std::vector<V3> frame;
        auto o = mouth;
        o.half *= r;
        o.squash = (top - n.spring + (r - 1) * half) / o.half;
        frame.push_back ({ mid - o.half, 0.05f * k, n.stage });
        for (const auto& p : Scene::archCurve (o, 14)) frame.push_back ({ p.u, 0.05f * k, p.v });
        frame.push_back ({ mid + o.half, 0.05f * k, n.stage });
        s.tube (r > 1.02f && r < 1.06f ? trim : gold, frame, (r > 1.02f && r < 1.06f ? 0.20f : 0.10f) * k, 8);
    }
    s.quad (boards, { mid - half, back, n.stage }, { mid + half, back, n.stage }, { mid + half, n.apron, n.stage }, { mid - half, n.apron, n.stage });
    s.casts = true;
    s.box (panel, { mid - half * 1.05f, 0.0f, 0.0f }, { mid + half * 1.05f, n.apron, n.stage });
    s.box (gold, { mid - half * 1.06f, 0.0f, n.stage - 0.06f * k }, { mid + half * 1.06f, n.apron + 0.02f, n.stage + 0.02f * k });
    s.casts = false;
    const float inner = 0.72f * half, shellTop = juce::jmin (top + 0.05f * H, 0.95f * H);
    for (const float side : { -1.0f, 1.0f })
        for (int i = 0; i < 4; ++i) // painéis da concha, em leque
        {
            const float a = static_cast<float> (i) / 4, b = static_cast<float> (i + 1) / 4, x0 = mid + side * mix (half * 1.12f, inner, a), x1 = mid + side * mix (half * 1.12f, inner, b) ;
            s.quad (panel, { x0, back * a, n.stage }, { x1, back * b, n.stage }, { x1, back * b, shellTop }, { x0, back * a, shellTop });
        }
    s.quad (panel, { mid - half * 1.12f, 0.0f, shellTop }, { mid + half * 1.12f, 0.0f, shellTop }, { mid + inner, back, 0.9f * shellTop }, { mid - inner, back, 0.9f * shellTop });
    s.quad (panel, { mid - inner, back, n.stage }, { mid + inner, back, n.stage }, { mid + inner, back, shellTop }, { mid - inner, back, shellTop });
    const float oz = n.stage + 0.24f * (top - n.stage), oh = 0.62f * (top - n.stage);
    s.box (panel, { mid - 0.62f * half, back, n.stage }, { mid + 0.62f * half, back + 0.5f * k, oz });
    s.box (gold, { mid - 0.64f * half, back, oz - 0.05f * k }, { mid + 0.64f * half, back + 0.56f * k, oz });
    const int tin = s.add (metal (rgb (0xd9c08a), 0.72f));
    const int pipes = 27;
    for (int i = 0; i < pipes; ++i)
    {
        const float t = 2.0f * (static_cast<float> (i) + 0.5f) / pipes - 1.0f, a = std::abs (t);
        const float h = oh * (a < 0.34f ? 0.95f - 0.75f * a : (a < 0.72f ? 0.48f + 0.55f * (a - 0.34f) : 0.92f - 1.3f * (a - 0.72f))), r = 0.40f * half / pipes * 1.12f;
        const V3 b (mid + t * 0.58f * half, back + 0.32f * k, oz);
        s.cylinder (tin, b, b + axisZ * (0.1f * h), 0.35f * r, r, 10, false);
        s.cylinder (tin, b + axisZ * (0.1f * h), b + axisZ * h, r, r, 10);
        s.box (dark, b + V3 (-0.5f * r, 0.8f * r, 0.13f * h), b + V3 (0.5f * r, 1.04f * r, 0.155f * h));
    }

    // Cortina recolhida dos lados e bandô em festões
    const auto drape = [&] (float x0, float x1, float z0Left, float z0Right, float zTop, float y, float folds, float amp) {
        constexpr int cols = 96, rows = 6;
        const auto pt = [&] (int i, int j) {
            const float u = static_cast<float> (i) / cols, w = static_cast<float> (j) / rows, z = mix (mix (z0Left, z0Right, u), zTop, w);
            return V3 (mix (x0, x1, u), y + amp * (0.75f + 0.25f * w) * std::sin (u * folds * 2 * pi + 0.5f * std::sin (w * 3.0f)), z);
        };
        const auto nm = [&] (int i, int j) { return unit (cross (pt (i + 1, j) - pt (i - 1, j), pt (i, j + 1) - pt (i, j - 1))); };
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i)
            {
                const auto uv = [&] (int a, int b) { return P2 { 0.02f * static_cast<float> (a), 0.3f * static_cast<float> (b) }; };
                s.tri (velvet, pt (i, j), pt (i + 1, j), pt (i + 1, j + 1), nm (i, j), nm (i + 1, j), nm (i + 1, j + 1), uv (i, j), uv (i + 1, j), uv (i + 1, j + 1));
                s.tri (velvet, pt (i, j), pt (i + 1, j + 1), pt (i, j + 1), nm (i, j), nm (i + 1, j + 1), nm (i, j + 1), uv (i, j), uv (i + 1, j + 1), uv (i, j + 1));
            }
    };
    s.casts = true;
    const float cy = -0.45f * k, amp = 0.09f * k;
    drape (mid - half * 1.02f, mid - half * 0.72f, n.stage, n.stage, top, cy, 9, amp);
    drape (mid + half * 0.72f, mid + half * 1.02f, n.stage, n.stage, top, cy, 9, amp);
    for (int i = 0; i < 5; ++i) // festões
    {
        const float x0 = mid - half + 0.4f * half * static_cast<float> (i), x1 = x0 + 0.4f * half, drop = 0.13f * (top - n.stage);
        constexpr int cols = 16, rows = 7;
        const auto pt = [&] (int a, int b) {
            const float u = static_cast<float> (a) / cols, w = static_cast<float> (b) / rows, sag = std::sin (pi * u);
            return V3 (mix (x0, x1, u), cy + 0.22f * k + 0.05f * k * std::sin (w * 4.5f * pi) * sag, top + 0.03f * H - w * (0.55f * drop + 0.02f * H + drop * sag));
        };
        const auto nm = [&] (int a, int b) { return unit (cross (pt (a + 1, b) - pt (a - 1, b), pt (a, b + 1) - pt (a, b - 1))); };
        for (int b = 0; b < rows; ++b)
            for (int a = 0; a < cols; ++a)
            {
                s.tri (velvet, pt (a, b), pt (a + 1, b), pt (a + 1, b + 1), nm (a, b), nm (a + 1, b), nm (a + 1, b + 1), {}, { 0.1f, 0 }, { 0.1f, 0.1f });
                s.tri (velvet, pt (a, b), pt (a + 1, b + 1), pt (a, b + 1), nm (a, b), nm (a + 1, b + 1), nm (a, b + 1), {}, { 0.1f, 0.1f }, { 0, 0.1f });
            }
        std::vector<V3> fringe;
        for (int a = 0; a <= cols; ++a) fringe.push_back (pt (a, rows));
        s.tube (gold, fringe, 0.05f * k, 5);
    }

    // Moldura da parede da frente: pilastras, cornija dourada e medalhão com lira
    s.casts = true;
    const float cz = 0.885f * H, pw = 0.022f * W;
    for (const float x : { mid - 1.30f * half, mid + 1.30f * half })
    {
        s.box (trim, { x - pw, 0.0f, 0.0f }, { x + pw, 0.12f * k, cz });
        for (const float q : { -0.5f, 0.0f, 0.5f })
            s.box (wall, { x + (q - 0.12f) * pw, 0.0f, 0.06f * H }, { x + (q + 0.12f) * pw, 0.135f * k, 0.80f * H });
        s.box (gold, { x - 1.25f * pw, 0.0f, 0.82f * H }, { x + 1.25f * pw, 0.2f * k, 0.85f * H });
        s.box (trim, { x - 1.3f * pw, 0.0f, 0.0f }, { x + 1.3f * pw, 0.18f * k, 0.05f * H });
    }
    s.box (trim, { 0.0f, 0.0f, cz }, { W, 0.22f * k, cz + 0.03f * H });
    s.box (gold, { 0.0f, 0.0f, cz + 0.03f * H }, { W, 0.28f * k, cz + 0.038f * H });
    s.box (gold, { 0.0f, 0.0f, cz - 0.012f * H }, { W, 0.16f * k, cz - 0.004f * H });
    const float mr = juce::jmin (0.055f * H, 0.40f * (cz - top)), mz = 0.5f * (cz + top) + 0.1f * mr;
    s.cylinder (wall, { mid, 0.0f, mz }, { mid, 0.06f * k, mz }, mr, mr, 32);
    for (const float q : { 1.0f, 0.86f })
    {
        std::vector<V3> hoop;
        for (int i = 0; i <= 36; ++i)
            hoop.push_back ({ mid + q * mr * std::cos (pi * static_cast<float> (i) / 18), 0.08f * k, mz + q * mr * std::sin (pi * static_cast<float> (i) / 18) });
        s.tube (gold, hoop, 0.05f * mr, 6);
    }
    for (const float side : { -1.0f, 1.0f })
    {
        std::vector<V3> arm, leaf;
        for (int i = 0; i <= 14; ++i)
        {
            const float t = static_cast<float> (i) / 14;
            arm.push_back ({ mid + side * mr * (0.10f + 0.34f * std::sin (pi * juce::jmin (1.0f, 1.18f * t)) + 0.10f * t), 0.1f * k, mz + mr * (-0.55f + 1.05f * t) });
            leaf.push_back ({ mid + side * mr * (1.15f + 2.6f * t), 0.09f * k, mz + mr * (-0.25f + 0.42f * std::sin (t * 2.2f * pi) * (1.0f - 0.5f * t)) });
        }
        s.tube (gold, arm, 0.055f * mr, 6);
        s.tube (gold, leaf, 0.05f * mr, 6);
        for (int i = 1; i < 9; ++i)
            s.sphere (gold, leaf[static_cast<std::size_t> (i + 3)] + V3 (0.0f, 0.0f, (i & 1) != 0 ? 0.17f * mr : -0.17f * mr), { 0.15f * mr, 0.03f * k, 0.08f * mr }, 8);
    }
    for (int i = -2; i <= 2; ++i)
        s.cylinder (gold, { mid + 0.09f * mr * static_cast<float> (i), 0.1f * k, mz - 0.5f * mr }, { mid + 0.09f * mr * static_cast<float> (i), 0.1f * k, mz + 0.38f * mr }, 0.014f * mr, 0.014f * mr, 5, false);
    s.box (gold, { mid - 0.42f * mr, 0.08f * k, mz + 0.36f * mr }, { mid + 0.42f * mr, 0.12f * k, mz + 0.43f * mr });
    s.casts = false;

    // Piano no palco
    s.at ({ mid + 0.10f * half, 0.42f * back, n.stage }, 0.12f, juce::jmin (1.5f, 0.22f * half, 0.3f * (top - n.stage)));
    grandPiano (s, kit);
    s.home();

    // Balcões laterais: duas ordens, com colunas, luzes e gente
    const float bw = 0.095f * W, bay = juce::jmax (1.2f, L / static_cast<float> (countFor (L, 0.3f * H, 16)));
    const int bays = static_cast<int> (std::ceil (s.yBack / bay));
    std::vector<V3> sconces;
    if (H > 3.0f)
        for (const float z : { 0.27f * H, 0.50f * H })
            for (const float side : { -1.0f, 1.0f })
            {
                const float x = side < 0 ? 0.0f : W, xe = x - side * bw, rail = juce::jmin (0.9f, 0.075f * H), slab = 0.028f * H, y0 = 0.045f * L;
                const auto lohi = [&] (float a, float b, float ya, float yb, float za, float zb, int m) { s.box (m, { juce::jmin (a, b), ya, za }, { juce::jmax (a, b), yb, zb }); };
                lohi (x, xe, y0, s.yBack, z - slab, z, trim);
                lohi (xe, xe + side * 0.08f * k, y0, s.yBack, z - 0.6f * slab, z + rail, front);
                lohi (xe - side * 0.05f * k, xe + side * 0.13f * k, y0, s.yBack, z + rail, z + rail + 0.07f * k, seat);
                lohi (xe - side * 0.03f * k, xe + side * 0.1f * k, y0, s.yBack, z - 0.8f * slab, z - 0.5f * slab, gold);
                for (int i = 0; i <= bays; ++i)
                {
                    const float y = juce::jmax (y0 + 0.1f * k, bay * static_cast<float> (i));
                    const float below = z < 0.4f * H ? 0.0f : 0.27f * H;
                    s.lathe (trim, { xe + side * 0.22f * k, y, below }, { { 0.17f * k, 0 }, { 0.17f * k, 0.15f * k }, { 0.10f * k, 0.25f * k }, { 0.085f * k, z - slab - below - 0.4f * k }, { 0.16f * k, z - slab - below - 0.1f * k }, { 0.18f * k, z - slab - below } }, 10);
                    const V3 lamp (xe - side * 0.09f * k, y + 0.5f * bay, z + 0.55f * rail);
                    s.sphere (bulb, lamp, 0.075f * k, 8);
                    s.sphere (gold, lamp - axisZ * (0.1f * k), { 0.05f * k, 0.05f * k, 0.06f * k }, 6);
                    s.sphere (dim, { mix (x, xe, 0.5f), y + 0.5f * bay, z - slab - 0.02f * k }, { 0.12f * k, 0.12f * k, 0.05f * k }, 8);
                    if (y < s.eye.y)
                        sconces.push_back ({ mix (x, xe, 0.8f), y + 0.5f * bay, z + 0.7f * rail });
                }
                const float headR = juce::jmin (0.115f, 0.15f * k);
                for (float y = y0 + 0.5f; y < juce::jmin (s.yBack, 45.0f); y += 0.62f)
                    if (hash01 (static_cast<int> (y * 10), side < 0 ? 1 : 2, static_cast<int> (z * 10)) > 0.25f)
                    {
                        const V3 p (xe + side * (0.45f + 0.1f * hash01 (static_cast<int> (y * 9))), y, z + rail + 0.16f);
                        s.sphere (hash01 (static_cast<int> (y * 7)) > 0.5f ? skin : dark, p, { headR, headR, 1.2f * headR }, 6);
                        s.sphere (suit, p - axisZ * (2.6f * headR), { 1.9f * headR, 1.6f * headR, 1.9f * headR }, 6);
                    }
            }

    // Teto em caixotões, com a moldura e os lustres
    const int nx = 5, ny = juce::jmin (30, countFor (s.yBack, W / 5.0f, 30));
    const float th = 0.018f * H + 0.02f, tw = 0.012f * W;
    for (int i = 0; i <= nx; ++i)
        s.box (trim, { W * static_cast<float> (i) / nx - tw, 0.0f, H - th }, { W * static_cast<float> (i) / nx + tw, s.yBack, H });
    for (int j = 0; j <= ny; ++j)
        s.box (trim, { 0.0f, s.yBack * static_cast<float> (j) / static_cast<float> (ny) - tw, H - th }, { W, s.yBack * static_cast<float> (j) / static_cast<float> (ny) + tw, H });
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < ny; ++j)
            s.cylinder (gold, { W * (static_cast<float> (i) + 0.5f) / nx, s.yBack * (static_cast<float> (j) + 0.5f) / static_cast<float> (ny), H - 0.6f * th }, { W * (static_cast<float> (i) + 0.5f) / nx, s.yBack * (static_cast<float> (j) + 0.5f) / static_cast<float> (ny), H }, 0.018f * W, 0.045f * W, 12);
    std::vector<V3> crowns;
    if (H > 2.8f)
        for (const float f : { 0.17f, 0.42f })
        {
            const V3 c (mid, juce::jmin (f * L, s.eye.y - 0.45f * H), 0.80f * H);
            const float r = juce::jmin (0.062f * W, 0.1f * H);
            if (c.y < 0.02f * L)
                continue;
            s.cylinder (gold, c, { c.x, c.y, H }, 0.03f * r, 0.03f * r, 5, false);
            for (int ring = 0; ring < 3; ++ring)
            {
                const float rr = r * (1.0f - 0.3f * static_cast<float> (ring)), z = c.z + 0.42f * r * static_cast<float> (ring) - 0.3f * r;
                const int count = 18 - 4 * ring;
                std::vector<V3> hoop;
                for (int i = 0; i <= 24; ++i)
                    hoop.push_back ({ c.x + rr * std::cos (pi * static_cast<float> (i) / 12), c.y + rr * std::sin (pi * static_cast<float> (i) / 12), z });
                s.tube (gold, hoop, 0.035f * r, 5);
                for (int i = 0; i < count; ++i)
                {
                    const float a = 2 * pi * static_cast<float> (i) / static_cast<float> (count);
                    const V3 p (c.x + rr * std::cos (a), c.y + rr * std::sin (a), z);
                    s.sphere (bulb, p + axisZ * (0.11f * r), { 0.045f * r, 0.045f * r, 0.075f * r }, 6);
                    s.sphere (dim, p - axisZ * (0.12f * r), { 0.035f * r, 0.035f * r, 0.09f * r }, 5);
                }
            }
            for (int i = 0; i < 40; ++i) // pingentes de cristal
            {
                const float b = 1.0f - 2.0f * (static_cast<float> (i) + 0.5f) / 40.0f, a = 2.39996f * static_cast<float> (i), q = std::sqrt (1.0f - b * b);
                s.sphere (i % 3 == 0 ? bulb : dim, c + V3 (0.34f * r * q * std::cos (a), 0.34f * r * q * std::sin (a), (0.34f * b - 0.5f) * r), { 0.035f * r, 0.035f * r, 0.06f * r }, 5);
            }
            crowns.push_back (c);
        }

    // Plateia: poltronas vermelhas e cabeças, com o corredor central livre
    const float open = juce::jmax (1.25f, 0.085f * W), from = juce::jmax (n.apron + 0.13f * L, 1.0f);
    if (mid - open - bw > 1.0f && H > 2.4f)
    {
        s.inMirror = false; // os encostos já escondem o piso entre as fileiras
        const float step = juce::jmax (0.62f, W / 38.0f), rowStep = juce::jmax (1.0f, s.yBack / 46.0f);
        for (float y = from; y < s.yBack - 0.8f; y += rowStep)
            for (const float side : { -1.0f, 1.0f })
                for (float d = open + 0.3f; d < mid - bw * 0.25f - 0.35f; d += step)
                {
                    const V3 p (mid + side * d, y, 0.0f);
                    const float px = s.pixels (p);
                    if (s.eye.y - y < 0.9f)
                        continue;
                    s.at (p);
                    if (px > 55)
                    {
                        s.cushion (seat, { -0.26f, 0.36f, 0.36f }, { 0.26f, 0.47f, 0.98f }, 0.05f, px > 160 ? 16 : 8);
                        s.cushion (seat, { -0.25f, -0.1f, 0.36f }, { 0.25f, 0.4f, 0.5f }, 0.05f, 8);
                        s.box (panel, { -0.31f, -0.05f, 0.0f }, { -0.27f, 0.42f, 0.64f });
                        s.box (panel, { 0.27f, -0.05f, 0.0f }, { 0.31f, 0.42f, 0.64f });
                    }
                    else
                        s.box (seat, { -0.27f, 0.3f, 0.2f }, { 0.27f, 0.45f, 0.98f });
                    const float who = hash01 (static_cast<int> (d * 20), static_cast<int> (y * 20), side < 0 ? 3 : 4);
                    if (who < 0.62f && s.eye.y - y > 3.2f)
                    {
                        const float lean = 0.05f * (who - 0.3f), tall = 0.09f * hash01 (static_cast<int> (d * 31), static_cast<int> (y * 13));
                        if (px > 55)
                            s.sphere (skin, { lean, 0.185f, 1.10f + tall }, { 0.075f, 0.085f, 0.13f }, 10);
                        s.sphere (hairs[static_cast<std::size_t> (who * 12) % 4], { lean, 0.2f, 1.16f + tall }, { 0.095f, 0.105f, 0.125f }, px > 55 ? 10 : 5);
                        s.sphere (coats[static_cast<std::size_t> (who * 29) % 4], { lean, 0.2f, 0.88f + tall }, { 0.23f, 0.13f, 0.17f }, px > 55 ? 10 : 5);
                    }
                    s.home();
                }
        s.inMirror = true;
    }

    // Luz: refletores no palco, lustres, arandelas
    const float K = juce::jmax (W, H), stageW = 2 * half;
    const V3 focus (mid, 0.35f * back, n.stage);
    for (int i = 0; i < 4; ++i)
    {
        const float x = mid + stageW * (static_cast<float> (i) - 1.5f) * 0.42f;
        s.lights.push_back (spot ({ x, 0.10f * L + 0.12f * K, 0.93f * H }, focus + axisX * (0.11f * stageW * (1.5f - static_cast<float> (i))), rgb (i % 3 == 0 ? 0xffd8a8 : 0xfff0d8) * (0.34f * K * K), 1.8f * K, 9.0f, 0.5f)
                                .with (0.011f * 24.0f / K, i == 1 ? 512 : 0));
    }
    s.lights.push_back (point ({ mid, 0.5f * back, 0.86f * top }, rgb (0xffd09a) * (0.15f * stageW * stageW), 1.2f * stageW, 0.2f * stageW));
    for (const auto& c : crowns)
        s.lights.push_back (point (c - axisZ * (0.06f * H), rgb (0xffdcae) * (0.10f * K * K), 1.1f * K, 0.12f * K));
    for (std::size_t i = 0; i < sconces.size(); i += juce::jmax (std::size_t { 1 }, sconces.size() / 7))
        s.lights.push_back (point (sconces[i], rgb (0xffc078) * (0.010f * K * K), 0.28f * K, 0.04f * K));
    s.ambientUp = rgb (0x7c6a68) * 0.46f;
    s.ambientSide = rgb (0x78605c) * 0.44f;
    s.ambientDown = rgb (0x8a6450) * 0.46f;
    s.fog = rgb (0x5a4a58) * 0.45f;
    s.fogDensity = 0.20f / juce::jmax (8.0f, L);
    s.exposure = juce::jlimit (1.0f, 2.2f, 11.0f / K); // sala pequena não tem balcões nem lustres
    s.contrast = 1.3f;
    s.bloom = 0.55f;
    s.occlusionRadius = juce::jlimit (0.2f, 0.9f, 0.05f * H);
    s.render (g);
}

inline void hallLive (juce::Graphics& g, const ArenaView& v)
{
    const Hall n (v.p);
    dust (g, v, { n.mid - n.half, 0, n.stage }, { n.mid + n.half, 0.3f * n.L, 0.85f * n.H }, 80, rgb (0xffe6c0), 0.5f, 0.6f);
    haloAt (g, v, { n.mid, -0.4f * n.depth, n.stage + 0.12f * n.H }, 0.9f * n.half, juce::Colour (0xffffc070).withAlpha (0.05f + 0.20f * v.tail + 0.22f * v.hit));
}

//==============================================================================
struct Studio
{
    float W, L, H, k, wx0, wx1, wz0, wz1, sign;
    explicit Studio (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        k = juce::jlimit (0.32f, 3.2f, juce::jmin (W / 6.0f, H / 3.2f));
        wx0 = 0.29f * W; wx1 = 0.71f * W;                 // janela da técnica
        wz0 = juce::jmin (0.95f, 0.30f * H); wz1 = 0.60f * H;
        sign = 0.70f * H;
    }
};

inline V3 clampTone (int i) { static const std::array<V3, 6> c { rgb (0x50d8ff), rgb (0xff6a7a), rgb (0x8cf08c), rgb (0xffc850), rgb (0xc080ff), rgb (0x50a0ff) }; return c[static_cast<std::size_t> (juce::jlimit (0, 5, i))]; }

inline void studioBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Studio n (view.p);
    const float W = n.W, H = n.H, k = n.k, mid = 0.5f * W;
    const Kit kit (s, rgb (0x0f5a62));
    auto floorM = material (view.p.floor);
    floorM.mirror = 0.55f;
    const auto wallM = material (view.p.walls), ceilM = material (view.p.ceiling);
    const int wall = s.add (wallM.tinted ({ 0.75f, 0.68f, 0.62f })), floor = s.add (floorM.tinted ({ 0.92f, 0.85f, 0.8f })), ceiling = s.add (ceilM.tinted ({ 0.45f, 0.45f, 0.5f }));
    const int slat = s.add (view.p.walls == wood ? textured (texWood, { 1.2f, 0.98f, 0.8f }) : wallM.tinted ({ 1.15f, 1.12f, 1.08f }));
    const int cloud = s.add (textured (texFabric, rgb (0xcfc4ae))), felt = s.add (textured (texFabric, rgb (0x4a7a84) * 1.5f)), frame = s.add (textured (texWood, { 0.5f, 0.4f, 0.34f }));
    const int warm = s.add (glowing (rgb (0xffc880) * 7.0f)), coolLed = s.add (glowing (rgb (0x46d8ff) * 2.4f));

    s.shell (-1, wall, wall, floor, ceiling);

    // Parede da frente com a janela da técnica
    const Scene::Opening window { mid, 0.5f * (n.wx1 - n.wx0), n.wz0, n.wz1, -1.0f };
    s.wall (wall, {}, axisX, W, 0, H, { window }, { 0.0f, -0.22f * k, 0.0f }, frame);
    const float b = 0.07f * k;
    s.box (frame, { n.wx0 - b, 0.0f, n.wz0 - b }, { n.wx1 + b, 0.06f * k, n.wz0 });
    s.box (frame, { n.wx0 - b, 0.0f, n.wz1 }, { n.wx1 + b, 0.06f * k, n.wz1 + b });
    s.box (frame, { n.wx0 - b, 0.0f, n.wz0 }, { n.wx0, 0.06f * k, n.wz1 });
    s.box (frame, { n.wx1, 0.0f, n.wz0 }, { n.wx1 + b, 0.06f * k, n.wz1 });

    // A técnica do outro lado do vidro: mesa, telas, monitores e quem grava
    const float back = -2.6f * k, rx0 = n.wx0 - 0.8f * k, rx1 = n.wx1 + 0.8f * k;
    const int teal2 = s.add (plain (rgb (0x0c1218), 0.4f));
    const int teal = s.add (textured (texFabric, rgb (0x2a4a58)));
    s.casts = false;
    s.quad (teal, { rx0, back, 0.0f }, { rx1, back, 0.0f }, { rx1, back, H }, { rx0, back, H });
    s.quad (teal, { rx0, back, 0.0f }, { rx0, -0.2f * k, 0.0f }, { rx0, -0.2f * k, H }, { rx0, back, H });
    s.quad (teal, { rx1, back, 0.0f }, { rx1, -0.2f * k, 0.0f }, { rx1, -0.2f * k, H }, { rx1, back, H });
    s.quad (cloud, { rx0, back, 0.75f * H }, { rx1, back, 0.75f * H }, { rx1, 0.0f, 0.75f * H }, { rx0, 0.0f, 0.75f * H });
    for (int i = 0; i < 7; ++i) // estante com luz
    {
        const float x = mix (rx0, rx1, (static_cast<float> (i) + 0.5f) / 7);
        s.box (slat, { x - 0.10f * k, back, 0.0f }, { x + 0.10f * k, back + 0.12f * k, 0.72f * H });
    }
    s.box (warm, { rx0, back + 0.02f, 0.70f * H }, { rx1, back + 0.05f * k, 0.715f * H });
    const float wz = n.wz1 - n.wz0;
    for (const float x : { mid - 0.17f * W, mid + 0.17f * W })
    {
        s.cushion (kit.black, { x - 0.17f * wz, -1.1f * k, n.wz0 + 0.12f * wz }, { x + 0.17f * wz, -0.85f * k, n.wz0 + 0.62f * wz }, 0.02f * k, 12);
        s.cylinder (kit.cream, { x, -0.86f * k, n.wz0 + 0.28f * wz }, { x, -0.84f * k, n.wz0 + 0.28f * wz }, 0.11f * wz, 0.11f * wz, 16);
        s.sphere (kit.black, { x, -0.85f * k, n.wz0 + 0.28f * wz }, { 0.04f * wz, 0.02f * k, 0.04f * wz }, 10);
        s.sphere (kit.chrome, { x, -0.86f * k, n.wz0 + 0.49f * wz }, { 0.045f * wz, 0.02f * k, 0.045f * wz }, 10);
    }
    s.box (kit.black, { n.wx0 - 0.1f * k, -0.75f * k, n.wz0 - 0.1f * k }, { n.wx1 + 0.1f * k, -0.35f * k, n.wz0 + 0.05f * wz });
    auto meters = plain (rgb (0x101216));
    meters.code = [k] (Surface& f) { // telas e medidores da mesa
        const float u = f.pos.x / (0.05f * k), c = fract (u), level = 0.35f + 0.6f * hash01 (static_cast<int> (std::floor (u)), 4), v = fract (f.v / (0.16f * k));
        if (c > 0.25f && c < 0.75f && v < level)
            f.glow = (v > 0.75f ? rgb (0xff5030) : v > 0.55f ? rgb (0xffc840) : rgb (0x40e080)) * 1.6f;
    };
    s.quad (s.add (meters), { n.wx0, -0.75f * k, n.wz0 + 0.06f * wz }, { n.wx1, -0.75f * k, n.wz0 + 0.06f * wz }, { n.wx1, -0.80f * k, n.wz0 + 0.06f * wz + 0.09f * k }, { n.wx0, -0.80f * k, n.wz0 + 0.06f * wz + 0.09f * k });
    const int hair = s.add (plain (rgb (0x15100e))), skin = s.add (plain (rgb (0xa8765a))), shirt = s.add (plain (rgb (0x7a2c28)));
    s.at ({ mid - 0.03f * W, -1.55f * k, juce::jmax (0.0f, n.wz0 + 0.55f * wz - 1.58f * juce::jmin (1.2f, k)) }, pi, juce::jmin (1.2f, k));
    person (s, shirt, skin, hair, 0, 120);
    s.home();
    auto daw = glowing ({});
    const float qx = mid + 0.075f * W, qz = n.wz0 + 0.42f * wz, qw = 0.045f * W, qh = 0.16f * wz;
    daw.code = [=] (Surface& f) { // tela com as pistas gravadas
        const float u = (f.pos.x - qx) / qw, z = (f.pos.z - qz) / qh, row = std::floor ((z + 1) * 3.0f), y = std::abs (fract ((z + 1) * 3.0f) - 0.5f) * 2.4f;
        const bool on = y < 0.2f + 0.8f * noise ((u + 2) * 20.0f, row * 3 + 0.5f) && hash01 (static_cast<int> ((u + 1) * 3), static_cast<int> (row)) > 0.3f;
        f.glow = rgb (0x1c2836) + (on ? clampTone (static_cast<int> (row)) * 1.8f : V3());
    };
    s.box (teal2, { qx - 1.08f * qw, -1.37f * k, qz - 1.12f * qh }, { qx + 1.08f * qw, -1.34f * k, qz + 1.12f * qh });
    s.quad (s.add (daw), { qx - qw, -1.33f * k, qz - qh }, { qx + qw, -1.33f * k, qz - qh }, { qx + qw, -1.33f * k, qz + qh }, { qx - qw, -1.33f * k, qz + qh });

    // Ripado difusor: réguas com profundidades diferentes, nos dois lados da janela e nas paredes
    const std::array<float, 7> qrd { 0.0f, 0.25f, 1.0f, 0.5f, 0.5f, 1.0f, 0.25f };
    const float pitch = juce::jmax (0.09f, W / 80.0f), deep = 0.10f * k, sz0 = 0.10f * H, sz1 = 0.86f * H;
    s.casts = true;
    const auto slats = [&] (float from, float to, auto&& make) {
        int i = 0;
        for (float x = from; x + pitch <= to; x += pitch, ++i)
            make (x, x + 0.72f * pitch, 0.02f * k + deep * qrd[static_cast<std::size_t> (i % 7)]);
    };
    slats (0.02f * W, n.wx0 - 2.2f * b, [&] (float a, float c, float d) { s.box (slat, { a, 0.0f, sz0 }, { c, d, sz1 }); });
    slats (n.wx1 + 2.2f * b, 0.98f * W, [&] (float a, float c, float d) { s.box (slat, { a, 0.0f, sz0 }, { c, d, sz1 }); });
    const float zone = juce::jmax (1.2f, 0.9f * H); // laterais: alterna ripado e tecido
    int index = 0;
    for (float y = 0.25f * k; y < s.yBack; y += zone, ++index)
        for (const bool right : { false, true })
        {
            const float x = right ? W : 0.0f, in = right ? -1.0f : 1.0f, y1 = y + 0.92f * zone;
            const auto slab = [&] (int m, float ya, float yb, float za, float zb, float d) { s.box (m, { juce::jmin (x, x + in * d), ya, za }, { juce::jmax (x, x + in * d), yb, zb }); };
            if ((index + (right ? 1 : 0)) % 2 == 0)
                slats (y, y1, [&] (float a, float c, float d) { slab (slat, a, c, sz0, sz1, d); });
            else
            {
                slab (frame, y, y1, sz0, sz1, 0.05f * k);
                for (int r = 0; r < 2; ++r)
                    slab (felt, y + 0.04f * k, y1 - 0.04f * k, mix (sz0, sz1, 0.02f + 0.49f * static_cast<float> (r)), mix (sz0, sz1, 0.49f + 0.49f * static_cast<float> (r)), 0.09f * k);
            }
        }
    s.casts = false;
    for (const float x : { 0.03f * k, W - 0.03f * k })
        s.box (warm, { x - 0.012f * k, 0.0f, sz1 + 0.03f * H }, { x + 0.012f * k, s.yBack, sz1 + 0.036f * H });
    s.box (frame, { 0.0f, 0.0f, sz1 + 0.01f * H }, { W, 0.13f * k, sz1 + 0.03f * H });

    // Nuvens acústicas penduradas, com luz por trás
    const float cl = juce::jmax (1.0f, 0.24f * W);
    for (float y = 0.10f * n.L; y < s.yBack; y += 1.35f * cl)
        for (const float x : { 0.27f * W, 0.73f * W })
        {
            s.box (coolLed, { x - 0.30f * cl * 1.3f, y + 0.1f * cl, 0.945f * H }, { x + 0.30f * cl * 1.3f, y + 0.95f * cl, 0.95f * H });
            s.cushion (cloud, { x - 0.62f * cl, y, 0.90f * H }, { x + 0.62f * cl, y + 1.05f * cl, 0.935f * H }, 0.02f * k, 8);
        }

    // Letreiro REC aceso
    s.casts = true;
    const float sw = 0.42f * k, sh = 0.13f * k;
    s.cushion (kit.black, { mid - sw, 0.0f, n.sign - sh }, { mid + sw, 0.10f * k, n.sign + sh }, 0.03f * k, 12);
    s.sphere (kit.red, { mid - 0.62f * sw, 0.11f * k, n.sign }, { 0.05f * k, 0.02f * k, 0.05f * k }, 12);
    strokes (s, kit.red, "REC", { mid - 0.30f * sw, 0.115f * k, n.sign - 0.5f * sh }, axisX, axisZ, sh, 0.011f * k);

    // Bateria à direita, amplificadores e guitarras à esquerda, sobre tapetes
    const auto rugM = [&] (V3 a, V3 c, float x0, float y0, float x1, float y1) {
        auto m = textured (texCarpet, { 1.0f, 1.0f, 1.0f });
        m.code = [=] (Surface& f) {
            const float u = (f.pos.x - x0) / (x1 - x0), v = (f.pos.y - y0) / (y1 - y0), e = juce::jmin (juce::jmin (u, 1 - u) * (x1 - x0), juce::jmin (v, 1 - v) * (y1 - y0)) / k;
            const float d = std::abs (fract (u * 3.0f) - 0.5f) + std::abs (fract (v * 3.0f) - 0.5f), weave = 0.7f + 0.6f * luma (f.albedo) * 12.0f;
            V3 t = d < 0.16f ? rgb (0xd8b070) : d < 0.27f ? c : d < 0.33f ? rgb (0xd8b070) : a;
            if (e < 0.16f) t = e < 0.03f || (e > 0.10f && e < 0.125f) ? rgb (0xd0b080) : c;
            f.albedo = t * (0.5f * weave);
        };
        s.box (s.add (m), { x0, y0, 0.0f }, { x1, y1, 0.012f });
    };
    const float dk = juce::jmin (k * 0.95f, 0.21f * W), dx = W - 1.35f * dk, dy = juce::jmax (1.5f * dk, 0.17f * n.L);
    rugM (rgb (0x7a2430), rgb (0x24304c), dx - 1.2f * dk, dy - 1.15f * dk, dx + 1.12f * dk, dy + 0.75f * dk);
    s.at ({ dx, dy, 0.012f }, 0.45f, dk);
    drums (s, kit);
    s.home();
    const float ak = juce::jmin (k, 0.22f * W), ay = juce::jmax (0.7f * ak, 0.07f * n.L);
    s.at ({ 0.85f * ak, ay, 0.0f }, -0.35f, ak);
    amp (s, kit, 0.72f, 0.34f, 0.62f);
    s.at ({ 1.62f * ak, 0.75f * ay, 0.0f }, -0.15f, ak);
    amp (s, kit, 0.56f, 0.28f, 0.48f);
    const int amber = s.add (plain (rgb (0xc8741e), 0.88f, 0.07f)), ivory = s.add (plain (rgb (0xe4d8b8), 0.85f, 0.07f));
    s.at ({ 0.62f * ak, ay + 1.15f * ak, 0.0f }, -0.65f, ak);
    guitar (s, kit, amber, true);
    s.at ({ 0.50f * ak, ay + 1.95f * ak, 0.0f }, -0.75f, ak);
    guitar (s, kit, ivory, false);
    s.home();

    // Microfone num pedestal, do lado, e cabo pelo chão
    const float mk = juce::jmin (k, 0.55f * H);
    if (W > 3.0f)
    {
        s.at ({ 0.25f * W, 0.45f * n.L, 0.0f }, 0.2f, mk);
        studioMic (s, kit, 1.45f, -1.0f);
        s.home();
        std::vector<V3> cable;
        for (int i = 0; i <= 24; ++i)
        {
            const float t = static_cast<float> (i) / 24;
            cable.push_back ({ mix (0.25f * W - 0.5f * mk, 0.04f * W, t) + 0.12f * k * std::sin (t * 9.0f), mix (0.45f * n.L, 0.75f * n.L, t) + 0.10f * k * std::cos (t * 7.0f), 0.01f });
        }
        s.tube (kit.black, cable, 0.008f * k, 5);
    }

    // Luminárias pendentes
    std::vector<V3> lamps;
    if (H > 2.5f)
        for (const V3 p : { V3 (dx - 0.1f * dk, dy, 0.70f * H), V3 (1.0f * ak, ay + 0.9f * ak, 0.70f * H) })
        {
            s.cylinder (kit.black, p, { p.x, p.y, H }, 0.006f, 0.006f, 4, false);
            s.at (p, 0, k);
            s.casts = false;
            s.lathe (kit.brass, {}, { { 0.2f, -0.02f }, { 0.17f, 0.05f }, { 0.09f, 0.12f }, { 0.03f, 0.15f }, { 0, 0.18f } }, 16);
            s.sphere (warm, {}, 0.055f, 10);
            s.home();
            lamps.push_back (p);
        }

    const float K = juce::jmax (W, 1.6f * H);
    for (const auto& p : lamps)
        s.lights.push_back (spot (p, { p.x, p.y, 0.0f }, rgb (0xffc880) * (0.22f * K * K), 1.2f * K, 82.0f, 0.95f).with (0.003f));
    s.lights.push_back (spot ({ mid, 0.55f * n.L, 0.96f * H }, { mid, 0.42f * n.L, 0.0f }, rgb (0xffdcb0) * (0.26f * K * K), 2.0f * K, 80.0f, 0.9f).with (0.0f, 768));
    s.lights.push_back (point ({ mid, 0.35f * k, n.sign }, rgb (0xff2a18) * (0.022f * K * K), 0.5f * K, 0.1f * K));
    s.lights.push_back (point ({ mid, -1.3f * k, 0.66f * H }, rgb (0xffc080) * (1.6f * k * k), 5.0f * k, 0.5f * k));
    s.lights.push_back (point ({ mid, -0.95f * k, n.wz0 + 0.3f * wz }, rgb (0x58b8ff) * (0.5f * k * k), 2.0f * k, 0.3f * k));
    s.lights.push_back (point ({ 0.06f * W, 0.35f * n.L, 0.88f * H }, rgb (0xffb060) * (0.075f * K * K), 1.0f * K, 0.12f * K));
    s.lights.push_back (point ({ 0.94f * W, 0.35f * n.L, 0.88f * H }, rgb (0xffb060) * (0.075f * K * K), 1.0f * K, 0.12f * K));
    s.lights.push_back (point ({ mid, 0.5f * n.L, 0.95f * H }, rgb (0x50c8ff) * (0.035f * K * K), 1.1f * K, 0.2f * K));
    s.ambientUp = rgb (0x5f7484) * 0.5f;
    s.ambientSide = rgb (0x6c625e) * 0.5f;
    s.ambientDown = rgb (0x7c5a44) * 0.5f;
    s.fog = rgb (0x203038) * 0.3f;
    s.fogDensity = 0.10f / juce::jmax (5.0f, n.L);
    s.exposure = 1.2f;
    s.contrast = 1.2f;
    s.bloom = 0.45f;
    s.occlusionRadius = juce::jlimit (0.12f, 0.6f, 0.09f * H);
    s.render (g);
}

inline void studioLive (juce::Graphics& g, const ArenaView& v)
{
    const Studio n (v.p);
    const float blink = 0.55f + 0.45f * std::sin (static_cast<float> (v.time) * 2.4f);
    haloAt (g, v, { 0.5f * n.W, 0.15f * n.k, n.sign }, 1.2f * n.k, juce::Colour (0xffff3020).withAlpha (0.10f + 0.12f * blink + 0.35f * v.hit));
    haloAt (g, v, { 0.5f * n.W, 0.0f, 0.5f * (n.wz0 + n.wz1) }, 0.4f * n.W, juce::Colour (0xffffc080).withAlpha (0.03f + 0.12f * v.tail));
}

//==============================================================================
struct Club
{
    float W, L, H, k, stage, apron, mid;
    explicit Club (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        k = juce::jlimit (0.3f, 2.8f, juce::jmin (W / 7.5f, H / 3.2f));
        mid = 0.5f * W;
        stage = 0.50f * juce::jmin (1.4f, k);
        apron = juce::jmin (0.055f * L, 0.45f * p.sourceY * L);
    }
    float depth() const { return 2.3f * k; }             // o palco entra numa boca atrás da linha da frente
    V3 can (int i) const { return { mid + (static_cast<float> (i) - 2.5f) * 0.145f * W, 0.13f * L, 0.90f * H }; }
};

inline V3 clubColour (int i) { static const std::array<V3, 3> c { rgb (0xff2a90), rgb (0x28c8ff), rgb (0x9a48ff) }; return c[static_cast<std::size_t> (i % 3)]; }

inline void clubBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Club n (view.p);
    const float W = n.W, H = n.H, k = n.k, mid = n.mid, back = -n.depth();
    const Kit kit (s, rgb (0xb01030));
    auto floorM = material (view.p.floor);
    floorM.mirror = 0.9f;
    floorM.gloss = view.p.floor == carpet || view.p.floor == curtain || view.p.floor == foam ? 0.1f : 0.78f;
    const auto wallM = material (view.p.walls), ceilM = material (view.p.ceiling);
    const int wall = s.add (wallM), floor = s.add (floorM.tinted ({ 0.55f, 0.5f, 0.54f })), ceiling = s.add (ceilM.tinted ({ 0.6f, 0.55f, 0.75f }));
    const int boards = s.add ([] { auto m = textured (texPlanks, { 0.45f, 0.4f, 0.42f }); m.gloss = 0.6f; return m; }());
    const int dark = s.add (plain (rgb (0x0e0d12), 0.35f)), pink = s.add (glowing (rgb (0xff2a90) * 11.0f)), cyan = s.add (glowing (rgb (0x28c8ff) * 8.0f)), amber = s.add (glowing (rgb (0xffa040) * 3.0f));

    // Boca do palco na parede da frente
    const float half = 0.42f * W, top = 0.94f * H;
    s.shell (-1, wall, wall, floor, ceiling);
    const Scene::Opening mouth { mid, half, 0.0f, top, -1.0f };
    s.wall (wall, {}, axisX, W, 0, H, { mouth }, { 0.0f, back, 0.0f }, wall);
    s.casts = false;
    s.quad (wall, { mid - half, back, 0.0f }, { mid + half, back, 0.0f }, { mid + half, back, top }, { mid - half, back, top });
    s.casts = true;
    s.box (boards, { mid - half, back, 0.0f }, { mid + half, n.apron, n.stage });
    s.box (pink, { mid - half, n.apron + 0.005f, n.stage - 0.05f * k }, { mid + half, n.apron + 0.012f, n.stage - 0.035f * k });

    // Neon: raio, onda e a palavra LIVE
    const float nz = n.stage + 0.60f * (top - n.stage), ns = 0.24f * (top - n.stage), ny = back + 0.10f * k;
    s.box (dark, { mid - 2.2f * ns, back, nz - 0.68f * ns }, { mid + 2.2f * ns, back + 0.05f * k, nz + 1.52f * ns });
    strokes (s, s.add (glowing (rgb (0xffc83c) * 9.0f)), "LIVE", { mid - 1.42f * ns, ny, nz }, axisX, axisZ, ns, 0.026f * k);
    std::vector<V3> frame, wave;
    for (int i = 0; i <= 32; ++i)
    {
        const float a = 2 * pi * static_cast<float> (i) / 32, c = std::cos (a), q = std::sin (a);
        const auto sq = [] (float x) { return (x < 0 ? -1.0f : 1.0f) * std::sqrt (std::abs (x)); };
        frame.push_back ({ mid + 2.05f * ns * sq (c), ny, nz + 0.42f * ns + 0.98f * ns * sq (q) });
    }
    for (int i = 0; i <= 60; ++i)
    {
        const float t = static_cast<float> (i) / 60 * 2 - 1, env = 1 - t * t;
        wave.push_back ({ mid + 1.5f * ns * t, ny, nz - 0.27f * ns + 0.13f * ns * env * std::sin (t * 26.0f) });
    }
    s.tube (cyan, frame, 0.016f * k, 6);
    s.tube (cyan, wave, 0.012f * k, 5);

    // Bateria, paredes de caixas, amplificadores e microfone
    const float dk = juce::jmin (1.0f * k, 0.8f * n.depth() / 2.0f);
    s.box (dark, { mid - 1.15f * dk, back + 0.1f * k, n.stage }, { mid + 1.1f * dk, back + 1.75f * dk, n.stage + 0.14f * k });
    s.at ({ mid, back + 1.22f * dk, n.stage + 0.14f * k }, 0, 0.92f * dk);
    drums (s, kit);
    s.home();
    for (const float side : { -1.0f, 1.0f })
    {
        const float x = mid + side * 0.27f * W;
        s.at ({ x, back + 0.62f * k, n.stage }, -side * 0.25f, k);
        for (int i = 0; i < 2; ++i) // caixa 4x12 com cabeçote
        {
            s.cushion (kit.leather, { -0.37f, -0.35f, 0.7f * static_cast<float> (i) }, { 0.37f, 0.0f, 0.7f * static_cast<float> (i) + 0.69f }, 0.02f, 8);
            s.box (kit.grille, { -0.33f, -0.01f, 0.7f * static_cast<float> (i) + 0.04f }, { 0.33f, 0.01f, 0.7f * static_cast<float> (i) + 0.65f });
        }
        s.cushion (kit.leather, { -0.36f, -0.3f, 1.4f }, { 0.36f, 0.0f, 1.66f }, 0.02f, 8);
        s.box (kit.brass, { -0.31f, -0.01f, 1.46f }, { 0.31f, 0.01f, 1.56f });
        s.sphere (kit.red, { 0.26f, 0.014f, 1.6f }, 0.014f, 6);
        s.home();
        // Torre de som nos cantos, fora da boca
        s.at ({ mid + side * (half + 0.5f * (mid - half)), 0.35f * k + 0.05f, 0.0f }, -side * 0.2f, juce::jmin (k, 0.105f * W));
        for (int i = 0; i < 3; ++i)
        {
            const float z = 0.78f * static_cast<float> (i);
            s.cushion (dark, { -0.36f, -0.4f, z }, { 0.36f, 0.05f, z + 0.76f }, 0.025f, 8);
            s.cylinder (kit.black, { 0.0f, 0.05f, z + 0.33f }, { 0.0f, 0.065f, z + 0.33f }, 0.27f, 0.27f, 20);
            s.cylinder (kit.leather, { 0.0f, 0.066f, z + 0.33f }, { 0.0f, 0.02f, z + 0.33f }, 0.25f, 0.09f, 20, false);
            s.sphere (kit.black, { 0.0f, 0.045f, z + 0.33f }, { 0.09f, 0.03f, 0.09f }, 10);
            s.cylinder (kit.chrome, { 0.0f, 0.052f, z + 0.66f }, { 0.0f, 0.066f, z + 0.66f }, 0.05f, 0.05f, 12);
        }
        s.home();
    }
    const int sunburst = s.add (plain (rgb (0xd06818), 0.9f, 0.08f));
    s.at ({ mid - 0.19f * W, back + 1.35f * k, n.stage }, -0.3f, k);
    guitar (s, kit, sunburst, false);
    s.home();
    for (const float x : { mid - 0.12f * W, mid + 0.16f * W })
    {
        s.at ({ x, -0.2f * k, n.stage }, 0, juce::jmin (k, 0.45f * (top - n.stage)));
        s.cylinder (kit.chrome, {}, { 0.0f, 0.0f, 0.02f }, 0.15f, 0.14f, 16);
        s.cylinder (kit.chrome, {}, { 0.0f, 0.0f, 1.4f }, 0.011f, 0.011f, 6, false);
        s.cylinder (kit.black, { 0.0f, -0.05f, 1.4f }, { 0.0f, -0.18f, 1.44f }, 0.015f, 0.02f, 8);
        s.sphere (kit.chrome, { 0.0f, -0.21f, 1.45f }, 0.032f, 10);
        s.home();
        s.at ({ x, 0.35f * n.apron, n.stage }, 0, k); // retorno de palco
        s.extrude (dark, { -0.28f, 0.0f, 0.0f }, axisY, axisZ, { { -0.2f, 0 }, { 0.2f, 0 }, { 0.12f, 0.33f }, { -0.05f, 0.33f } }, axisX * 0.56f, true, true);
        s.home();
    }

    // Treliça com refletores
    const float ty = 0.13f * n.L, tz = 0.955f * H, tr = 0.035f * k;
    if (H > 2.3f)
    {
        const float size = 0.11f * k;
        for (const V3 o : { V3 (0.0f, 0.0f, 0.0f), V3 (0.0f, 2.0f * size, 0.0f), V3 (0.0f, size, -1.6f * size) })
            s.cylinder (kit.chrome, V3 (0.0f, ty, tz) + o, V3 (W, ty, tz) + o, 0.4f * tr, 0.4f * tr, 6, false);
        const int braces = juce::jmin (60, static_cast<int> (W / (2.0f * size)));
        for (int i = 0; i < braces; ++i)
        {
            const float x0 = W * static_cast<float> (i) / static_cast<float> (braces), x1 = W * static_cast<float> (i + 1) / static_cast<float> (braces), m = 0.5f * (x0 + x1);
            s.cylinder (kit.chrome, { x0, ty, tz }, { m, ty + size, tz - 1.6f * size }, 0.2f * tr, 0.2f * tr, 4, false);
            s.cylinder (kit.chrome, { m, ty + size, tz - 1.6f * size }, { x1, ty, tz }, 0.2f * tr, 0.2f * tr, 4, false);
        }
        for (int i = 0; i < 6; ++i)
        {
            const V3 c = n.can (i), aim = unit (V3 (mid + (static_cast<float> (i) - 2.5f) * -0.02f * W, -0.35f * n.depth(), n.stage) - c);
            s.cylinder (kit.black, c - aim * (0.24f * k), c, 0.065f * k, 0.095f * k, 14);
            s.cylinder (s.add (glowing (clubColour (i) * 7.0f)), c + aim * 0.003f, c + aim * 0.006f, 0.08f * k, 0.08f * k, 14);
        }
    }

    // Vigas e dutos do teto baixo
    const int joists = countFor (s.yBack, 1.1f * k, 30);
    for (int i = 0; i < joists; ++i)
        s.box (dark, { 0.0f, 0.22f * n.L + 1.1f * k * static_cast<float> (i), H - 0.10f * k }, { W, 0.22f * n.L + 1.1f * k * static_cast<float> (i) + 0.10f * k, H });
    const int duct = s.add (metal (rgb (0x8a8a96), 0.6f));
    s.cylinder (duct, { 0.13f * W, 0.2f * n.L, H - 0.25f * k }, { 0.13f * W, s.yBack, H - 0.25f * k }, 0.14f * k, 0.14f * k, 16);
    for (float y = 0.2f * n.L; y < s.yBack; y += 0.9f * k)
        s.cylinder (duct, { 0.13f * W, y, H - 0.25f * k }, { 0.13f * W, y + 0.04f * k, H - 0.25f * k }, 0.155f * k, 0.155f * k, 16);

    // Bola de espelhos sobre o público
    const float br = juce::jmin (0.27f * k, 0.11f * H);
    const V3 ball (mid + 0.02f * W, juce::jmin (0.36f * n.L, s.eye.y - 2.2f * k), H - 1.35f * br - 0.06f * H);
    auto mirrorM = metal (rgb (0xb8bcc8), 0.8f);
    mirrorM.code = [ball, br] (Surface& f) {
        const V3 d = (f.pos - ball) * (1.0f / br);
        const float lat = std::asin (juce::jlimit (-1.0f, 1.0f, d.z)) * 7.0f, lon = std::atan2 (d.y, d.x) * 7.0f;
        const int i = static_cast<int> (std::floor (lat)), j = static_cast<int> (std::floor (lon));
        const float edge = juce::jmin (fract (lat), 1 - fract (lat), juce::jmin (fract (lon), 1 - fract (lon))), r = hash01 (i, j, 3);
        f.albedo = f.albedo * (edge < 0.08f ? 0.05f : 0.25f + 1.2f * r);
        f.glow = edge < 0.08f ? V3() : clubColour (static_cast<int> (hash01 (i, j, 9) * 3)) * (r > 0.8f ? 5.0f : 0.35f * r);
        f.normal = unit (f.normal + V3 (r - 0.5f, hash01 (i, j, 5) - 0.5f, hash01 (i, j, 6) - 0.5f) * 0.35f);
    };
    s.sphere (s.add (mirrorM), ball, br, 24);
    s.cylinder (kit.chrome, ball + axisZ * br, { ball.x, ball.y, H }, 0.006f, 0.006f, 4, false);

    // Bar iluminado à direita e cartazes à esquerda
    const float bl = juce::jmin (3.6f * k, 0.3f * n.L), by = 0.30f * n.L, bd = 0.055f * W, shelf = juce::jmin (0.55f * H, 2.6f * k); // ao alcance da mão, mesmo com teto alto
    s.box (dark, { W - 0.05f * k, by, shelf - 0.45f * k }, { W, by + bl, shelf + 0.55f * k });
    static const std::array<V3, 5> liquor { rgb (0x50c878), rgb (0xe89030), rgb (0xc83830), rgb (0x4890e8), rgb (0xf0d890) };
    std::vector<int> bottles;
    for (const auto& c : liquor)
    {
        auto m = plain (c * 0.4f, 0.92f, 0.08f);
        m.glow = c * 0.5f;
        bottles.push_back (s.add (m));
    }
    for (int row = 0; row < 2; ++row)
    {
        const float z = shelf - 0.30f * k + 0.42f * k * static_cast<float> (row);
        s.box (amber, { W - bd - 0.012f, by, z - 0.03f * k }, { W - bd, by + bl, z - 0.012f * k });
        s.box (dark, { W - bd, by, z - 0.035f * k }, { W, by + bl, z });
        const int count = juce::jmin (30, static_cast<int> (bl / (0.13f * k)));
        for (int i = 0; i < count; ++i)
        {
            const float r = (0.034f + 0.012f * hash01 (i, row, 3)) * k, h = (0.17f + 0.07f * hash01 (i, row, 4)) * k;
            s.lathe (bottles[static_cast<std::size_t> (hash (static_cast<std::uint32_t> (i * 5 + row)) % 5u)], { W - 0.5f * bd, by + (static_cast<float> (i) + 0.5f) * bl / static_cast<float> (count), z }, { { r, 0 }, { r, h }, { 0.35f * r, 1.25f * h }, { 0.35f * r, 1.6f * h }, { 0, 1.6f * h } }, 8);
        }
    }
    s.box (kit.dark, { W - 0.15f * W, by, 0.0f }, { W - 0.10f * W, by + bl, juce::jmin (1.05f * k, 0.4f * H) });
    s.box (cyan, { W - 0.15f * W - 0.006f, by, 0.03f }, { W - 0.15f * W, by + bl, 0.045f });
    for (int i = 0; i < 4; ++i)
    {
        const float y = (0.18f + 0.17f * static_cast<float> (i)) * n.L, ph = 0.62f * k, pw = 0.44f * k, z = 0.56f * H;
        auto poster = plain (rgb (0x808080), 0.35f);
        poster.code = [y, z, ph, pw, i] (Surface& f) {
            const float u = (f.pos.y - y) / pw, v = (f.pos.z - z) / ph + 0.5f, r = std::hypot (u, (v - 0.58f) * ph / pw);
            const V3 a = clubColour (i) * 0.55f, b = rgb (0xf0e0c0) * 0.7f;
            V3 c = v < 0.2f ? (fract (v * 18.0f) < 0.5f && std::abs (u) < 0.38f - 0.5f * v ? b : rgb (0x18141c)) : (fract ((i & 1) != 0 ? r * 7.0f : std::atan2 (v - 0.58f, u) * 2.5f) < 0.5f ? a : rgb (0x18141c));
            if (r < 0.17f) c = b;
            f.albedo = c;
        };
        s.box (s.add (poster), { 0.0f, y - 0.5f * pw, z - 0.5f * ph }, { 0.015f, y + 0.5f * pw, z + 0.5f * ph });
    }

    // Público dos dois lados, de costas, com o meio livre
    const float ps = juce::jlimit (0.3f, 2.0f, juce::jmin (k, 0.52f * H)), open = juce::jmax (0.85f, 0.15f * W);
    std::array<int, 8> clothes {};
    static const std::array<std::uint32_t, 8> dyes { 0x24222cu, 0x5a2c44u, 0x2c4460u, 0x6a4034u, 0x787480u, 0x3c5a50u, 0x8a7a50u, 0x302840u };
    for (std::size_t i = 0; i < clothes.size(); ++i)
        clothes[i] = s.add (plain (rgb (dyes[i]), 0.35f));
    const int skin = s.add (plain (rgb (0x7a5444))), jeans = s.add (plain (rgb (0x262c40), 0.25f));
    const std::array<int, 4> hairs { s.add (plain (rgb (0x181214), 0.5f)), s.add (plain (rgb (0x3c2418), 0.5f)), s.add (plain (rgb (0x9a7440), 0.5f)), s.add (plain (rgb (0x7a3020), 0.5f)) };
    int id = 0;
    for (float y = n.apron + 0.9f * ps + 0.02f * n.L; y < s.eye.y - 2.1f; y += 0.62f * ps)
        for (const float side : { -1.0f, 1.0f })
            for (float d = open + 0.25f * ps; d < mid - (side > 0 && y > by - 0.5f && y < by + bl ? 0.17f * W : 0.3f * ps); d += 0.54f * ps, ++id)
            {
                if (id > 420 || hash01 (id, 1) < 0.22f)
                    continue;
                const V3 p (mid + side * (d + 0.30f * ps * hash01 (id, 2)), y + 0.42f * ps * hash01 (id, 3), 0.0f);
                const float up = hash01 (id, 4);
                if (s.eye.y - y < 4.4f)
                    continue;
                // Perto da câmera, só quem está longe do centro: não tapar a cena.
                if (s.eye.y - y < 5.0f && d < open + 0.20f * W)
                    continue;
                s.at (p, 1.1f * (hash01 (id, 5) - 0.5f), ps * (0.86f + 0.20f * hash01 (id, 6)));
                person (s, clothes[static_cast<std::size_t> (hash01 (id, 8) * 7.99f)], skin, hairs[static_cast<std::size_t> (hash01 (id, 9) * 3.99f)], up > 0.86f ? 2 : (up > 0.66f ? 1 : 0), s.pixels (p), hash01 (id, 7) > 0.55f, jeans);
                s.home();
            }

    // Luz
    const float K = juce::jmax (W, 1.8f * H);
    if (H > 2.3f)
        for (int i = 0; i < 6; ++i)
        {
            const V3 aim (mid + (static_cast<float> (i) - 2.5f) * 0.05f * W, (i & 1) != 0 ? 0.05f * n.depth() : -0.45f * n.depth(), n.stage);
            s.lights.push_back (spot (n.can (i), aim, clubColour (i) * (0.42f * K * K), 1.2f * K, 15.0f, 0.5f).with (0.024f * 9.0f / K, i == 2 || i == 3 ? 384 : 0));
        }
    for (int i = 0; i < 4; ++i) // feixes para a plateia
    {
        const V3 from (mid + (static_cast<float> (i) - 1.5f) * 0.24f * W, back + 0.35f * k, 0.86f * H);
        s.lights.push_back (spot (from, { mid + (static_cast<float> (i) - 1.5f) * 0.33f * W, 0.62f * n.L, 0.1f * H }, clubColour (i + 1) * (0.55f * K * K), 1.9f * K, 6.5f, 0.6f).with (0.030f * 9.0f / K));
        s.sphere (s.add (glowing (clubColour (i + 1) * 12.0f + V3 (3.0f, 3.0f, 3.0f))), from, 0.05f * k, 10);
    }
    s.lights.push_back (point ({ mid, back + 0.4f * k, nz + 0.4f * ns }, rgb (0xff2a90) * (0.055f * K * K), 0.7f * K, 0.08f * K));
    for (const float side : { -1.0f, 1.0f }) // contraluz do palco no público
        s.lights.push_back (point ({ mid + side * 0.30f * W, n.apron + 0.2f * k, 0.80f * H }, side < 0 ? rgb (0x38b8ff) * (0.30f * K * K) : rgb (0xff4898) * (0.30f * K * K), 1.6f * K, 0.12f * K));
    s.lights.push_back (point ({ mid, 0.2f * n.L, 0.75f * H }, rgb (0x8a50ff) * (0.10f * K * K), 1.2f * K, 0.15f * K));
    s.lights.push_back (point ({ W - 0.09f * W, by + 0.5f * bl, 0.55f * H }, rgb (0xffa040) * (0.07f * K * K), 0.6f * K, 0.06f * K));
    s.lights.push_back (point ({ 0.08f * W, 0.45f * n.L, 0.8f * H }, rgb (0x28a0ff) * (0.08f * K * K), 0.9f * K, 0.1f * K));
    s.lights.push_back (point (ball, rgb (0xb080ff) * (0.035f * K * K), 0.7f * K, 0.1f * K));
    auto& sparkle = s.lights.back(); // pontos de luz da bola nas paredes
    sparkle.spec = 0;
    sparkle.gobo = [ball] (V3 p) -> V3 {
        const V3 d = unit (p - ball);
        const float a = std::atan2 (d.y, d.x) * 5.2f, b = std::asin (juce::jlimit (-1.0f, 1.0f, d.z)) * 5.2f;
        const float r = std::hypot (fract (a) - 0.5f, fract (b) - 0.5f);
        const int i = static_cast<int> (std::floor (a)), j = static_cast<int> (std::floor (b));
        return hash01 (i, j, 12) > 0.45f && r < 0.16f ? V3 (14.0f, 14.0f, 14.0f) * smooth (0.16f, 0.08f, r) : V3 (1.0f, 1.0f, 1.0f);
    };
    s.ambientUp = rgb (0x5a3c90) * 0.55f;
    s.ambientSide = rgb (0x5c3480) * 0.55f;
    s.ambientDown = rgb (0x5a2a78) * 0.55f;
    s.fog = rgb (0x8a2c98) * 0.40f;
    s.fogDensity = 0.45f / juce::jmax (6.0f, n.L);
    s.exposure = 1.35f;
    s.contrast = 1.15f;
    s.saturation = 1.12f;
    s.bloom = 0.65f;
    s.occlusionRadius = juce::jlimit (0.12f, 0.6f, 0.1f * H);
    s.render (g);
}

inline void clubLive (juce::Graphics& g, const ArenaView& v)
{
    const Club n (v.p);
    const float t = static_cast<float> (v.time);
    if (n.H > 2.3f)
        for (int i = 0; i < 6; ++i)
        {
            const float beat = juce::jmax (0.0f, std::sin (t * 3.2f + static_cast<float> (i) * 1.1f));
            haloAt (g, v, n.can (i), 0.55f * n.k, toColour (clubColour (i), 0.10f + 0.18f * beat + 0.35f * v.hit + 0.2f * v.tail));
        }
    // Reflexos da bola girando pelas paredes
    const int count = v.bounds.getWidth() < 400 ? 10 : 36;
    for (int i = 0; i < count; ++i)
    {
        const float a = fract (hash01 (i, 71) + 0.012f * t), z = (0.25f + 0.6f * hash01 (i, 72)) * n.H, y = a * n.L;
        const V3 p ((i & 1) != 0 ? 0.01f : n.W - 0.01f, y, z);
        if (v.inFront (p))
            haloAt (g, v, p, 0.07f * n.k, toColour (clubColour (i / 2) + V3 (0.3f, 0.3f, 0.3f), 0.5f * smooth (0.0f, 0.15f, a) * smooth (1.0f, 0.8f, a) * (0.5f + 0.8f * v.tail)));
    }
}

//==============================================================================
struct Living
{
    float W, L, H, k, wx, wh, wz0, wz1, fx, fh;
    explicit Living (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        k = juce::jlimit (0.34f, 4.0f, juce::jmin (W / 4.6f, H / 2.7f, L / 4.0f));
        wx = 0.25f * W; wh = 0.17f * W; wz0 = 0.26f * H; wz1 = 0.80f * H; // janela
        fx = 0.70f * W; fh = 0.42f * k;                                   // lareira
    }
};

inline void livingBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Living n (view.p);
    const float W = n.W, H = n.H, L = n.L, k = n.k;
    const Kit kit (s);
    auto floorM = material (view.p.floor);
    if (view.p.floor == carpet)
        floorM.tint = { 1.25f, 1.5f, 1.15f }; // carpete claro, cor de areia rosada
    floorM.mirror = 0.35f;
    const auto wallM = view.p.walls == plaster ? material (plaster).tinted ({ 0.62f, 0.74f, 0.70f }) : material (view.p.walls);
    const int wall = s.add (wallM), floor = s.add (floorM), ceiling = s.add (material (view.p.ceiling).tinted ({ 0.95f, 0.92f, 0.88f }));
    const int white = s.add (plain (rgb (0xe8dfcf), 0.45f)), oak = s.add (textured (texWood, { 1.15f, 0.95f, 0.75f })), walnut = s.add (textured (texWood, { 0.62f, 0.5f, 0.42f }));
    const int stone = s.add (textured (texBrick, { 0.95f, 0.85f, 0.8f }, 0.8f)), soot = s.add (plain (rgb (0x15100e), 0.1f));
    const int sofa = s.add (textured (texFabric, rgb (0x3f6f78) * 1.5f)), mustard = s.add (textured (texFabric, rgb (0xd89a34) * 1.4f)), blush = s.add (textured (texFabric, rgb (0xc8705c) * 1.4f)), linen = s.add (textured (texFabric, rgb (0xe8dcc8) * 1.5f));
    const int shade = s.add ([] { auto m = textured (texFabric, rgb (0xf0d8a8)); m.glow = rgb (0xffc070) * 1.7f; return m; }()), bulb = s.add (glowing (rgb (0xffd8a0) * 9.0f));

    // Paredes, com a janela de verdade na frente
    s.shell (-1, wall, wall, floor, ceiling);
    const Scene::Opening window { n.wx, n.wh, n.wz0, n.wz1, -1.0f }, hearth { n.fx, n.fh, 0.0f, 0.62f * k, 0.0f, 0.35f };
    const float deep = 0.16f * k;
    s.wall (wall, {}, axisX, W, 0, H, { window }, { 0.0f, -deep, 0.0f }, white);
    s.casts = false;
    auto night = glowing ({});
    night.code = [=] (Surface& f) { // noite de neve: céu, lua, montes e janelas acesas ao longe
        const float u = (f.pos.x - n.wx) / n.wh, z = (f.pos.z - n.wz0) / (n.wz1 - n.wz0);
        V3 c = mix (rgb (0x5a86c8), rgb (0x12244e), smooth (0.2f, 1.0f, z)) * 0.95f;
        const float moon = std::hypot (u - 0.35f, (z - 0.74f) * (n.wz1 - n.wz0) / n.wh);
        c += rgb (0xdfe8ff) * (smooth (0.15f, 0.12f, moon) * 3.0f + 0.22f / (1.0f + 14.0f * moon * moon));
        if (hash01 (static_cast<int> (u * 45.0f + 100.0f), static_cast<int> (z * 50.0f)) > 0.985f) c += V3 (0.7f, 0.8f, 1.0f);
        const float far = 0.40f + 0.10f * std::sin (u * 2.2f + 0.6f) + 0.05f * noise (u * 5.0f + 20.0f, 1.5f), near = 0.24f + 0.06f * std::sin (u * 3.1f + 2.0f);
        const float x = u * 4.0f + 20.0f, tree = 0.30f + 0.18f * hash01 (static_cast<int> (std::floor (x)), 5) - 0.42f * std::abs (fract (x) - 0.5f);
        if (z < far) c = mix (rgb (0x6f93cc), rgb (0x3c5a96), z / far) * 0.7f;
        if (z < tree) c = rgb (0x16294a) * (0.7f + 0.5f * noise (u * 30.0f + 90.0f, z * 40.0f));
        if (z < near) c = mix (rgb (0x9fb8e4), rgb (0x6f8cc4), z / near) * 0.75f;
        const float hx = u + 0.45f, hz = z - near + 0.03f;
        if (std::abs (hx) < 0.16f && hz > 0 && hz < 0.13f) c = std::abs (std::abs (hx) - 0.07f) < 0.035f && hz > 0.035f && hz < 0.09f ? rgb (0xffc050) * 3.5f : rgb (0x1c2138);
        if (hz >= 0.13f && hz < 0.22f && std::abs (hx) < 0.2f - (hz - 0.13f) * 1.8f) c = rgb (0xb8cbf0) * 0.6f;
        f.glow = c;
    };
    s.quad (s.add (night), { n.wx - n.wh, -deep, n.wz0 }, { n.wx + n.wh, -deep, n.wz0 }, { n.wx + n.wh, -deep, n.wz1 }, { n.wx - n.wh, -deep, n.wz1 });
    s.casts = true;
    const float bar = 0.022f * k, wy = -0.8f * deep;
    for (const float t : { -1.0f, 0.0f, 1.0f })
        s.box (white, { n.wx + t * (n.wh - bar) - bar, wy, n.wz0 }, { n.wx + t * (n.wh - bar) + bar, wy + 2 * bar, n.wz1 });
    for (const float t : { 0.0f, 0.36f, 0.68f, 1.0f })
        s.box (white, { n.wx - n.wh, wy, mix (n.wz0, n.wz1 - 2 * bar, t) }, { n.wx + n.wh, wy + 2 * bar, mix (n.wz0, n.wz1 - 2 * bar, t) + 1.6f * bar });
    s.box (white, { n.wx - n.wh - 0.08f * k, 0.0f, n.wz0 - 0.05f * k }, { n.wx + n.wh + 0.08f * k, 0.1f * k, n.wz0 });
    const auto pleated = [&] (int m, float x0, float x1, float z0, float z1, float y, int folds, float amp) {
        const int cols = folds * 8;
        const auto pt = [&] (int i, float z) { const float t = static_cast<float> (i) / static_cast<float> (cols); return V3 (mix (x0, x1, t), y + amp * std::sin (t * 2 * pi * static_cast<float> (folds)) * (1.0f + 0.25f * std::sin (z * 2.0f + 9.0f * t)), z); };
        for (int i = 0; i < cols; ++i)
        {
            const V3 a = pt (i, z0), b = pt (i + 1, z0), c = pt (i + 1, z1), d = pt (i, z1);
            const auto nm = [&] (int j) { return unit (cross (pt (j + 1, z0) - pt (j - 1, z0), axisZ)); };
            const float u0 = 0.03f * static_cast<float> (i), u1 = u0 + 0.03f;
            s.tri (m, a, b, c, nm (i), nm (i + 1), nm (i + 1), { u0, z0 }, { u1, z0 }, { u1, z1 });
            s.tri (m, a, c, d, nm (i), nm (i + 1), nm (i), { u0, z0 }, { u1, z1 }, { u0, z1 });
        }
    };
    const float cz1 = juce::jmin (0.90f * H, n.wz1 + 0.12f * H);
    for (const float side : { -1.0f, 1.0f })
        pleated (linen, n.wx + side * (n.wh - 0.02f * W), n.wx + side * (n.wh + 0.075f * W), 0.04f * H, cz1, 0.09f * k, 5, 0.035f * k);
    s.cylinder (kit.brass, { n.wx - n.wh - 0.095f * W, 0.09f * k, cz1 }, { n.wx + n.wh + 0.095f * W, 0.09f * k, cz1 }, 0.016f * k, 0.016f * k, 8);

    // Lareira de tijolo com fogo, cornija e quadro
    const float bx = 0.72f * k, bh = juce::jmin (1.08f * k, 0.46f * H), bd = 0.32f * k;
    auto mouth = hearth;
    mouth.centre = bx;
    mouth.spring = 0.56f * bh;
    s.wall (stone, { n.fx - bx, bd, 0.0f }, axisX, 2 * bx, 0, bh, { mouth }, { 0.0f, -0.98f * bd, 0.0f }, soot);
    s.quad (soot, { n.fx - bx, 0.01f, 0.0f }, { n.fx + bx, 0.01f, 0.0f }, { n.fx + bx, 0.01f, bh }, { n.fx - bx, 0.01f, bh });
    for (const float x : { n.fx - bx, n.fx + bx })
        s.quad (stone, { x, 0.0f, 0.0f }, { x, bd, 0.0f }, { x, bd, bh }, { x, 0.0f, bh });
    s.box (walnut, { n.fx - 1.12f * bx, 0.0f, bh }, { n.fx + 1.12f * bx, 1.25f * bd, bh + 0.075f * k });
    s.box (stone, { n.fx - 1.05f * bx, 0.0f, 0.0f }, { n.fx + 1.05f * bx, bd + 0.28f * k, 0.05f * k });
    s.box (white, { n.fx - 0.62f * bx, 0.0f, bh + 0.075f * k }, { n.fx + 0.62f * bx, 0.03f * k, H }); // peito da chaminé
    const int ember = s.add (glowing (V3 (7.0f, 1.5f, 0.22f)));
    for (int i = 0; i < 3; ++i)
        s.cylinder (i == 1 ? soot : walnut, { n.fx - 0.24f * k, bd * (0.35f + 0.22f * static_cast<float> (i)), (0.10f + 0.03f * static_cast<float> (i & 1)) * k }, { n.fx + 0.24f * k, bd * (0.62f - 0.12f * static_cast<float> (i)), (0.12f + 0.035f * static_cast<float> (i)) * k }, 0.045f * k, 0.04f * k, 9);
    s.sphere (ember, { n.fx, 0.5f * bd, 0.07f * k }, { 0.24f * k, 0.09f * k, 0.035f * k }, 12);
    auto fire = glowing ({});
    const float fireTop = 0.80f * (0.56f * bh);
    fire.code = [=] (Surface& f) {
        const float u = (f.pos.x - n.fx) / (0.30f * k), z = (f.pos.z - 0.06f * k) / fireTop;
        const float wob = noise (f.pos.x / k * 9.0f + 40.0f, f.pos.z / k * 5.0f) - 0.5f, tongue = 0.55f + 0.45f * std::abs (std::sin (u * 5.0f + 1.2f + 2.0f * wob));
        const float body = (1.0f - u * u) * tongue - z - 0.25f * wob;
        f.glow = mix (V3 (1.6f, 0.16f, 0.02f), V3 (13.0f, 7.0f, 1.8f), smooth (0.05f, 0.65f, body)) * smooth (0.0f, 0.12f, body);
    };
    s.casts = false;
    s.quad (s.add (fire), { n.fx - 0.30f * k, 0.3f * bd, 0.06f * k }, { n.fx + 0.30f * k, 0.3f * bd, 0.06f * k }, { n.fx + 0.30f * k, 0.3f * bd, 0.06f * k + fireTop }, { n.fx - 0.30f * k, 0.3f * bd, 0.06f * k + fireTop });
    s.casts = true;
    const float mz = bh + 0.075f * k, room = H - mz;
    const auto picture = [&] (V3 c, V3 across, float w, float h, int style) { // quadro com paisagem abstrata
        auto m = plain (rgb (0xffffff), 0.35f);
        m.code = [=] (Surface& f) {
            const float u = dot (f.pos - c, across) / w + 0.5f, z = (f.pos.z - c.z) / h + 0.5f;
            static const std::array<std::array<V3, 4>, 3> tones { { { rgb (0xf2d6a8), rgb (0xe08a50), rgb (0xa04438), rgb (0x3a3a5a) }, { rgb (0xe8e0cc), rgb (0x88b0a8), rgb (0x3f7078), rgb (0x20404c) }, { rgb (0xf0e0c8), rgb (0xe0b050), rgb (0x6a8a60), rgb (0x2c4438) } } };
            const auto& t = tones[static_cast<std::size_t> (style % 3)];
            V3 col = t[0];
            if (std::hypot (u - 0.66f, (z - 0.68f) * h / w) < 0.12f) col = mix (t[1], t[0], 0.2f);
            for (int i = 1; i < 4; ++i)
                if (z < 0.62f - 0.17f * static_cast<float> (i) + 0.09f * std::sin (u * (3.0f + static_cast<float> (i)) + 1.7f * static_cast<float> (i + style))) col = t[static_cast<std::size_t> (i)];
            if (juce::jmin (juce::jmin (u, 1 - u) * w, juce::jmin (z, 1 - z) * h) < 0.09f * juce::jmin (w, h)) col = rgb (0xe9e2d2);
            f.albedo = col * (0.85f + 0.3f * noise (u * 60, z * 60));
        };
        const V3 out = cross (axisZ, across), a = across * (0.5f * w), b = axisZ * (0.5f * h), o = c + out * (0.03f * k);
        s.quad (s.add (m), o - a - b, o + a - b, o + a + b, o - a + b);
        const float e = 0.022f * k;
        for (const float q : { -1.0f, 1.0f })
        {
            const V3 p = c + a * q, r = c + b * q;
            s.extrude (walnut, p, across, axisZ, { { -e, -0.5f * h - e }, { e, -0.5f * h - e }, { e, 0.5f * h + e }, { -e, 0.5f * h + e } }, out * (0.05f * k), false, true);
            s.extrude (walnut, r, across, axisZ, { { -0.5f * w - e, -e }, { 0.5f * w + e, -e }, { 0.5f * w + e, e }, { -0.5f * w - e, e } }, out * (0.05f * k), false, true);
        }
    };
    if (room > 0.5f * k)
        picture ({ n.fx, 0.03f * k, mz + 0.48f * room }, axisX, juce::jmin (0.72f * k, room), juce::jmin (0.52f * k, 0.6f * room), 0);
    for (int i = 0; i < 3; ++i) // velas e vaso na cornija
        s.cylinder (kit.cream, { n.fx + (0.50f + 0.09f * static_cast<float> (i)) * k, 0.5f * bd, mz }, { n.fx + (0.50f + 0.09f * static_cast<float> (i)) * k, 0.5f * bd, mz + (0.10f + 0.05f * static_cast<float> ((i * 2) % 3)) * k }, 0.028f * k, 0.028f * k, 10);
    s.lathe (blush, { n.fx - 0.58f * k, 0.5f * bd, mz }, { { 0.05f * k, 0 }, { 0.085f * k, 0.08f * k }, { 0.06f * k, 0.17f * k }, { 0.03f * k, 0.21f * k }, { 0.045f * k, 0.25f * k } }, 14);

    // Estante cheia de livros na parede direita
    const float sy0 = 0.17f * L + 0.1f * k, sl = juce::jmin (1.7f * k, 0.34f * L), sh = juce::jmin (2.05f * k, 0.86f * H), sd = 0.30f * k;
    s.box (walnut, { W - 0.02f * k, sy0, 0.0f }, { W, sy0 + sl, sh });
    std::vector<int> covers;
    for (const auto c : { 0xa03a30u, 0x2f5a6au, 0xd0a048u, 0x4a6a48u, 0xd8cdb8u, 0x5a3a5au, 0x28324au, 0xb8623au })
        covers.push_back (s.add (plain (rgb (c), 0.3f)));
    const int shelves = 5;
    for (int r = 0; r <= shelves; ++r)
        s.box (walnut, { W - sd, sy0, sh * static_cast<float> (r) / shelves - (r > 0 ? 0.025f * k : 0) }, { W, sy0 + sl, sh * static_cast<float> (r) / shelves + (r > 0 ? 0 : 0.03f * k) });
    for (const float t : { 0.0f, 0.5f, 1.0f })
        s.box (walnut, { W - sd, sy0 + t * (sl - 0.03f * k), 0.0f }, { W, sy0 + t * (sl - 0.03f * k) + 0.03f * k, sh });
    for (int r = 0; r < shelves; ++r)
        for (int half = 0; half < 2; ++half)
        {
            const float z = sh * static_cast<float> (r) / shelves + 0.005f * k, room2 = sh / shelves - 0.05f * k, end = sy0 + sl * (0.5f + 0.5f * static_cast<float> (half)) - 0.03f * k;
            float y = sy0 + sl * 0.5f * static_cast<float> (half) + 0.04f * k;
            for (int i = 0; y < end; ++i)
            {
                const float h1 = hash01 (i, r * 2 + half, 1), t = (0.024f + 0.03f * h1) * k;
                if (y + t > end) break;
                if (hash01 (i / 5, r * 2 + half, 2) > 0.24f)
                    s.box (covers[static_cast<std::size_t> (hash01 (i, r * 2 + half, 3) * 7.99f)], { W - sd * (0.72f + 0.16f * h1), y, z }, { W - 0.02f * k, y + 0.94f * t, z + room2 * (0.68f + 0.28f * hash01 (i, r, 4)) });
                y += t;
            }
        }

    // Sofá à esquerda, almofadas, manta e um gato dormindo
    const float fy = juce::jmax (0.36f * L, 0.9f * k), fl = juce::jmin (2.1f * k, 0.46f * L);
    s.at ({ 0.03f * k, fy, 0.0f }, 0, 1.0f);
    s.cushion (sofa, { 0.0f, 0.0f, 0.10f * k }, { 0.88f * k, fl, 0.32f * k }, 0.05f * k);
    s.cushion (sofa, { 0.0f, 0.0f, 0.12f * k }, { 0.24f * k, fl, 0.84f * k }, 0.09f * k);
    for (const float y : { 0.0f, fl - 0.2f * k })
        s.cushion (sofa, { 0.0f, y, 0.10f * k }, { 0.90f * k, y + 0.2f * k, 0.60f * k }, 0.08f * k);
    for (int i = 0; i < 2; ++i)
    {
        const float a = 0.2f * k + static_cast<float> (i) * (0.5f * fl - 0.2f * k), b = a + 0.5f * fl - 0.21f * k;
        s.cushion (sofa, { 0.2f * k, a, 0.30f * k }, { 0.91f * k, b, 0.46f * k }, 0.06f * k);
        s.cushion (sofa, { 0.15f * k, a + 0.01f, 0.44f * k }, { 0.36f * k, b - 0.01f, 0.86f * k }, 0.09f * k);
    }
    s.cushion (mustard, { 0.34f * k, 0.24f * k, 0.46f * k }, { 0.50f * k, 0.64f * k, 0.84f * k }, 0.075f * k);
    s.cushion (blush, { 0.36f * k, fl - 0.62f * k, 0.46f * k }, { 0.52f * k, fl - 0.26f * k, 0.80f * k }, 0.075f * k);
    for (const V3 p : { V3 (0.08f * k, 0.08f * k, 0.0f), V3 (0.8f * k, 0.08f * k, 0.0f), V3 (0.8f * k, fl - 0.08f * k, 0.0f) })
        s.cylinder (walnut, p, p + axisZ * (0.12f * k), 0.018f * k, 0.028f * k, 8);
    const int fur = s.add (textured (texFabric, rgb (0xd88a40) * 1.5f));
    const V3 cat (0.66f * k, 0.5f * fl + 0.05f * k, 0.46f * k);
    s.sphere (fur, cat + V3 (0.0f, 0.0f, 0.07f * k), { 0.13f * k, 0.2f * k, 0.09f * k }, 14);
    s.sphere (fur, cat + V3 (0.07f * k, -0.16f * k, 0.07f * k), { 0.065f * k, 0.065f * k, 0.058f * k }, 12);
    for (const float y : { -0.195f, -0.125f })
        s.cylinder (fur, cat + V3 (0.06f * k, y * k, 0.10f * k), cat + V3 (0.06f * k, y * k, 0.155f * k), 0.022f * k, 0.002f, 6);
    s.tube (fur, { cat + V3 (0.0f, 0.18f * k, 0.03f * k), cat + V3 (0.12f * k, 0.17f * k, 0.025f * k), cat + V3 (0.16f * k, 0.05f * k, 0.025f * k), cat + V3 (0.15f * k, -0.08f * k, 0.03f * k) }, 0.022f * k, 7);
    s.home();
    if (H > 1.9f * k)
    {
        picture ({ 0.0f, fy + 0.30f * fl, 0.60f * H }, axisY * -1.0f, 0.42f * k, 0.56f * k, 1);
        picture ({ 0.0f, fy + 0.72f * fl, 0.60f * H }, axisY * -1.0f, 0.42f * k, 0.56f * k, 2);
    }

    if (H > 1.9f * k) // quadro e arandela na parede direita
    {
        const float py = juce::jmax (0.60f * L, sy0 + sl + 0.75f * k);
        picture ({ W, py, 0.60f * H }, axisY, 0.70f * k, 0.52f * k, 1);
        const V3 c (W - 0.10f * k, py + 0.72f * k, 0.66f * H);
        s.cylinder (kit.brass, { W, c.y, c.z - 0.06f * k }, { W - 0.02f * k, c.y, c.z - 0.06f * k }, 0.05f * k, 0.05f * k, 12);
        s.casts = false;
        s.cylinder (shade, c - axisZ * (0.08f * k), c + axisZ * (0.10f * k), 0.085f * k, 0.06f * k, 16, false);
        s.casts = true;
        s.lights.push_back (point (c + V3 (-0.05f * k, 0.0f, 0.1f * k), rgb (0xffb868) * (0.85f * k * k), 4.0f * k, 0.22f * k));
    }

    // Abajur de pé, violão, planta e poltrona
    const float lz = juce::jmin (1.62f * k, 0.68f * H);
    const V3 lamp (0.40f * k, fy - 0.33f * k, lz);
    s.at ({ lamp.x, lamp.y, 0.0f }, 0, 1.0f);
    s.lathe (kit.brass, {}, { { 0.15f * k, 0 }, { 0.14f * k, 0.02f * k }, { 0.014f * k, 0.035f * k }, { 0.012f * k, lz } }, 14);
    s.casts = false;
    s.cylinder (shade, { 0.0f, 0.0f, lz - 0.05f * k }, { 0.0f, 0.0f, lz + 0.22f * k }, 0.22f * k, 0.14f * k, 22, false);
    s.casts = true;
    s.home();
    const int burst = s.add (plain (rgb (0xd07c28), 0.88f, 0.07f)), leaf = s.add (plain (rgb (0x3f7a3c), 0.45f)), pot = s.add (plain (rgb (0xc87850), 0.35f));
    s.at ({ juce::jmin (n.fx + bx + 0.34f * k, W - 0.25f * k), 0.30f * k, 0.0f }, 0.12f, k);
    guitar (s, kit, burst, true);
    s.at ({ W - 0.36f * k, sy0 + sl + 0.42f * k, 0.0f }, 0, k * 0.95f);
    plant (s, pot, leaf, juce::jmin (1.35f, 0.62f * H / k), 20, 5);
    s.at ({ W - 0.62f * k, juce::jmax (0.66f * L, sy0 + sl + 1.15f * k), 0.0f }, 0.35f, k);
    s.cushion (mustard, { -0.42f, -0.36f, 0.16f }, { 0.40f, 0.36f, 0.44f }, 0.07f);
    s.cushion (mustard, { 0.22f, -0.36f, 0.2f }, { 0.44f, 0.36f, 0.98f }, 0.1f);
    s.cushion (mustard, { -0.40f, -0.42f, 0.2f }, { 0.40f, -0.26f, 0.62f }, 0.07f);
    s.cushion (mustard, { -0.40f, 0.26f, 0.2f }, { 0.40f, 0.42f, 0.62f }, 0.07f);
    for (const V3 p : { V3 (-0.32f, -0.3f, 0.0f), V3 (-0.32f, 0.3f, 0.0f), V3 (0.3f, -0.3f, 0.0f), V3 (0.3f, 0.3f, 0.0f) })
        s.cylinder (walnut, p, p + axisZ * 0.18f, 0.014f, 0.022f, 8);
    s.home();

    // Tapete no meio e rodapés
    const float rx0 = 0.27f * W, rx1 = 0.76f * W, ry0 = 0.27f * L, ry1 = juce::jmin (0.95f * L, 0.27f * L + 1.35f * (rx1 - rx0));
    auto rugM = textured (texCarpet);
    rugM.code = [=] (Surface& f) {
        const float u = (f.pos.x - rx0) / k, v = (f.pos.y - ry0) / k, e = juce::jmin (f.pos.x - rx0, rx1 - f.pos.x, juce::jmin (f.pos.y - ry0, ry1 - f.pos.y)) / k;
        const float d = std::abs (fract (u * 1.6f) - 0.5f) + std::abs (fract (v * 1.6f) - 0.5f), weave = 0.55f + 9.0f * luma (f.albedo);
        V3 c = rgb (0xd9ccb4);
        if (std::abs (d - 0.42f) < 0.05f) c = rgb (0x47606c);
        if (d < 0.14f) c = rgb (0xb8583c);
        if (e < 0.14f) c = e < 0.05f ? rgb (0x47606c) : rgb (0xb8583c);
        f.albedo = c * (0.62f * weave);
    };
    s.box (s.add (rugM), { rx0, ry0, 0.0f }, { rx1, ry1, 0.014f });
    for (const float x : { 0.0f, W - 0.018f * k })
        s.box (white, { x, 0.0f, 0.0f }, { x + 0.018f * k, s.yBack, 0.11f * k });
    s.box (white, { 0.0f, 0.0f, 0.0f }, { n.fx - bx, 0.018f * k, 0.11f * k });
    for (int i = 0; i <= countFor (s.yBack, 1.25f * k, 14); ++i) // vigas do teto
        s.box (oak, { 0.0f, 1.25f * k * static_cast<float> (i) + 0.1f * k, H - 0.10f * k }, { W, 1.25f * k * static_cast<float> (i) + 0.22f * k, H });
    // Varal de luzinhas na parede da frente
    std::vector<V3> cord;
    const float fz = 0.93f * H - 0.10f * k;
    for (int i = 0; i <= 48; ++i)
    {
        const float t = static_cast<float> (i) / 48, sag = 0.10f * k * (1.0f - std::pow (2.0f * fract (t * 3.0f) - 1.0f, 2.0f));
        cord.push_back ({ mix (0.02f * W, 0.98f * W, t), 0.05f * k, fz - sag });
        if (i % 3 == 1)
            s.sphere (bulb, cord.back() - axisZ * (0.025f * k), 0.013f * k, 6);
    }
    s.tube (kit.black, cord, 0.004f * k, 4);

    s.lights.push_back (point ({ lamp.x, lamp.y, lz + 0.05f * k }, rgb (0xffb868) * (2.4f * k * k), 6.0f * k, 0.28f * k));
    auto key = spot ({ 0.62f * W, 0.45f * L, H - 0.16f * k }, { 0.55f * W, 0.42f * L, 0.0f }, rgb (0xffc890) * (0.75f * H * H), 3.0f * juce::jmax (H, W), 80.0f, 0.9f);
    s.lights.push_back (key.with (0.0f, 640));
    s.lights.push_back (point ({ n.fx, bd + 0.30f * k, 0.38f * k }, rgb (0xff7a28) * (1.5f * k * k), 4.2f * k, 0.25f * k));
    s.lights.push_back (point ({ n.fx, 0.55f * bd, 0.22f * k }, rgb (0xff8a30) * (0.25f * k * k), 0.7f * k, 0.12f * k));
    auto moon = spot ({ n.wx - 0.35f * n.wh, -2.2f * k, n.wz1 + 1.5f * k }, { n.wx + 0.9f * n.wh, 1.3f * k, 0.0f }, rgb (0x7fa8ff) * (15.0f * k * k), 12.0f * k, 40.0f);
    moon.beam = 0.006f / k;
    moon.gobo = [=, from = moon.pos] (V3 p) -> V3 {
        if (p.y <= 0) return {};
        const float t = (0.0f - from.y) / (p.y - from.y);
        const V3 q = from + (p - from) * t;
        const float a = std::abs (q.x - n.wx) / n.wh, z = (q.z - n.wz0) / (n.wz1 - n.wz0);
        const float v = smooth (1.0f, 0.95f, a) * smooth (0.04f, 0.09f, a) * smooth (0.0f, 0.04f, z) * smooth (1.0f, 0.96f, z) * smooth (0.015f, 0.04f, std::abs (z - 0.36f)) * smooth (0.015f, 0.04f, std::abs (z - 0.68f));
        return V3 (v, v, v);
    };
    s.lights.push_back (moon);
    s.lights.push_back (point ({ n.wx, 0.4f * k, 0.5f * H }, rgb (0x6f98f0) * (0.35f * k * k), 2.5f * k, 0.4f * k));
    s.ambientUp = rgb (0x8a7868) * 0.52f;
    s.ambientSide = rgb (0x84756e) * 0.52f;
    s.ambientDown = rgb (0x9c7458) * 0.62f;
    s.contrast = 1.2f;
    s.bloom = 0.5f;
    s.occlusionRadius = juce::jlimit (0.1f, 0.6f, 0.13f * H);
    s.render (g);
}

inline void livingLive (juce::Graphics& g, const ArenaView& v)
{
    const Living n (v.p);
    const float t = static_cast<float> (v.time);
    const float flicker = 0.7f + 0.18f * std::sin (t * 9.0f + 2.0f * std::sin (t * 3.1f)) + 0.12f * std::sin (t * 17.0f);
    haloAt (g, v, { n.fx, 0.3f * n.k, 0.28f * n.k }, 0.95f * n.k, juce::Colour (0xffff8a30).withAlpha (flicker * (0.20f + 0.20f * v.tail + 0.2f * v.hit)));
    // Neve do lado de fora
    if (! v.inFront ({ static_cast<double> (n.wx), 0.0, static_cast<double> (n.wz0) }))
        return;
    const int count = v.bounds.getWidth() < 400 ? 8 : 45;
    for (int i = 0; i < count; ++i)
    {
        const float depth = 0.5f + 0.5f * hash01 (i, 31), z = 1.0f - fract (hash01 (i, 32) + 0.05f * t * depth), x = 2 * fract (hash01 (i, 33) + 0.012f * t + 0.015f * std::sin (0.7f * t + static_cast<float> (i))) - 1;
        const V3 p (n.wx + 0.94f * n.wh * x, -0.1f * n.k, mix (n.wz0, n.wz1, z));
        const auto q = v.project (p);
        const float r = juce::jmax (0.5f, 0.009f * n.k * depth * v.pixelsPerMetre (p));
        g.setColour (juce::Colour (0xffe8f0ff).withAlpha (0.65f * depth));
        g.fillEllipse (q.x - r, q.y - r, 2 * r, 2 * r);
    }
}

//==============================================================================
struct Booth
{
    float W, L, H, k, wz0, wz1, wh;
    explicit Booth (const Params& p) : W (p.width), L (p.length), H (p.height)
    {
        k = juce::jlimit (0.55f, 4.5f, juce::jmin (W / 2.4f, H / 2.4f, L / 2.2f));
        wz0 = 0.40f * H; wz1 = 0.72f * H; wh = 0.29f * W;
    }
    V3 mic() const { return { W - 0.50f * k, juce::jmax (0.56f * L, 0.9f * k), juce::jmin (1.36f * k, 0.66f * H) }; }
};

inline void boothBack (juce::Graphics& g, const ArenaView& view)
{
    Scene s (view, g);
    const Booth n (view.p);
    const float W = n.W, H = n.H, L = n.L, k = n.k, mid = 0.5f * W;
    const Kit kit (s);
    const auto wallM = material (view.p.walls), ceilM = material (view.p.ceiling);
    auto floorM = material (view.p.floor);
    if (view.p.floor == carpet) floorM.tint = { 1.0f, 1.4f, 2.8f };
    floorM.mirror = 0.3f;
    const int wall = s.add (wallM.tinted ({ 0.55f, 0.55f, 0.6f })), floor = s.add (floorM), ceiling = s.add (ceilM.tinted ({ 0.6f, 0.6f, 0.66f }));
    const std::array<int, 3> pads { s.add (wallM.tinted ({ 1.25f, 1.25f, 1.35f })), s.add (wallM.tinted ({ 0.75f, 0.76f, 0.92f })), s.add (wallM.tinted ({ 1.5f, 1.2f, 1.75f })) };
    const int violet = s.add (glowing (rgb (0x9a50ff) * 5.0f)), blue = s.add (glowing (rgb (0x3f8cff) * 5.0f)), black = s.add (plain (rgb (0x121216), 0.5f)), warm = s.add (glowing (rgb (0xffd8a8) * 5.0f));

    s.shell (-1, wall, wall, floor, ceiling);
    const Scene::Opening window { mid, n.wh, n.wz0, n.wz1, -1.0f };
    s.wall (wall, {}, axisX, W, 0, H, { window }, { 0.0f, -0.18f * k, 0.0f }, black);

    // Placas de espuma: cunhas de verdade, alternando o sentido, com luz entre as fileiras
    const float size = juce::jmax (0.40f, juce::jmax (W, L) / 24.0f) * juce::jmin (1.0f, H / 1.6f), deep = 0.075f * juce::jmin (k, 1.6f);
    const auto pad = [&] (V3 o, V3 u, V3 out, float w, float h, int m, bool upright, int ridges) {
        const V3 a = upright ? u * w : axisZ * h, b = upright ? axisZ * h : u * w; // a atravessa as cunhas, b corre com elas
        const V3 lift = out * (0.35f * deep), peak = out * deep;
        for (int i = 0; i < ridges; ++i)
        {
            const float t0 = static_cast<float> (i) / static_cast<float> (ridges), t1 = static_cast<float> (i + 1) / static_cast<float> (ridges), tm = 0.5f * (t0 + t1);
            s.quad (m, o + a * t0 + lift, o + a * tm + peak, o + a * tm + peak + b, o + a * t0 + lift + b);
            s.quad (m, o + a * tm + peak, o + a * t1 + lift, o + a * t1 + lift + b, o + a * tm + peak + b);
            for (const V3 end : { V3 (0.0f, 0.0f, 0.0f), b })
                s.tri (m, o + a * t0 + lift + end, o + a * tm + peak + end, o + a * t1 + lift + end, {}, {}, {}, {}, {}, {}, false);
        }
        s.quad (m, o, o + b, o + b + lift, o + lift);
        s.quad (m, o + a, o + a + b, o + a + b + lift, o + a + lift);
        s.quad (m, o, o + a, o + a + lift, o + lift);
        s.quad (m, o + b, o + a + b, o + a + b + lift, o + b + lift);
    };
    const float zBase = 0.05f * H, zTop = 0.955f * H;
    const int rows = juce::jlimit (2, 24, juce::roundToInt ((zTop - zBase) / size));
    const float rh = (zTop - zBase) / static_cast<float> (rows), gap = 0.035f * rh;
    const auto cover = [&] (V3 origin, V3 u, V3 out, float len, auto&& skip, int seed) {
        const int cols = juce::jlimit (1, 90, juce::roundToInt (len / size));
        const float cw = len / static_cast<float> (cols);
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
            {
                const float u0 = cw * static_cast<float> (c) + gap, z = zBase + rh * static_cast<float> (r) + gap;
                if (skip (u0 - gap, u0 - gap + cw, z - gap, z - gap + rh))
                    continue;
                const V3 o = origin + u * u0 + axisZ * z;
                const int ridges = s.pixels (o) * cw / 6.0f > 9.0f ? 6 : 3;
                pad (o, u, out, cw - 2 * gap, rh - 2 * gap, pads[static_cast<std::size_t> ((r + c) % 2 == 0 ? 0 : (hash01 (r, c, seed) > 0.7f ? 2 : 1))], (r + c) % 2 == 0, ridges);
            }
    };
    const float e = 0.07f * k;
    cover ({}, axisX, axisY, W, [&] (float a, float b, float z0, float z1) { return b > mid - n.wh - e && a < mid + n.wh + e && z1 > n.wz0 - e && z0 < n.wz1 + e + 0.18f * H * (std::abs (0.5f * (a + b) - mid) < 0.24f * W ? 1.0f : 0.0f); }, 1);
    const auto none = [] (float, float, float, float) { return false; };
    cover ({}, axisY, axisX, s.yBack, none, 2);
    cover ({ W, 0.0f, 0.0f }, axisY, -axisX, s.yBack, none, 3);

    // Perfis de luz nos cantos
    s.casts = false;
    const float r = 0.014f * k;
    for (const float x : { 1.6f * deep, W - 1.6f * deep })
    {
        const int m = x < mid ? violet : blue;
        s.cylinder (m, { x, 1.6f * deep, 0.02f }, { x, 1.6f * deep, H }, r, r, 6, false);
        s.cylinder (m, { x, 1.6f * deep, H - 0.03f * H }, { x, s.yBack, H - 0.03f * H }, r, r, 6, false);
        s.cylinder (m, { x, 1.6f * deep, 0.025f * H }, { x, s.yBack, 0.025f * H }, 0.7f * r, 0.7f * r, 6, false);
    }

    // Janela para a técnica, com moldura
    s.box (black, { mid - n.wh - e, 0.0f, n.wz0 - e }, { mid + n.wh + e, 0.09f * k, n.wz0 });
    s.box (black, { mid - n.wh - e, 0.0f, n.wz1 }, { mid + n.wh + e, 0.09f * k, n.wz1 + e });
    s.box (black, { mid - n.wh - e, 0.0f, n.wz0 }, { mid - n.wh, 0.09f * k, n.wz1 });
    s.box (black, { mid + n.wh, 0.0f, n.wz0 }, { mid + n.wh + e, 0.09f * k, n.wz1 });
    const float back = -1.9f * k, wz = n.wz1 - n.wz0;
    const int plum = s.add (textured (texFabric, rgb (0x5a4258))), slat = s.add (textured (texWood, { 1.0f, 0.75f, 0.55f }));
    s.quad (plum, { mid - 2.4f * n.wh, back, 0.0f }, { mid + 2.4f * n.wh, back, 0.0f }, { mid + 2.4f * n.wh, back, H }, { mid - 2.4f * n.wh, back, H });
    for (const float side : { -1.0f, 1.0f })
        s.quad (plum, { mid + side * 1.8f * n.wh, back, 0.0f }, { mid + side * 1.8f * n.wh, -0.18f * k, 0.0f }, { mid + side * 1.8f * n.wh, -0.18f * k, H }, { mid + side * 1.8f * n.wh, back, H });
    for (int i = 0; i < 16; ++i)
        s.box (slat, { mid + (static_cast<float> (i) - 8.0f) * 0.19f * n.wh, back, 0.0f }, { mid + (static_cast<float> (i) - 7.4f) * 0.19f * n.wh, back + 0.05f * k, H });
    auto wave = glowing ({});
    const float sx = mid - 0.36f * n.wh, sw = 0.56f * n.wh, sz = n.wz0 + 0.46f * wz, shh = 0.26f * wz;
    wave.code = [=] (Surface& f) { // tela com a gravação andando
        const float u = (f.pos.x - sx) / sw, z = (f.pos.z - sz) / shh, track = std::floor ((z + 1) * 2.0f), y = std::abs (fract ((z + 1) * 2.0f) - 0.5f) * 2.2f;
        const float amp = 0.15f + 0.85f * noise ((u + 2) * 34.0f, track * 3.0f + 0.5f) * noise ((u + 3) * 5.0f, track + 0.5f, 256, 2);
        static const std::array<V3, 4> tones { rgb (0x50d8ff), rgb (0x8cf08c), rgb (0xffc850), rgb (0xff6a9a) };
        f.glow = rgb (0x18222e) * 0.9f + (y < amp && u < 0.35f ? tones[static_cast<std::size_t> (juce::jlimit (0, 3, static_cast<int> (track)))] * 1.6f : V3());
        if (std::abs (u - 0.35f) < 0.012f) f.glow = V3 (3.0f, 3.0f, 3.0f);
    };
    s.box (black, { sx - 1.06f * sw, -1.02f * k, sz - 1.1f * shh }, { sx + 1.06f * sw, -0.99f * k, sz + 1.1f * shh });
    s.quad (s.add (wave), { sx - sw, -0.98f * k, sz - shh }, { sx + sw, -0.98f * k, sz - shh }, { sx + sw, -0.98f * k, sz + shh }, { sx - sw, -0.98f * k, sz + shh });
    s.box (black, { mid - 1.5f * n.wh, -0.9f * k, n.wz0 - 0.1f * k }, { mid + 1.5f * n.wh, -0.3f * k, n.wz0 + 0.07f * wz });
    auto faders = plain (rgb (0x15161a), 0.3f);
    faders.code = [k] (Surface& f) {
        const float u = f.pos.x / (0.055f * k), c = std::abs (fract (u) - 0.5f), at = 0.2f + 0.6f * hash01 (static_cast<int> (std::floor (u)), 8), v = fract (f.v / (0.6f * k));
        if (std::abs (v - at) < 0.035f && c < 0.28f) f.glow = rgb (0xffb050) * 1.2f;
        else if (v > 0.9f && c < 0.12f) f.glow = rgb (hash01 (static_cast<int> (std::floor (u)), 9) > 0.5f ? 0x40e080u : 0xff5040u) * 2.0f;
    };
    s.quad (s.add (faders), { mid - 1.5f * n.wh, -0.3f * k, n.wz0 + 0.075f * wz }, { mid + 1.5f * n.wh, -0.3f * k, n.wz0 + 0.075f * wz }, { mid + 1.5f * n.wh, -0.9f * k, n.wz0 + 0.12f * wz }, { mid - 1.5f * n.wh, -0.9f * k, n.wz0 + 0.12f * wz });
    s.at ({ mid + 0.62f * n.wh, -1.25f * k, n.wz0 + 0.62f * wz - 1.62f * 0.8f * k }, pi - 0.25f, 0.8f * k);
    person (s, s.add (plain (rgb (0x33506a))), s.add (plain (rgb (0x9a6a50))), s.add (plain (rgb (0x1a1210), 0.4f)), 0, 200);
    s.home();
    s.casts = true;

    // Letreiro ON AIR
    const float oz = juce::jmin (n.wz1 + e + 0.10f * H, 0.90f * H), os = juce::jmin (0.115f * k, 0.05f * H), ow = 2.9f * os;
    s.cushion (black, { mid - ow, 0.0f, oz - 0.95f * os }, { mid + ow, 0.08f * k, oz + 0.95f * os }, 0.03f * k, 12);
    strokes (s, kit.red, "ON AIR", { mid - 2.20f * os, 0.09f * k, oz - 0.5f * os }, axisX, axisZ, os, 0.085f * os);

    // Microfone grande em primeiro plano, à direita
    const float mk = 1.75f * k;
    const V3 mic = n.mic();
    s.at ({ mic.x, mic.y, 0.0f }, 0.35f, mk);
    studioMic (s, kit, mic.z / mk, 0.62f);
    s.home();

    // À esquerda: estante de partitura com a letra e luminária, banco e fones
    const float mx = 0.52f * k, my = juce::jmax (0.36f * L, 0.7f * k), sz2 = juce::jmin (1.12f * k, 0.5f * H);
    s.at ({ mx, my, 0.0f }, -0.5f, k);
    tripod (s, kit.black, 0.27f, sz2 / k, 0.011f);
    {
        const V3 up = unit ({ 0.0f, -0.38f, 1.0f }), o (0.0f, 0.05f, sz2 / k - 0.02f), out = cross (axisX, up) * -1.0f;
        s.extrude (kit.black, o, axisX, up, { { -0.26f, 0 }, { 0.26f, 0 }, { 0.26f, 0.35f }, { -0.26f, 0.35f } }, out * 0.012f, true, true);
        s.extrude (kit.black, o, axisX, up, { { -0.26f, 0 }, { 0.26f, 0 }, { 0.26f, 0.015f }, { -0.26f, 0.015f } }, out * 0.06f, true, true);
        auto lyrics = plain (rgb (0xf0e8d8), 0.1f);
        lyrics.code = [] (Surface& f) {
            const float line = f.v / 0.021f, w = fract (f.u * 23.0f + 3.0f * hash01 (static_cast<int> (line), 2)), len = 0.08f + 0.09f * hash01 (static_cast<int> (line), 3);
            if (fract (line) < 0.42f && w > 0.18f && std::fmod (f.u + 10.0f, 0.215f) < len + 0.02f && static_cast<int> (line) % 5 != 4) f.albedo = rgb (0x3a3634);
        };
        const int sheet = s.add (lyrics);
        for (const float x : { -0.225f, 0.01f })
            s.quadUV (sheet, o + axisX * x + out * 0.016f + up * 0.02f, o + axisX * (x + 0.205f) + out * 0.016f + up * 0.02f, o + axisX * (x + 0.205f) + out * 0.016f + up * 0.31f, o + axisX * x + out * 0.016f + up * 0.31f, { 0, 0.29f }, { 0.205f, 0.29f }, { 0.205f, 0 }, { 0, 0 });
        s.tube (kit.chrome, { o + up * 0.35f, o + up * 0.45f + out * 0.04f, o + up * 0.44f + out * 0.12f }, 0.006f, 6);
        s.cylinder (warm, o + up * 0.44f + out * 0.12f - axisX * 0.06f, o + up * 0.44f + out * 0.12f + axisX * 0.06f, 0.013f, 0.013f, 8);
    }
    const V3 lampAt = s.where ({ 0.0f, 0.18f, sz2 / k + 0.36f });
    s.home();
    const float hx = 0.30f * k, hy = my + 0.95f * k, hz = juce::jmin (1.45f * k, 0.62f * H);
    s.cylinder (kit.chrome, { 0.0f, hy, hz + 0.09f * k }, { hx * 0.75f, hy, hz + 0.09f * k }, 0.012f * k, 0.012f * k, 8);
    std::vector<V3> band;
    for (int i = 0; i <= 14; ++i)
        band.push_back ({ hx * 0.6f, hy + 0.10f * k * std::cos (pi * static_cast<float> (i) / 14), hz - 0.02f * k + 0.115f * k * std::sin (pi * static_cast<float> (i) / 14) });
    s.tube (kit.leather, band, 0.014f * k, 7);
    for (const float q : { -1.0f, 1.0f })
    {
        const V3 c (hx * 0.6f, hy + q * 0.10f * k, hz - 0.055f * k);
        s.cylinder (kit.black, c, c + V3 (0.0f, q * 0.045f * k, 0.0f), 0.055f * k, 0.045f * k, 16);
        s.cylinder (kit.leather, c, c - V3 (0.0f, q * 0.028f * k, 0.0f), 0.058f * k, 0.05f * k, 16);
        s.cylinder (kit.chrome, c + V3 (0.0f, q * 0.046f * k, 0.0f), c + V3 (0.0f, q * 0.05f * k, 0.0f), 0.026f * k, 0.026f * k, 12);
    }

    // Difusor de luz no teto
    const float cx = juce::jmin (0.20f * W, 0.8f * k), cl = juce::jmin (0.085f * L, 0.5f * k), cy = 0.36f * L;
    s.box (black, { mid - cx, cy - cl, 0.965f * H }, { mid + cx, cy + cl, H });
    s.box (s.add (glowing (rgb (0xc8d4ff) * 1.5f)), { mid - 0.94f * cx, cy - 0.86f * cl, 0.96f * H }, { mid + 0.94f * cx, cy + 0.86f * cl, 0.966f * H });

    const float K = juce::jmax (W, H, 0.7f * L);
    s.lights.push_back (spot ({ mid, 0.42f * L, 0.95f * H }, { mid, 0.42f * L, 0.0f }, rgb (0xd0dcff) * (0.42f * K * K), 2.0f * K, 84.0f, 0.95f).with (0.0f, 512));
    s.lights.push_back (point ({ 0.12f * W, 0.25f * k, 0.75f * H }, rgb (0x9040ff) * (0.26f * K * K), 1.1f * K, 0.13f * K));
    s.lights.push_back (point ({ 0.88f * W, 0.25f * k, 0.75f * H }, rgb (0x2f78ff) * (0.26f * K * K), 1.1f * K, 0.13f * K));
    s.lights.push_back (point ({ 0.12f * W, 1.05f * L, 0.62f * H }, rgb (0x8040ff) * (0.24f * K * K), 1.3f * K, 0.13f * K));
    s.lights.push_back (point ({ 0.88f * W, 1.05f * L, 0.62f * H }, rgb (0x2f78ff) * (0.24f * K * K), 1.3f * K, 0.13f * K));
    s.lights.push_back (point ({ mid, 0.25f * k, oz }, rgb (0xff3020) * (0.25f * k * k), 1.6f * k, 0.14f * k));
    s.lights.push_back (point (lampAt, rgb (0xffc888) * (0.055f * k * k), 1.6f * k, 0.12f * k));
    s.lights.push_back (point ({ mid, -1.1f * k, 0.85f * H }, rgb (0xffb878) * (1.1f * k * k), 3.0f * k, 0.3f * k));
    s.lights.push_back (point ({ mic.x - 0.55f * k, mic.y + 0.75f * k, mic.z + 0.5f * k }, rgb (0xffe0c0) * (0.16f * k * k), 1.5f * k, 0.15f * k)); // recorta o microfone
    s.ambientUp = rgb (0x5a5a98) * 0.6f;
    s.ambientSide = rgb (0x544c84) * 0.6f;
    s.ambientDown = rgb (0x443c74) * 0.6f;
    s.contrast = 1.2f;
    s.bloom = 0.55f;
    s.occlusionRadius = juce::jlimit (0.08f, 0.4f, 0.1f * H);
    s.render (g);
}

inline void boothLive (juce::Graphics& g, const ArenaView& v)
{
    const Booth n (v.p);
    const float pulse = 0.5f + 0.5f * std::sin (static_cast<float> (v.time) * 1.3f);
    haloAt (g, v, { 0.5f * n.W, 0.1f * n.k, 0.87f * n.H }, 0.55f * n.k, juce::Colour (0xffff3828).withAlpha (0.08f + 0.08f * pulse + 0.3f * v.hit));
    haloAt (g, v, { 0.06f * n.W, 0.1f * n.k, 0.6f * n.H }, 0.5f * n.k, juce::Colour (0xff9050ff).withAlpha (0.05f + 0.22f * v.tail));
    haloAt (g, v, { 0.94f * n.W, 0.1f * n.k, 0.6f * n.H }, 0.5f * n.k, juce::Colour (0xff4088ff).withAlpha (0.05f + 0.22f * v.tail));
    haloAt (g, v, n.mic(), 0.35f * n.k, juce::Colour (0xffdfe8ff).withAlpha (0.03f + 0.25f * v.hit));
}
} // namespace arenasADetail

inline const std::vector<Arena>& arenasA()
{
    using namespace arenasADetail;
    static const std::vector<Arena> list {
        { "cathedral", "Cathedral", "Every note hangs in the air", "Stone Cathedral", 0xffe0b050, cathedralBack, cathedralLive },
        { "chapel", "Village Chapel", "Warm wood, holy light", "Village Chapel", 0xffffb870, chapelBack, chapelLive },
        { "concerthall", "Concert Hall", "Every seat is taken", "Concert Hall", 0xffe8a040, hallBack, hallLive },
        { "studio", "Tracking Room", "The red light is on", "Tracking Room", 0xffff6048, studioBack, studioLive },
        { "club", "Night Club", "Low ceiling, loud crowd", "Clean Guitar Club", 0xffff3fa0, clubBack, clubLive },
        { "livingroom", "Living Room", "Close, soft and honest", "Living Room", 0xffffc070, livingBack, livingLive },
        { "booth", "Vocal Booth", "Just you and the mic", "Dry Vocal Booth", 0xff9fb4ff, boothBack, boothLive },
    };
    return list;
}
} // namespace sala
