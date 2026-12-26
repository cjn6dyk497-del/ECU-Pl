#pragma once

// O ouvinte, de costas. Nada de contorno: cada parte (calça, malha, pele, cabelo, fones) é uma
// forma suave cujo volume sai do desfoque da própria máscara, iluminada pela cor do lugar.

#include <juce_graphics/juce_graphics.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace sala
{
class ListenerSprite
{
public:
    static constexpr float density = 330.0f;                                   // pixels por metro
    static constexpr float left = -0.34f, top = -0.2f, width = 0.68f, height = 1.78f; // metros, a partir da orelha

    // light: cor média da luz do lugar. A imagem só é refeita quando a cor muda de verdade.
    const juce::Image& image (juce::Colour light)
    {
        const auto differs = [] (int a, int b) { return std::abs (a - b) > 6; };
        if (! sprite.isValid() || differs (light.getRed(), last.getRed()) || differs (light.getGreen(), last.getGreen()) || differs (light.getBlue(), last.getBlue()))
        {
            last = light;
            build();
        }
        return sprite;
    }

private:
    struct Part
    {
        juce::Path shape;
        juce::Colour colour;
        float round;   // raio do volume, em metros
        float gloss;   // quanto da luz de contorno aparece
        float folds;   // dobras do tecido
    };

    static juce::Path both (const juce::Path& right)
    {
        auto p = right;
        p.addPath (right, juce::AffineTransform::scale (-1.0f, 1.0f));
        return p;
    }

    static std::vector<Part> parts()
    {
        std::vector<Part> list;
        const auto dark = [] (juce::uint32 c) { return juce::Colour (c); };

        juce::Path shoe;
        shoe.addRoundedRectangle (0.045f, 1.44f, 0.095f, 0.10f, 0.035f);
        list.push_back ({ both (shoe), dark (0xff2a2522), 0.03f, 0.5f, 0.0f });

        juce::Path leg; // calça
        leg.startNewSubPath (0.0f, 0.74f);
        leg.lineTo (0.168f, 0.74f);
        leg.cubicTo (0.186f, 0.90f, 0.170f, 1.04f, 0.156f, 1.16f);
        leg.cubicTo (0.158f, 1.28f, 0.146f, 1.40f, 0.140f, 1.485f);
        leg.lineTo (0.046f, 1.485f);
        leg.cubicTo (0.040f, 1.34f, 0.030f, 1.20f, 0.030f, 1.12f);
        leg.cubicTo (0.022f, 1.02f, 0.008f, 0.94f, 0.0f, 0.90f);
        leg.closeSubPath();
        list.push_back ({ both (leg), dark (0xff343d4c), 0.055f, 0.7f, 0.5f });

        juce::Path hand;
        hand.startNewSubPath (0.232f, 0.68f);
        hand.cubicTo (0.262f, 0.68f, 0.276f, 0.74f, 0.268f, 0.80f);
        hand.cubicTo (0.262f, 0.85f, 0.238f, 0.86f, 0.230f, 0.82f);
        hand.cubicTo (0.222f, 0.77f, 0.220f, 0.72f, 0.232f, 0.68f);
        hand.closeSubPath();
        list.push_back ({ both (hand), dark (0xff9c7258), 0.025f, 0.8f, 0.0f });

        juce::Path neck;
        neck.addRoundedRectangle (-0.058f, 0.05f, 0.116f, 0.16f, 0.03f);
        list.push_back ({ neck, dark (0xff94694f), 0.05f, 0.7f, 0.0f });

        juce::Path arm; // manga, por trás do tronco
        arm.startNewSubPath (0.150f, 0.215f);
        arm.cubicTo (0.215f, 0.215f, 0.252f, 0.262f, 0.258f, 0.340f);
        arm.cubicTo (0.262f, 0.430f, 0.284f, 0.520f, 0.280f, 0.600f);
        arm.cubicTo (0.280f, 0.650f, 0.276f, 0.690f, 0.268f, 0.715f);
        arm.lineTo (0.222f, 0.715f);
        arm.cubicTo (0.212f, 0.620f, 0.192f, 0.500f, 0.180f, 0.420f);
        arm.closeSubPath();
        list.push_back ({ both (arm), dark (0xff4a4a50), 0.040f, 0.9f, 0.8f });

        juce::Path torso; // malha
        torso.startNewSubPath (0.0f, 0.150f);
        torso.cubicTo (0.040f, 0.148f, 0.060f, 0.158f, 0.078f, 0.172f);
        torso.cubicTo (0.120f, 0.196f, 0.196f, 0.198f, 0.216f, 0.262f);
        torso.cubicTo (0.216f, 0.340f, 0.196f, 0.420f, 0.186f, 0.500f);
        torso.cubicTo (0.172f, 0.580f, 0.176f, 0.680f, 0.182f, 0.792f);
        torso.cubicTo (0.120f, 0.812f, 0.050f, 0.816f, 0.0f, 0.816f);
        torso.closeSubPath();
        list.push_back ({ both (torso), dark (0xff505058), 0.085f, 1.0f, 1.0f });

        juce::Path collar;
        collar.addRoundedRectangle (-0.068f, 0.140f, 0.136f, 0.040f, 0.018f);
        list.push_back ({ collar, dark (0xff45454c), 0.015f, 0.8f, 0.0f });

        juce::Path ears;
        ears.addEllipse (-0.098f, -0.035f, 0.196f, 0.062f);
        list.push_back ({ ears, dark (0xff9c7258), 0.015f, 0.6f, 0.0f });

        juce::Path head; // cabelo
        head.startNewSubPath (0.0f, -0.142f);
        head.cubicTo (0.058f, -0.142f, 0.090f, -0.100f, 0.088f, -0.040f);
        head.cubicTo (0.087f, 0.010f, 0.078f, 0.050f, 0.062f, 0.082f);
        head.cubicTo (0.040f, 0.104f, 0.018f, 0.108f, 0.0f, 0.108f);
        head.closeSubPath();
        list.push_back ({ both (head), dark (0xff33261f), 0.055f, 1.1f, 0.0f });

        juce::Path band; // fones
        juce::Path arc;
        arc.addCentredArc (0.0f, -0.018f, 0.104f, 0.138f, 0.0f, -1.5f, 1.5f, true);
        juce::PathStrokeType (0.020f).createStrokedPath (band, arc);
        for (float s : { -1.0f, 1.0f })
            band.addRoundedRectangle (s * 0.106f - 0.021f, -0.052f, 0.042f, 0.098f, 0.019f);
        band.setUsingNonZeroWinding (true);
        list.push_back ({ band, dark (0xff1b1b1e), 0.012f, 1.2f, 0.0f });
        return list;
    }

    static void blur (std::vector<float>& a, int w, int h, int r)
    {
        std::vector<float> line (static_cast<std::size_t> (juce::jmax (w, h)));
        const auto run = [&] (std::size_t start, int n, int stride) {
            const auto at = [&] (int i) -> float& { return a[start + static_cast<std::size_t> (juce::jlimit (0, n - 1, i)) * static_cast<std::size_t> (stride)]; };
            float sum = 0.0f;
            for (int i = -r; i <= r; ++i)
                sum += at (i);
            for (int i = 0; i < n; ++i)
            {
                line[static_cast<std::size_t> (i)] = sum / static_cast<float> (2 * r + 1);
                sum += at (i + r + 1) - at (i - r);
            }
            for (int i = 0; i < n; ++i)
                at (i) = line[static_cast<std::size_t> (i)];
        };
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int y = 0; y < h; ++y)
                run (static_cast<std::size_t> (y * w), w, 1);
            for (int x = 0; x < w; ++x)
                run (static_cast<std::size_t> (x), h, w);
        }
    }

    void build()
    {
        const int w = juce::roundToInt (width * density), h = juce::roundToInt (height * density);
        sprite = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        const auto place = juce::AffineTransform::translation (-left, -top).scaled (density);
        const float lr = last.getFloatRed(), lg = last.getFloatGreen(), lb = last.getFloatBlue();
        for (const auto& part : parts())
        {
            juce::Image mask (juce::Image::SingleChannel, w, h, true, juce::SoftwareImageType());
            {
                juce::Graphics g (mask);
                g.setColour (juce::Colours::white);
                g.fillPath (part.shape, place);
            }
            const juce::Image::BitmapData m (mask, juce::Image::BitmapData::readOnly);
            juce::Image layer (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            juce::Image::BitmapData out (layer, juce::Image::BitmapData::writeOnly);
            std::vector<float> soft (static_cast<std::size_t> (w * h));
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    soft[static_cast<std::size_t> (y * w + x)] = static_cast<float> (*m.getPixelPointer (x, y)) / 255.0f;
            const int r = juce::jmax (2, juce::roundToInt (part.round * density * 0.5f));
            blur (soft, w, h, r);
            const float slope = static_cast<float> (r) * 2.2f;
            for (int y = 1; y < h - 1; ++y)
                for (int x = 1; x < w - 1; ++x)
                {
                    const int a = *m.getPixelPointer (x, y);
                    if (a == 0)
                        continue;
                    const auto i = static_cast<std::size_t> (y * w + x);
                    float nx = (soft[i - 1] - soft[i + 1]) * 0.5f * slope;
                    float ny = (soft[i - static_cast<std::size_t> (w)] - soft[i + static_cast<std::size_t> (w)]) * 0.5f * slope;
                    const float mx = static_cast<float> (x) / density + left, my = static_cast<float> (y) / density + top;
                    // Dobras largas do tecido mexem de leve na normal.
                    ny += part.folds * 0.10f * std::sin (my * 38.0f + std::sin (mx * 17.0f) * 2.4f) * std::sin (mx * 23.0f + my * 9.0f);
                    nx += part.folds * 0.08f * std::sin (mx * 44.0f + my * 21.0f);
                    const float flat = juce::jmin (1.0f, nx * nx + ny * ny), nz = std::sqrt (1.0f - flat);
                    // Luz de cima e da sala; só um fio de brilho nos ombros e no cabelo, sem contorno.
                    const float above = juce::jmax (0.0f, -ny), rim = 0.16f * std::pow (1.0f - nz, 3.0f) * part.gloss * juce::jmax (0.0f, -ny);
                    const float fade = 1.0f - 0.35f * juce::jlimit (0.0f, 1.0f, my / 1.5f);
                    const float diffuse = (0.14f + 0.22f * nz + 0.42f * above) * fade;
                    const float grain = 1.0f + 0.05f * (static_cast<float> ((x * 73 + y * 151 + (x * y) % 97) % 17) / 16.0f - 0.5f);
                    const auto shade = [&] (float albedo, float light) {
                        return juce::jlimit (0.0f, 1.0f, albedo * diffuse * (0.35f + 1.5f * light) * grain + rim * light * 0.75f);
                    };
                    reinterpret_cast<juce::PixelARGB*> (out.getPixelPointer (x, y))->set (
                        juce::Colour::fromFloatRGBA (shade (part.colour.getFloatRed(), lr), shade (part.colour.getFloatGreen(), lg),
                                                     shade (part.colour.getFloatBlue(), lb), static_cast<float> (a) / 255.0f).getPixelARGB());
                }
            juce::Graphics g (sprite);
            g.drawImageAt (layer, 0, 0);
        }
    }

    juce::Image sprite;
    juce::Colour last;
};
} // namespace sala
