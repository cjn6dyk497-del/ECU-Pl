#pragma once

// Imagens do Rig 2: cor em JPEG e recorte em PNG, juntos na memória na primeira vez que aparecem.

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

#include "SceneInfo.h"

#if RIG2_PHOTOS
namespace Rig2Photos // gerado pelo juce_add_binary_data
{
extern const char* getNamedResource (const char* resourceNameUTF8, int& dataSizeInBytes);
}
#endif

namespace rig2::art
{
inline constexpr std::array<const char*, 5> headKeys { "original", "american", "british", "modern", "boutique" };
inline constexpr std::array<const char*, 5> cabKeys { "classic", "modern", "open", "tweed", "tens" };
inline constexpr std::array<const char*, 4> micKeys { "dynamic", "ribbon", "condenser", "tube" };
inline constexpr std::array<const char*, 5> filmKeys { "saia", "creme", "torneado", "ponteiro", "copo" };
constexpr int filmFrames = 128, filmColumns = 16;
constexpr float filmRadii = 3.2f; // lado do quadro, em raios do knob

class Store
{
public:
    // Só a cor, ou a cor com o recorte (<name>_a).
    const juce::Image& photo (const juce::String& name) { return get (name, false); }
    const juce::Image& cutout (const juce::String& name) { return get (name, true); }

    // Solta da memória as imagens dos outros lugares.
    void keepOnlyPlace (const juce::String& key)
    {
        for (auto it = images.begin(); it != images.end();)
        {
            bool other = false;
            for (const auto& s : scenes)
                other = other || (key != s.key && (it->first == s.key || it->first.startsWith (juce::String (s.key) + "_")));
            it = other ? images.erase (it) : std::next (it);
        }
    }

private:
    static juce::Image read (const juce::String& resource)
    {
#if RIG2_PHOTOS
        int size = 0;
        if (const auto* data = Rig2Photos::getNamedResource (resource.toRawUTF8(), size); data != nullptr && size > 0)
            return juce::ImageFileFormat::loadFrom (data, static_cast<std::size_t> (size));
#endif
        juce::ignoreUnused (resource);
        return {};
    }

    const juce::Image& get (const juce::String& name, bool cut)
    {
        auto it = images.find (name);
        if (it != images.end())
            return it->second;
        auto colour = read (name + "_jpg");
        if (cut && colour.isValid())
            colour = join (colour, read (name + "_a_png"));
        return images.emplace (name, colour).first->second;
    }

    static juce::Image join (const juce::Image& colour, const juce::Image& shape)
    {
        const int w = colour.getWidth(), h = colour.getHeight();
        if (! shape.isValid() || shape.getWidth() != w || shape.getHeight() != h)
            return colour;
        const auto rgb = colour.convertedToFormat (juce::Image::RGB), mask = shape.convertedToFormat (juce::Image::RGB);
        juce::Image out (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
        const juce::Image::BitmapData from (rgb, juce::Image::BitmapData::readOnly), cut (mask, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData to (out, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto* c = reinterpret_cast<const juce::PixelRGB*> (from.getPixelPointer (x, y));
                const auto a = reinterpret_cast<const juce::PixelRGB*> (cut.getPixelPointer (x, y))->getGreen();
                juce::PixelARGB p (a, c->getRed(), c->getGreen(), c->getBlue());
                p.premultiply();
                *reinterpret_cast<juce::PixelARGB*> (to.getPixelPointer (x, y)) = p;
            }
        return out;
    }

    std::map<juce::String, juce::Image> images;
};

inline juce::Rectangle<float> rect (const Box& b) { return { b.x, b.y, b.w, b.h }; }

// Desenha um knob da tira de quadros; r = raio na tela.
inline void drawKnob (juce::Graphics& g, Store& store, int style, juce::Point<float> centre, float r, float value)
{
    const auto& film = store.cutout ("film_" + juce::String (filmKeys[static_cast<std::size_t> (style)]));
    if (! film.isValid())
    {
        g.setColour (juce::Colours::black);
        g.fillEllipse (juce::Rectangle<float> (2 * r, 2 * r).withCentre (centre));
        return;
    }
    const int side = film.getWidth() / filmColumns, frame = juce::jlimit (0, filmFrames - 1, juce::roundToInt (value * (filmFrames - 1)));
    const auto to = juce::Rectangle<float> (filmRadii * r, filmRadii * r).withCentre (centre);
    juce::Graphics::ScopedSaveState saved (g);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    const auto cell = film.getClippedImage ({ (frame % filmColumns) * side, (frame / filmColumns) * side, side, side });
    g.drawImage (cell, to);
    if (juce::String (filmKeys[static_cast<std::size_t> (style)]) == "copo") // a marca de fábrica é pequena: um risco claro mostra o valor de longe
    {
        const float angle = juce::degreesToRadians (270.0f * (static_cast<float> (frame) / (filmFrames - 1) - 0.5f));
        const auto at = [&] (float d) { return centre.getPointOnCircumference (d * r, angle); };
        g.setColour (juce::Colour (0xfff4ead2));
        g.drawLine ({ at (0.56f), at (0.94f) }, juce::jmax (1.6f, 0.085f * r));
    }
}

struct Vec
{
    float x = 0, y = 0, z = 0;
    Vec operator- (const Vec& o) const { return { x - o.x, y - o.y, z - o.z }; }
    float operator* (const Vec& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec cross (const Vec& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
    Vec unit() const
    {
        const float n = std::sqrt (*this * *this);
        return { x / n, y / n, z / n };
    }
};

// A câmera das cenas: ponto do equipamento (metros) para pontos da janela, e quantos pontos vale um metro ali.
struct Projection
{
    explicit Projection (const Camera& c, float height)
    {
        eye = { c.eye[0], c.eye[1], c.eye[2] };
        forward = (Vec { c.target[0], c.target[1], c.target[2] } - eye).unit();
        right = forward.cross ({ 0, 0, 1 }).unit();
        up = right.cross (forward);
        focal = 1280.0f * c.lens / 36.0f;
        middle = { 640.0f, height * 0.5f };
    }
    juce::Point<float> operator() (float x, float y, float z, float* pointsPerMetre = nullptr) const
    {
        const auto d = Vec { x, y, z } - eye;
        const float depth = juce::jmax (0.1f, d * forward), k = focal / depth;
        if (pointsPerMetre != nullptr)
            *pointsPerMetre = k;
        return { middle.x + k * (d * right), middle.y - k * (d * up) };
    }
    Vec eye, forward, right, up;
    float focal = 1.0f;
    juce::Point<float> middle;
};
} // namespace rig2::art
