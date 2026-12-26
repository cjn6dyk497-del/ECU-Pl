#pragma once

// Objetos renderizados que a janela põe na sala: a fonte do som e a cabeça que ouve.
// Cada objeto traz, por ângulo, três camadas de luz branca (ambiente, da esquerda e da direita).
// Aqui elas são somadas em linear com a luz do lugar e passam pela mesma curva da foto.

#include "ArenaPhoto.h"
#include "SpriteInfo.h"

namespace sala::sprite
{
struct Source // o que pode soar na sala
{
    const char* key;
    const char* name;
};
inline constexpr std::array<Source, 7> sources { { { "speaker", "Speaker" }, { "voice", "Voice" }, { "guitar", "Guitar" }, { "amp", "Amp" }, { "drums", "Drums" }, { "piano", "Piano" }, { "cello", "Cello" } } };

inline int findSource (const juce::String& key)
{
    for (std::size_t i = 0; i < sources.size(); ++i)
        if (key == sources[i].key)
            return static_cast<int> (i);
    return -1;
}

inline const SpriteInfo* findInfo (const juce::String& key)
{
    for (const auto& i : spriteInfos)
        if (key == i.key)
            return &i;
    return nullptr;
}

struct Sheet
{
    const SpriteInfo* info = nullptr;
    struct Level
    {
        photo::Raster colour, mask; // mask: R = objeto, G = sombra no chão
    };
    std::vector<Level> levels;                 // cada um com metade do anterior
    std::vector<juce::Rectangle<float>> body;  // por quadro, onde há objeto (px do quadro inteiro)
};

// Pode levar umas dezenas de ms: fora da thread da janela.
inline std::shared_ptr<const Sheet> load (const juce::String& key)
{
    auto out = std::make_shared<Sheet>();
    out->info = findInfo (key);
    Sheet::Level first;
    if (out->info == nullptr || ! photo::detail::decode (key + "_jpg", first.colour) || ! photo::detail::decode (key + "m_png", first.mask))
        return nullptr;
    const auto& info = *out->info;
    if (first.colour.w < info.frames * info.width || first.colour.h < 3 * info.height || first.mask.w < info.frames * info.width || first.mask.h < info.height)
        return nullptr;
    for (int f = 0; f < info.frames; ++f)
    {
        juce::Rectangle<int> box;
        for (int y = 0; y < info.height; y += 2)
            for (int x = 0; x < info.width; x += 2)
                if (first.mask.px[(static_cast<std::size_t> (y) * static_cast<std::size_t> (first.mask.w) + static_cast<std::size_t> (f * info.width + x)) * 4] > 100)
                    box = box.isEmpty() ? juce::Rectangle<int> (x, y, 2, 2) : box.getUnion ({ x, y, 2, 2 });
        out->body.push_back (box.toFloat());
    }
    out->levels.push_back (std::move (first));
    for (int i = 0; i < 2; ++i)
        out->levels.push_back ({ photo::detail::halved (out->levels.back().colour), photo::detail::halved (out->levels.back().mask) });
    return out;
}

//==============================================================================
// Luz do lugar onde o objeto está, na mesma escala da foto.
struct Lighting
{
    photo::Rgb ambient { 0.5f, 0.5f, 0.5f }, left { 0.4f, 0.4f, 0.4f }, right { 0.4f, 0.4f, 0.4f };
    float shadow = 0.75f;

    bool isNear (const Lighting& o) const
    {
        const auto same = [] (photo::Rgb a, photo::Rgb b) {
            const auto one = [] (float x, float y) { return std::abs (x - y) < 0.05f * (x + y) + 0.002f; };
            return one (a.r, b.r) && one (a.g, b.g) && one (a.b, b.b);
        };
        return same (ambient, o.ambient) && same (left, o.left) && same (right, o.right) && std::abs (shadow - o.shadow) < 0.02f;
    }
    Lighting operator* (float k) const { return { ambient * k, left * k, right * k, shadow }; }
};

inline float luminance (photo::Rgb c) { return 0.27f * c.r + 0.65f * c.g + 0.08f * c.b; }

inline Lighting lightingAt (const Arena& arena, const Params& p, Vec3 floorPoint)
{
    using photo::Rgb;
    using photo::Summary;
    const auto known = photo::summary (arena);
    Lighting out;
    if (! known.lit)
        return out;
    const auto fit = photo::fitOf (arena, p);
    const double depth = juce::jmax (0.5, fit.eye.y - floorPoint.y);
    const double u = (floorPoint.x - fit.eye.x) / depth / fit.sideways, v = (floorPoint.z - fit.eye.z) / depth / fit.upwards;
    const float cx = static_cast<float> ((0.5 + 0.5 * u) * Summary::across), cy = static_cast<float> ((0.5 - 0.75 * v) * Summary::down);

    // Chão em volta do objeto e, em menor parte, a luz geral da sala.
    Rgb near {}, all {}, leftLamps {}, rightLamps {};
    float nearWeight = 1.0e-6f;
    for (int y = 0; y < Summary::down; ++y)
        for (int x = 0; x < Summary::across; ++x)
        {
            const auto i = static_cast<std::size_t> (y * Summary::across + x);
            const float dx = static_cast<float> (x) + 0.5f - cx, dy = static_cast<float> (y) + 0.5f - juce::jlimit (0.0f, static_cast<float> (Summary::down) - 1.0f, cy);
            const float w = std::exp (-(dx * dx / 18.0f + dy * dy / 5.0f));
            near = near + known.arriving[i] * w;
            nearWeight += w;
            all = all + known.arriving[i];
            // De que lado vêm as luzes: janelas, lâmpadas e paredes claras da própria foto.
            const auto& seen = known.colours[i];
            const float bright = juce::jmax (0.0f, luminance (seen) - 0.12f);
            const float reach = bright * bright / (0.05f + (dx * dx + dy * dy) / 900.0f);
            const float side = photo::smooth (-4.0f, 4.0f, dx);
            leftLamps = leftLamps + seen * (reach * (1.0f - side));
            rightLamps = rightLamps + seen * (reach * side);
        }
    near = near * (1.0f / nearWeight);
    all = all * (1.0f / static_cast<float> (known.arriving.size()));
    auto base = near * 0.65f + all * 0.35f;
    base = base * (juce::jlimit (0.16f, 2.2f, luminance (base)) / juce::jmax (1.0e-4f, luminance (base))); // nunca some no escuro

    const float l = luminance (leftLamps) + 1.0e-5f, r = luminance (rightLamps) + 1.0e-5f, level = luminance (base);
    const float share = 0.12f + 0.76f * photo::smooth (0.12f, 0.88f, l / (l + r));
    const auto key = [&] (Rgb lamps, float amount) {
        const auto tint = lamps * (level / juce::jmax (1.0e-5f, luminance (lamps)));
        return photo::mix (base, tint, 0.55f) * amount;
    };
    out.ambient = base * 0.62f;
    out.left = key (leftLamps, 2.1f * share);
    out.right = key (rightLamps, 2.1f * (1.0f - share));
    return out;
}

//==============================================================================
// Um quadro já iluminado, no tamanho do nível escolhido. stretch: quanto o tubo do pedestal cresce, em px do quadro inteiro.
inline juce::Image develop (const Sheet& sheet, int frame, std::size_t level, float stretch, const Lighting& light)
{
    const auto& info = *sheet.info;
    const auto& l = sheet.levels[level];
    const int div = 1 << level, w = info.width / div, row = info.height / div, x0 = frame * info.width / div;
    const int tubeA = juce::roundToInt (info.tubeTop) / div, tubeB = juce::roundToInt (info.tubeBottom) / div, extra = tubeB > tubeA ? juce::jmax (tubeA - tubeB + 2, juce::roundToInt (stretch) / div) : 0;
    const int h = row + extra;
    juce::Image image (juce::Image::ARGB, juce::jmax (1, w), juce::jmax (1, h), false, juce::SoftwareImageType());
    juce::Image::BitmapData out (image, juce::Image::BitmapData::writeOnly);

    static const auto linear = [] {
        std::array<float, 256> t {};
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const float s = static_cast<float> (i) / 255.0f;
            t[i] = s <= 0.04045f ? s / 12.92f : std::pow ((s + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    const auto& curve = photo::detail::film();
    const std::array<std::array<float, 3>, 3> tint { { { light.ambient.r, light.ambient.g, light.ambient.b }, { light.left.r, light.left.g, light.left.b }, { light.right.r, light.right.g, light.right.b } } };
    for (int y = 0; y < h; ++y)
    {
        int from = y;
        if (extra != 0 && y >= tubeA)
            from = y < tubeB + extra ? tubeA + (y - tubeA) * (tubeB - tubeA) / juce::jmax (1, tubeB - tubeA + extra) : y - extra;
        from = juce::jlimit (0, row - 1, from);
        const auto at = [&] (const photo::Raster& r, int layer) {
            return r.px.data() + (static_cast<std::size_t> (juce::jmin (r.h - 1, (layer * info.height) / div + from)) * static_cast<std::size_t> (r.w) + static_cast<std::size_t> (x0)) * 4;
        };
        const auto* mask = at (l.mask, 0);
        const std::array<const juce::uint8*, 3> layers { at (l.colour, 0), at (l.colour, 1), at (l.colour, 2) };
        // Sombra só no chão, perto do pé do objeto.
        const float onFloor = light.shadow * juce::jlimit (0.0f, 1.0f, (static_cast<float> (from * div) - info.anchorY) / (0.2f * info.perMetre) + 4.0f);
        auto* to = reinterpret_cast<juce::PixelARGB*> (out.getLinePointer (y));
        for (int x = 0; x < w; ++x, ++to)
        {
            const int cover = mask[x * 4], shade = static_cast<int> (static_cast<float> (mask[x * 4 + 1]) * onFloor);
            if (cover == 0)
            {
                to->setARGB (static_cast<juce::uint8> (shade), 0, 0, 0);
                continue;
            }
            std::array<int, 3> rgb {};
            for (std::size_t c = 0; c < 3; ++c)
            {
                float sum = 1.0e-5f;
                for (std::size_t k = 0; k < 3; ++k)
                    sum += linear[layers[k][static_cast<std::size_t> (x) * 4 + c]] * tint[k][c];
                rgb[c] = curve[static_cast<std::size_t> (juce::jlimit (0, 11263, static_cast<int> ((photo::detail::fastLog2 (sum) + 18.0f) * 512.0f)))] * cover / 255;
            }
            to->setARGB (static_cast<juce::uint8> (cover + (255 - cover) * shade / 255), static_cast<juce::uint8> (rgb[0]), static_cast<juce::uint8> (rgb[1]), static_cast<juce::uint8> (rgb[2]));
        }
    }
    return image;
}

//==============================================================================
// Um objeto na cena: onde está, para onde olha e como se vê agora.
class Prop
{
public:
    void setSheet (std::shared_ptr<const Sheet> s)
    {
        if (s == sheet)
            return;
        sheet = std::move (s);
        frame = -1;
        lit = previous = sized = {};
    }
    const SpriteInfo* info() const { return sheet != nullptr ? sheet->info : nullptr; }
    bool isTurning() const { return sinceTurn < turnTime; }
    void tick (double seconds) { sinceTurn += seconds; }

    // Onde o objeto aparece, em pixels lógicos. Vazio se não há o que mostrar.
    juce::Rectangle<float> body() const { return shown ? box : juce::Rectangle<float>(); }

    // Um microfone no pedestal é fino demais para se ver a 40 m: cresce mais, só em cima, porque o tubo mantém a altura.
    static double mostEnlarged (const SpriteInfo& i, double broad) { return i.tubeBottom > i.tubeTop ? juce::jlimit (1.2, 2.0, 1.2 * 0.6 / juce::jmax (0.1, broad)) : 1.2; }
    static constexpr double clearPerMetre = 74.0; // px por metro em que já se vê bem

    // at: ponto que soa (ou ouve); facing: para onde a frente olha. widest: largura máxima na tela.
    void place (const ArenaCamera& camera, Vec3 at, Vec3 facing, bool fromBehind, float widest)
    {
        const Vec3 base { at.x, at.y, 0.0 };
        shown = sheet != nullptr && camera.depth (base) > 0.6;
        if (! shown)
            return;
        const auto& i = *sheet->info;
        // Ângulo entre a frente do objeto e a câmera; positivo quando vira para a direita da tela.
        const double tx = camera.eye.x - at.x, ty = camera.eye.y - at.y, sign = fromBehind ? -1.0 : 1.0;
        const double along = sign * (facing.x * tx + facing.y * ty), across = facing.x * ty - facing.y * tx;
        const double degrees = std::atan2 (across, along) * 180.0 / juce::MathConstants<double>::pi;
        const double wanted = juce::jlimit (0.0, static_cast<double> (i.frames - 1), (degrees - i.firstAngle) / i.stepAngle);
        if (frame < 0 || std::abs (wanted - frame) > 0.62) // folga: não fica trocando na divisa
        {
            if (frame >= 0 && sized.isValid())
            {
                previous = sized;
                sinceTurn = 0.0;
            }
            frame = juce::roundToInt (wanted);
            stale = true;
        }
        const double real = camera.pixelsPerMetre (base);
        const double broad = sheet->body[static_cast<std::size_t> (frame)].getWidth() / i.perMetre;
        perMetre = static_cast<float> (juce::jmax (real, juce::jmin (real * mostEnlarged (i, broad), clearPerMetre))); // proporcional aos móveis; só lá no fundo cresce um pouco
        perMetre = juce::jmin (perMetre, widest * i.perMetre / juce::jmax (1.0f, sheet->body[static_cast<std::size_t> (frame)].getWidth()));
        const float k = perMetre / i.perMetre;
        const auto foot = camera.project (base);
        const float wantedHeight = foot.y - camera.project (at).y;
        float s = i.tubeBottom > i.tubeTop ? wantedHeight / k - i.sourceHeight * i.perMetre : 0.0f;
        s = juce::jmax (s, (i.tubeTop - i.tubeBottom) * 0.92f);
        if (std::abs (s - stretch) > 1.0f)
        {
            stretch = s;
            stale = true;
        }
        area = { foot.x - i.anchorX * k, foot.y - (i.anchorY + stretch) * k, static_cast<float> (i.width) * k, (static_cast<float> (i.height) + stretch) * k };
        const auto b = sheet->body[static_cast<std::size_t> (frame)];
        box = { area.getX() + b.getX() * k, area.getY() + b.getY() * k, b.getWidth() * k, (b.getHeight() + stretch) * k };
        ground = foot.y;
    }

    void paint (juce::Graphics& g, const Lighting& light, float pixels, float opacity, float mirror, juce::Colour highlight)
    {
        if (! shown || opacity < 0.02f)
            return;
        const float k = perMetre / sheet->info->perMetre * pixels;
        const std::size_t wantedLevel = k > 0.5f ? 0u : (k > 0.25f ? 1u : 2u);
        const int w = juce::jmax (1, juce::roundToInt (area.getWidth() * pixels)), h = juce::jmax (1, juce::roundToInt (area.getHeight() * pixels));
        if (stale || ! lit.isValid() || wantedLevel != level || ! light.isNear (used))
        {
            level = wantedLevel;
            used = light;
            lit = develop (*sheet, frame, level, stretch, light);
            sized = {};
            stale = false;
        }
        if (! sized.isValid() || sized.getWidth() != w || sized.getHeight() != h)
        {
            sized = lit.rescaled (w, h, juce::Graphics::highResamplingQuality);
            reflection = {};
        }
        const auto put = [&] (const juce::Image& image, float alpha) {
            g.setOpacity (alpha);
            g.drawImageTransformed (image, juce::AffineTransform::scale (area.getWidth() / static_cast<float> (image.getWidth()), area.getHeight() / static_cast<float> (image.getHeight())).translated (area.getX(), area.getY()));
        };
        if (mirror > 0.01f)
            paintReflection (g, opacity * mirror);
        const auto t = static_cast<float> (juce::jlimit (0.0, 1.0, sinceTurn / turnTime));
        if (t < 1.0f && previous.isValid())
            put (previous, opacity);
        else
            previous = {};
        put (sized, opacity * t);
        if (! highlight.isTransparent())
        {
            g.setColour (highlight);
            g.drawImageTransformed (sized, juce::AffineTransform::scale (area.getWidth() / static_cast<float> (w), area.getHeight() / static_cast<float> (h)).translated (area.getX(), area.getY()), true);
        }
    }

private:
    // Piso liso: o objeto de cabeça para baixo, borrado e sumindo depressa.
    void paintReflection (juce::Graphics& g, float alpha)
    {
        constexpr int reduce = 3;
        if (! reflection.isValid())
        {
            reflection = lit.rescaled (juce::jmax (1, sized.getWidth() / reduce), juce::jmax (1, sized.getHeight() / reduce), juce::Graphics::mediumResamplingQuality);
            juce::Image::BitmapData d (reflection, juce::Image::BitmapData::readWrite);
            const float foot = (ground - area.getY()) / area.getHeight() * static_cast<float> (d.height);
            for (int y = 0; y < d.height; ++y)
            {
                const float above = (foot - static_cast<float> (y)) / juce::jmax (1.0f, foot);
                const float keep = above < 0.0f ? 0.0f : juce::jmax (0.0f, 1.0f - above * 1.5f);
                auto* p = reinterpret_cast<juce::PixelARGB*> (d.getLinePointer (y));
                for (int x = 0; x < d.width; ++x)
                {
                    const bool body = p[x].getRed() + p[x].getGreen() + p[x].getBlue() > 0;
                    p[x].multiplyAlpha (body ? keep : 0.0f);
                }
            }
        }
        const float sx = area.getWidth() / static_cast<float> (reflection.getWidth()), sy = area.getHeight() / static_cast<float> (reflection.getHeight());
        g.setOpacity (alpha);
        g.drawImageTransformed (reflection, juce::AffineTransform::scale (sx, -sy).translated (area.getX(), 2.0f * ground - area.getY()));
    }

    static constexpr double turnTime = 0.14;
    std::shared_ptr<const Sheet> sheet;
    juce::Image lit, sized, previous, reflection;
    Lighting used;
    juce::Rectangle<float> area, box;
    std::size_t level = 0;
    int frame = -1;
    float stretch = 0.0f, perMetre = 100.0f, ground = 0.0f;
    double sinceTurn = 1.0;
    bool shown = false, stale = true;
};
} // namespace sala::sprite
