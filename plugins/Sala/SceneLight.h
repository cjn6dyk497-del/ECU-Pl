#pragma once

// Contas de luz por pixel da cena: fundo deslocado com exposição, brilho aditivo e transições.
// Tudo em imagens RGB de software, em laços simples que o compilador vetoriza.

#include <juce_graphics/juce_graphics.h>

#include <cmath>
#include <vector>

namespace sala::light
{
inline juce::Image makeImage (int w, int h)
{
    return { juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), true, juce::SoftwareImageType() };
}

// out(x, y) = back(x + dx, y + dy) * gain, com deslocamento fracionário. gain até 2.
inline void drawShifted (juce::Image& out, const juce::Image& back, double dx, double dy, float gain)
{
    const juce::Image::BitmapData src (back, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData dst (out, juce::Image::BitmapData::writeOnly);
    dx = juce::jlimit (0.0, static_cast<double> (juce::jmax (0, src.width - dst.width - 1)), dx);
    dy = juce::jlimit (0.0, static_cast<double> (juce::jmax (0, src.height - dst.height - 1)), dy);
    const int x0 = static_cast<int> (dx), y0 = static_cast<int> (dy), step = src.pixelStride;
    const double fx = dx - x0, fy = dy - y0, total = 128.0 * juce::jlimit (0.0f, 1.99f, gain);
    const auto weight = [total] (double w) { return static_cast<juce::uint16> (w * total); };
    const auto w01 = weight (fx * (1 - fy)), w10 = weight ((1 - fx) * fy), w11 = weight (fx * fy);
    const auto w00 = static_cast<juce::uint16> (juce::jmax (0, static_cast<int> (total) - w01 - w10 - w11));
    const int bytes = juce::jmin (dst.width, src.width - x0 - 1) * step;
    if (src.pixelStride != dst.pixelStride || bytes <= 0)
        return;
    for (int y = 0; y < juce::jmin (dst.height, src.height - y0 - 1); ++y)
    {
        const auto* a = src.getPixelPointer (x0, y + y0);
        const auto* b = src.getPixelPointer (x0, y + y0 + 1);
        auto* d = dst.getLinePointer (y);
        for (int i = 0; i < bytes; ++i)
        {
            // Cabe em 16 bits: 255 * 254 no máximo.
            const auto upper = static_cast<juce::uint16> (static_cast<juce::uint16> (a[i] * w00) + static_cast<juce::uint16> (a[i + step] * w01));
            const auto lower = static_cast<juce::uint16> (static_cast<juce::uint16> (b[i] * w10) + static_cast<juce::uint16> (b[i + step] * w11));
            const auto v = static_cast<juce::uint16> (static_cast<juce::uint16> (upper + lower) >> 7);
            d[i] = static_cast<juce::uint8> (v > 255 ? 255 : v);
        }
    }
}

// Desfoque de caixa em duas passadas (quase gaussiano).
inline void blur (juce::Image& image, int radius, std::vector<int>& scratch)
{
    juce::Image::BitmapData d (image, juce::Image::BitmapData::readWrite);
    const int step = d.pixelStride;
    const auto run = [&] (juce::uint8* p, int n, int stride) {
        scratch.resize (static_cast<std::size_t> (n));
        int sum = 0;
        for (int i = -radius; i <= radius; ++i)
            sum += p[juce::jlimit (0, n - 1, i) * stride];
        const int norm = 65536 / (2 * radius + 1);
        for (int i = 0; i < n; ++i)
        {
            scratch[static_cast<std::size_t> (i)] = (sum * norm) >> 16;
            sum += p[juce::jmin (n - 1, i + radius + 1) * stride] - p[juce::jmax (0, i - radius) * stride];
        }
        for (int i = 0; i < n; ++i)
            p[i * stride] = static_cast<juce::uint8> (scratch[static_cast<std::size_t> (i)]);
    };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int y = 0; y < d.height; ++y)
            for (int c = 0; c < 3; ++c)
                run (d.getLinePointer (y) + c, d.width, step);
        for (int x = 0; x < d.width; ++x)
            for (int c = 0; c < 3; ++c)
                run (d.getPixelPointer (x, 0) + c, d.height, d.lineStride);
    }
}

// Soma a luz (ampliada, bilinear) ao fundo, sem estourar o que já é claro: out += (255 - out) * glow.
inline void addGlow (juce::Image& out, const juce::Image& glow, float gain, std::vector<juce::uint16>& scratch)
{
    const juce::Image::BitmapData src (glow, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData dst (out, juce::Image::BitmapData::readWrite);
    const int step = dst.pixelStride;
    if (src.pixelStride != step)
        return;
    const auto row = static_cast<std::size_t> (dst.width * step);
    scratch.resize (row * 2 + static_cast<std::size_t> (dst.width) * 2);
    auto* top = scratch.data();
    auto* bottom = top + row;
    auto* at = bottom + row;
    auto* mix = at + dst.width;
    for (int x = 0; x < dst.width; ++x)
    {
        const float s = juce::jlimit (0.0f, static_cast<float> (src.width) - 1.001f, (static_cast<float> (x) + 0.5f) * static_cast<float> (src.width) / static_cast<float> (dst.width) - 0.5f);
        at[x] = static_cast<juce::uint16> (s);
        mix[x] = static_cast<juce::uint16> ((s - std::floor (s)) * 128.0f);
    }
    const auto widen = [&] (int y, juce::uint16* to) {
        const auto* p = src.getLinePointer (y);
        for (int x = 0; x < dst.width; ++x)
        {
            const auto* q = p + at[x] * step;
            const int m = mix[x];
            for (int c = 0; c < step; ++c)
                to[x * step + c] = static_cast<juce::uint16> ((q[c] * (128 - m) + q[c + step] * m) << 1); // 0..65280
        }
    };
    int loaded = -1;
    const int k = juce::roundToInt (juce::jlimit (0.0f, 4.0f, gain) * 8.0f);
    for (int y = 0; y < dst.height; ++y)
    {
        const float s = juce::jlimit (0.0f, static_cast<float> (src.height) - 1.001f, (static_cast<float> (y) + 0.5f) * static_cast<float> (src.height) / static_cast<float> (dst.height) - 0.5f);
        const int y0 = static_cast<int> (s), m = static_cast<int> ((s - static_cast<float> (y0)) * 32.0f);
        if (y0 != loaded)
        {
            if (y0 == loaded + 1 && loaded >= 0)
                std::swap (top, bottom);
            else
                widen (y0, top);
            widen (juce::jmin (y0 + 1, src.height - 1), bottom);
            loaded = y0;
        }
        auto* d = dst.getLinePointer (y);
        const auto kt = static_cast<juce::uint16> (k * (32 - m)), kb = static_cast<juce::uint16> (k * m);
        const int n = dst.width * step;
        for (int i = 0; i < n; ++i)
        {
            const auto a = static_cast<juce::uint16> ((static_cast<juce::uint32> (top[i]) * kt) >> 16), b = static_cast<juce::uint16> ((static_cast<juce::uint32> (bottom[i]) * kb) >> 16);
            const auto sum = static_cast<juce::uint16> (a + b), light = static_cast<juce::uint16> (sum > 255 ? 255 : sum);
            d[i] = static_cast<juce::uint8> (d[i] + ((static_cast<juce::uint16> (255 - d[i]) * light) >> 8));
        }
    }
}

// Troca de cenário: o novo entra empurrando o antigo, cada um numa velocidade. t vai de 0 a 1.
inline void slide (juce::Image& now, const juce::Image& before, float t, int direction, juce::Image& scratch)
{
    if (before.getBounds() != now.getBounds())
        return;
    const int w = now.getWidth();
    const float e = t * t * (3.0f - 2.0f * t);
    const int seam = juce::jlimit (0, w, juce::roundToInt (static_cast<float> (w) * (direction > 0 ? 1.0f - e : e)));
    const int oldShift = juce::roundToInt (static_cast<float> (w) * 0.35f * e), newShift = juce::roundToInt (static_cast<float> (w) * 0.35f * (1.0f - e));
    scratch = now.createCopy();
    const juce::Image::BitmapData a (before, juce::Image::BitmapData::readOnly), b (scratch, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData d (now, juce::Image::BitmapData::writeOnly);
    const int step = d.pixelStride, fade = 256 - static_cast<int> (150.0f * e);
    for (int y = 0; y < d.height; ++y)
    {
        auto* out = d.getLinePointer (y);
        const auto* p = a.getLinePointer (y);
        const auto* q = b.getLinePointer (y);
        const auto dim = [&] (int from, int to, int shift) {
            for (int x = from; x < to; ++x)
                for (int c = 0; c < step; ++c)
                    out[x * step + c] = static_cast<juce::uint8> ((p[juce::jlimit (0, w - 1, x + shift) * step + c] * fade) >> 8);
        };
        const auto fresh = [&] (int from, int to, int shift) {
            for (int x = from; x < to; ++x)
                for (int c = 0; c < step; ++c)
                    out[x * step + c] = q[juce::jlimit (0, w - 1, x + shift) * step + c];
        };
        if (direction > 0)
        {
            dim (0, seam, oldShift);
            fresh (seam, w, -newShift);
        }
        else
        {
            fresh (0, seam, newShift);
            dim (seam, w, -oldShift);
        }
    }
}

inline void dissolve (juce::Image& now, const juce::Image& before, float t)
{
    if (before.getBounds() != now.getBounds())
        return;
    const juce::Image::BitmapData a (before, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData d (now, juce::Image::BitmapData::readWrite);
    const int k = juce::jlimit (0, 256, juce::roundToInt (t * 256.0f)), n = d.width * d.pixelStride;
    for (int y = 0; y < d.height; ++y)
    {
        const auto* p = a.getLinePointer (y);
        auto* out = d.getLinePointer (y);
        for (int i = 0; i < n; ++i)
            out[i] = static_cast<juce::uint8> ((p[i] * (256 - k) + out[i] * k) >> 8);
    }
}
} // namespace sala::light
