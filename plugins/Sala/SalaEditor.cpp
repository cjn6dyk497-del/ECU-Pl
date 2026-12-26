#include "SalaEditor.h"

#include "PlanView.h"
#include "ResponseView.h"
#include "RoomView.h"
#include "SalaPresets.h"

#include <map>

using namespace skin;

namespace
{
constexpr int W = SalaEditor::logicalWidth;
constexpr int H = SalaEditor::logicalHeight;
constexpr int headerH = 54;
constexpr int drawerW = 376;
constexpr int stripH = 88;
constexpr int heroW = 892;
constexpr int planSize = 200;

const juce::Colour tweedCream { 0xffefe4cc };
const juce::Colour tweedInk { 0xff2a1c15 };
const juce::Colour burgundy { 0xff7a1f2b };
const juce::Colour gold { 0xffd8c38a };
const juce::Identifier drawerProperty { "drawer" }; // aberta até alguém fechar
const juce::Identifier planProperty { "plan" };
const juce::Identifier sourceProperty { "source" }; // chave do objeto; vazio = o do cenário
const juce::Identifier hintsProperty { "hintsSeen" };

// Lembra, por usuário, que as dicas já foram vistas. O projeto também guarda, em hintsProperty.
juce::PropertiesFile::Options userOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Sala";
    o.filenameSuffix = ".settings";
    o.folderName = "GuitarPlugins";
    o.osxLibrarySubFolder = "Application Support";
    return o;
}

void drawSwatch (juce::Graphics& g, juce::Rectangle<float> r, int material)
{
    const auto c = sala::materialColour (material);
    g.setGradientFill (juce::ColourGradient (c.brighter (0.25f), r.getTopLeft(), c.darker (0.4f), r.getBottomRight(), false));
    g.fillRoundedRectangle (r, 5.0f);
    // Um traço da textura de cada família: placas, tábuas ou pano.
    juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    const bool blocks = material == sala::brick || material == sala::tile, strips = material == sala::wood || material == sala::curtain || material == sala::foam;
    if (blocks)
        for (int row = 0; row < 3; ++row)
        {
            const float h = r.getHeight() / 3.0f, y = r.getY() + h * static_cast<float> (row);
            g.fillRect (r.getX(), y, r.getWidth(), 1.2f);
            for (int k = 0; k < 3; ++k)
                g.fillRect (r.getX() + r.getWidth() * (static_cast<float> (k) + (material == sala::brick && row % 2 == 1 ? 0.5f : 0.0f)) / 2.0f, y, 1.2f, h);
        }
    else if (strips)
        for (int k = 1; k < 5; ++k)
            g.fillRect (r.getX() + r.getWidth() * static_cast<float> (k) / 5.0f, r.getY(), 1.4f, r.getHeight());
    else if (material == sala::glass)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawLine (r.getX() + 4.0f, r.getBottom() - 4.0f, r.getRight() - 4.0f, r.getY() + 4.0f, 2.0f);
    }
}

juce::String volumeText (double v)
{
    return (v < 99.95 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + juce::String::fromUTF8 (" m\xc2\xb3");
}

const char* tooltipFor (const juce::String& id)
{
    static const std::map<juce::String, const char*> tips {
        { "width", "Room width, left to right" },
        { "length", "Room length, front to back" },
        { "height", "Ceiling height" },
        { "walls", "What the walls are made of: hard materials ring longer" },
        { "floor", "What the floor is made of" },
        { "ceiling", "What the ceiling is made of" },
        { "openair", "No walls and no ceiling: the sound leaves and comes back later as an echo from the hills" },
        { "decay", "Stretches or shortens the natural reverb time. In open air: how many echoes come back" },
        { "damping", "How fast the highs die away (50 % = natural)" },
        { "diffusion", "Low: separate echoes. High: a smooth tail" },
        { "predelay", "Silence between the direct sound and the room" },
        { "early", "Level of the first reflections" },
        { "late", "Level of the reverb tail. In open air: level of the echoes" },
        { "motion", "Slow movement inside the tail" },
        { "freeze", "Holds the current tail forever" },
        { "delayon", "Turns the delay on" },
        { "delaysync", "Locks the delay to the song tempo" },
        { "delaytime", "Time between repeats when Sync is Free" },
        { "feedback", "How many times the echo repeats" },
        { "delaytone", "Brightness of the repeats" },
        { "pingpong", "Repeats alternate between left and right" },
        { "delaylevel", "Level of the repeats" },
        { "delaytoroom", "How much of the delay is played into the room" },
        { "lowcut", "Removes lows from the effect only" },
        { "highcut", "Removes highs from the effect only" },
        { "stereo", "Stereo width of the effect" },
        { "mix", "Balance between the dry sound and the effect" },
        { "output", "Final level" },
        { "bypass", "Passes the dry sound through" },
    };
    const auto it = tips.find (id);
    return it == tips.end() ? "" : it->second;
}

//==============================================================================
// Controles que ficam sobre a cena: vidro escuro, arco na cor do cenário e acabamento do layout.
class HeroLook final : public juce::LookAndFeel_V4
{
public:
    int skinIndex = 0;
    juce::Colour accent { juce::Colours::white };

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos, float start, float end, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, angle = start + pos * (end - start);
        const auto c = b.getCentre();
        const auto bright = accent.interpolatedWith (juce::Colours::white, 0.15f);
        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - 2.5f, r - 2.5f, 0.0f, start, end, true);
        value.addCentredArc (c.x, c.y, r - 2.5f, r - 2.5f, 0.0f, start, angle, true);
        const juce::PathStrokeType round (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.strokePath (track, round);
        g.setColour (bright.withAlpha (0.28f));
        g.strokePath (value, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (bright);
        g.strokePath (value, round);

        // Tampa conforme o layout.
        const float cap = r - 10.0f;
        const auto disc = juce::Rectangle<float> (2 * cap, 2 * cap).withCentre (c);
        const auto body = skinIndex == oficina ? juce::Colour (0xffeee5d0) : (skinIndex == estudio ? juce::Colour (0xff26282b) : burgundy);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (disc.translated (0.0f, 3.0f).expanded (1.0f));
        g.setGradientFill (juce::ColourGradient (body.brighter (s.isMouseOverOrDragging() ? 0.55f : 0.3f), disc.getX(), disc.getY(), body.darker (0.45f), disc.getRight(), disc.getBottom(), false));
        g.fillEllipse (disc);
        g.setColour (skinIndex == estudio ? juce::Colour (0xffb9b6ae) : (skinIndex == tweed ? gold : juce::Colour (0xff8b8068)));
        g.drawEllipse (disc.reduced (0.8f), 1.5f);
        g.setColour (skinIndex == oficina ? juce::Colour (0xff2a221c) : juce::Colours::white);
        const auto tip = [&] (float k) { return juce::Point<float> (c.x + cap * k * std::sin (angle), c.y - cap * k * std::cos (angle)); };
        g.drawLine ({ tip (0.35f), tip (0.86f) }, 3.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool filled = b.getToggleState() || b.getProperties().getWithDefault ("filled", false);
        const float corner = skinIndex == estudio ? 5.0f : (skinIndex == oficina ? 9.0f : r.getHeight() * 0.5f);
        g.setColour (filled ? accent.brighter (over ? 0.3f : 0.0f) : juce::Colours::black.withAlpha (over ? 0.6f : 0.42f));
        g.fillRoundedRectangle (down ? r.reduced (1.0f) : r, corner);
        g.setColour (filled ? juce::Colours::white.withAlpha (0.5f) : accent.withAlpha (over ? 1.0f : 0.65f));
        g.drawRoundedRectangle (r, corner, 1.3f);
    }

    juce::Font getTextButtonFont (juce::TextButton& b, int h) override
    {
        return smallCaps (juce::jmin (static_cast<float> (b.getProperties().getWithDefault ("size", 14.0f)), static_cast<float> (h) * 0.6f), 0.12f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool filled = b.getToggleState() || b.getProperties().getWithDefault ("filled", false);
        g.setColour (filled ? inkFor (accent) : juce::Colours::white);
        g.setFont (getTextButtonFont (b, b.getHeight()));
        g.drawFittedText (upper (b.getButtonText()), b.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1, 0.8f);
    }
};

// Amostra de material: mostra o que está em uso e abre a lista.
class MaterialButton final : public juce::Button
{
public:
    explicit MaterialButton (const juce::String& surface) : juce::Button (surface)
    {
        setTitle (surface);
        setTooltip ("Click to choose what the " + surface.toLowerCase() + (surface == "Walls" ? " are" : " is") + " made of");
    }
    int material = 0;
    bool sky = false; // teto ao ar livre
    juce::Colour accent { juce::Colours::white };

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (over ? 0.55f : 0.30f));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (over ? accent : juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (r, 9.0f, over ? 1.6f : 1.0f);
        const auto swatch = juce::Rectangle<float> (28.0f, 34.0f).withCentre ({ r.getX() + 19.0f, r.getCentreY() }).reduced (down ? 1.5f : 0.0f);
        if (sky)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c5f9e), 0.0f, swatch.getY(), juce::Colour (0xffbfe0f2), 0.0f, swatch.getBottom(), false));
            g.fillRoundedRectangle (swatch, 5.0f);
        }
        else
            drawSwatch (g, swatch, material);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawRoundedRectangle (swatch, 5.0f, 1.0f);
        const auto words = r.withTrimmedLeft (38.0f).withTrimmedRight (2.0f).withSizeKeepingCentre (r.getWidth() - 40.0f, 34.0f);
        g.setColour (juce::Colours::white.withAlpha (0.78f));
        g.setFont (smallCaps (10.0f, 0.06f));
        g.drawText (upper (getName()), words.withHeight (16.0f), juce::Justification::centredLeft, false);
        juce::Path arrow;
        const float ax = swatch.getRight() - 6.5f, ay = swatch.getBottom() - 6.5f; // no canto da amostra
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRoundedRectangle (swatch.getRight() - 12.5f, swatch.getBottom() - 12.0f, 12.0f, 11.5f, 3.0f);
        arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.5f);
        g.setColour (accent);
        g.fillPath (arrow);
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (sans(), 12.5f, juce::Font::bold)));
        g.drawFittedText (sky ? "Open air" : sala::materialName (material), words.withTrimmedTop (16.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
};

void drawObject (juce::Graphics& g, juce::Rectangle<float> r, const juce::Image& image)
{
    if (image.isValid())
        g.drawImage (image, r, juce::RectanglePlacement::centred);
}

// O que soa na sala: mostra o objeto em uso e abre a lista.
class SourceButton final : public juce::Button
{
public:
    SourceButton() : juce::Button ("Source")
    {
        setTitle ("Source");
        setTooltip ("Click to choose what plays in the room (the look only, the sound does not change)");
    }
    juce::String text;
    juce::Image image;
    juce::Colour accent { juce::Colours::white };

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::black.withAlpha (over ? 0.55f : 0.30f));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (over ? accent : juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (r, 9.0f, over ? 1.6f : 1.0f);
        const auto picture = juce::Rectangle<float> (36.0f, 40.0f).withCentre ({ r.getX() + 23.0f, r.getCentreY() }).reduced (down ? 1.5f : 0.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9b4aa), picture.getX(), picture.getY(), juce::Colour (0xff6f6b64), picture.getX(), picture.getBottom(), false));
        g.fillRoundedRectangle (picture, 5.0f);
        g.setOpacity (1.0f);
        drawObject (g, picture.reduced (2.0f), image);
        const auto words = r.withTrimmedLeft (46.0f).withTrimmedRight (4.0f).withSizeKeepingCentre (r.getWidth() - 50.0f, 34.0f);
        g.setColour (juce::Colours::white.withAlpha (0.78f));
        g.setFont (smallCaps (10.0f, 0.04f));
        g.drawText ("SOURCE", words.withHeight (16.0f), juce::Justification::centredLeft, false);
        juce::Path arrow;
        const float ax = r.getRight() - 8.0f, ay = r.getCentreY() + 9.0f;
        arrow.addTriangle (ax - 3.5f, ay - 2.0f, ax + 3.5f, ay - 2.0f, ax, ay + 2.5f);
        g.setColour (accent);
        g.fillPath (arrow);
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (juce::FontOptions (sans(), 13.0f, juce::Font::bold)));
        g.drawFittedText (text, words.withTrimmedTop (16.0f).withTrimmedRight (11.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }
};

// Linha da lista de fontes, com o objeto.
class SourceItem final : public juce::PopupMenu::CustomComponent
{
public:
    SourceItem (juce::String t, juce::Image i, bool now) : juce::PopupMenu::CustomComponent (true), text (std::move (t)), image (std::move (i)), current (now) {}

    void getIdealSize (int& w, int& h) override
    {
        w = 220;
        h = 46;
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        if (isItemHighlighted())
        {
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (r);
        }
        const juce::Rectangle<float> picture (10.0f, 3.0f, 46.0f, 40.0f);
        g.setColour (juce::Colour (0xffa09b92));
        g.fillRoundedRectangle (picture, 5.0f);
        g.setOpacity (1.0f);
        drawObject (g, picture.reduced (2.0f), image);
        g.setColour (findColour (juce::PopupMenu::textColourId));
        g.setFont (juce::Font (juce::FontOptions (sans(), 15.0f, current ? juce::Font::bold : juce::Font::plain)));
        g.drawText (text, r.withTrimmedLeft (68.0f), juce::Justification::centredLeft);
        if (current)
            g.fillEllipse (r.getRight() - 20.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
    }

private:
    const juce::String text;
    const juce::Image image;
    const bool current;
};

// Linha da lista de materiais, com a amostra.
class MaterialItem final : public juce::PopupMenu::CustomComponent
{
public:
    MaterialItem (int m, bool now) : juce::PopupMenu::CustomComponent (true), material (m), current (now) {}

    void getIdealSize (int& w, int& h) override
    {
        w = 190;
        h = 36;
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        if (isItemHighlighted())
        {
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (r);
        }
        drawSwatch (g, { 10.0f, 5.0f, 38.0f, 26.0f }, material);
        g.setColour (findColour (juce::PopupMenu::textColourId));
        g.setFont (juce::Font (juce::FontOptions (sans(), 15.0f, current ? juce::Font::bold : juce::Font::plain)));
        g.drawText (sala::materialName (material), r.withTrimmedLeft (60.0f), juce::Justification::centredLeft);
        if (current)
            g.fillEllipse (r.getRight() - 20.0f, r.getCentreY() - 4.0f, 8.0f, 8.0f);
    }

private:
    const int material;
    const bool current;
};

// Seta grande na borda, para passar de cenário.
class SideArrow final : public juce::Button
{
public:
    explicit SideArrow (int d) : juce::Button (d < 0 ? "Previous place" : "Next place"), direction (d)
    {
        setTitle (getName());
        setTooltip (getName());
    }
    juce::Colour accent { juce::Colours::white };

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (over ? 0.55f : 0.30f));
        g.fillRoundedRectangle (r, 12.0f);
        if (over)
        {
            g.setColour (accent.withAlpha (0.9f));
            g.drawRoundedRectangle (r, 12.0f, 1.5f);
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.14f));
            g.drawRoundedRectangle (r, 12.0f, 1.0f);
        }
        const auto c = r.getCentre();
        const float s = static_cast<float> (direction) * (down ? 11.0f : 9.0f);
        juce::Path p;
        p.startNewSubPath (c.x - s, c.y - 25.0f);
        p.lineTo (c.x + s, c.y);
        p.lineTo (c.x - s, c.y + 25.0f);
        const juce::PathStrokeType stroke (5.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (p, stroke, juce::AffineTransform::translation (1.5f, 2.5f));
        g.setColour (over ? accent.interpolatedWith (juce::Colours::white, 0.3f) : juce::Colours::white.withAlpha (0.92f));
        g.strokePath (p, stroke);
    }

private:
    const int direction;
};

// Botão do preset: parece a caixa de Layout, mas abre um menu por categoria.
class PresetButton final : public juce::Button
{
public:
    PresetButton() : juce::Button ("Preset") {}
    int skinIndex = 0;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& p = palette (skinIndex);
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float corner = skinIndex == tweed ? r.getHeight() * 0.5f : 3.0f;
        g.setColour (juce::Colours::black.withAlpha (over ? 0.6f : 0.4f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (p.accent.withAlpha (over ? 0.95f : 0.55f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        juce::Path arrow;
        const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (p.accent);
        g.fillPath (arrow);
        g.setFont (smallCaps (13.0f, 0.03f));
        g.drawFittedText (getButtonText(), getLocalBounds().withTrimmedLeft (12).withTrimmedRight (26), juce::Justification::centred, 1, 0.8f);
    }
};

//==============================================================================
// Miniaturas de todos os cenários, que chegam aos poucos.
class ArenaStrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ArenaStrip()
    {
        setTitle ("Places");
        setTooltip ("Click a place to go there. Drag or scroll to see them all");
    }

    std::function<void (int)> onPick;

    void setCurrent (int index)
    {
        current = index;
        target = centred (index);
        if (! shown)
            scroll = target;
        shown = true;
        repaint();
    }

    void tick (double seconds)
    {
        const auto& list = sala::allArenas();
        for (std::size_t i = received; i < list.size() && painter->thumbnail (list[i]).isValid(); ++i)
        {
            received = i + 1;
            repaint();
        }
        // Uma por vez, só quando a pintura está livre.
        if (received < list.size() && ! painter->isBusy())
        {
            const auto* preset = sala::findPreset (list[received].preset);
            painter->requestThumbnail (list[received], preset != nullptr ? sala::paramsOf (*preset) : sala::Params());
        }
        if (std::abs (target - scroll) < 0.5)
            return;
        scroll += (target - scroll) * (1.0 - std::exp (-seconds * 9.0));
        repaint();
    }

    void resized() override
    {
        target = centred (current);
        scroll = juce::jlimit (0.0, limit(), scroll);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& list = sala::allArenas();
        for (int i = 0; i < static_cast<int> (list.size()); ++i)
        {
            const auto& a = list[static_cast<std::size_t> (i)];
            auto r = cell (i);
            if (r.getRight() < 0.0f || r.getX() > static_cast<float> (getWidth()))
                continue;
            const bool now = i == current;
            r = now ? r.expanded (3.0f, 4.0f) : r;
            juce::Path shape;
            shape.addRoundedRectangle (r, 6.0f);
            {
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (shape);
                if (const auto image = painter->thumbnail (a); image.isValid())
                    g.drawImage (image, r);
                else
                    g.fillAll (juce::Colour (0xff15151a));
                if (! now)
                    g.fillAll (juce::Colours::black.withAlpha (i == hover ? 0.08f : 0.38f));
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, r.getBottom() - 30.0f, juce::Colours::black.withAlpha (0.85f), 0.0f, r.getBottom(), false));
                g.fillRect (r.withTop (r.getBottom() - 30.0f));
            }
            g.setColour (now ? juce::Colour (a.accent) : juce::Colours::white.withAlpha (i == hover ? 0.7f : 0.22f));
            g.strokePath (shape, juce::PathStrokeType (now ? 2.6f : 1.0f));
            g.setColour (juce::Colours::white.withAlpha (now || i == hover ? 1.0f : 0.8f));
            g.setFont (smallCaps (10.0f, 0.03f));
            g.drawFittedText (a.name, r.withTop (r.getBottom() - 18.0f).reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent&) override { scrollAtDown = scroll; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (std::abs (e.getDistanceFromDragStartX()) < 5)
            return;
        scroll = target = juce::jlimit (0.0, limit(), scrollAtDown - e.getDistanceFromDragStartX());
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int i = at (e.position);
        if (e.mouseWasClicked() && i >= 0 && onPick != nullptr)
            onPick (i);
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        const float d = std::abs (wheel.deltaX) > std::abs (wheel.deltaY) ? wheel.deltaX : wheel.deltaY;
        target = juce::jlimit (0.0, limit(), target - d * 420.0);
    }

private:
    static constexpr double cellW = 122.0, gap = 9.0, margin = 24.0;

    double contentW() const { return 2 * margin + static_cast<double> (sala::allArenas().size()) * (cellW + gap) - gap; }
    double limit() const { return juce::jmax (0.0, contentW() - getWidth()); }
    double centred (int i) const { return juce::jlimit (0.0, limit(), margin + i * (cellW + gap) + cellW * 0.5 - getWidth() * 0.5); }
    juce::Rectangle<float> cell (int i) const
    {
        return { static_cast<float> (margin + i * (cellW + gap) - scroll), 7.0f, static_cast<float> (cellW), 69.0f };
    }
    int at (juce::Point<float> p) const
    {
        for (int i = 0; i < static_cast<int> (sala::allArenas().size()); ++i)
            if (cell (i).contains (p))
                return i;
        return -1;
    }
    void setHover (int i)
    {
        if (i == hover)
            return;
        hover = i;
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    juce::SharedResourcePointer<sala::ArenaPainter> painter;
    std::size_t received = 0;
    int current = 0, hover = -1;
    double scroll = 0.0, target = 0.0, scrollAtDown = 0.0;
    bool shown = false;
};

void drawSpeckles (juce::Graphics& g, juce::Rectangle<float> r, int seed, float size)
{
    juce::Random rnd (seed * 7919 + 13);
    const int count = static_cast<int> (r.getWidth() * r.getHeight() / 140.0f);
    for (int i = 0; i < count; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * (r.getWidth() - size), y = r.getY() + rnd.nextFloat() * (r.getHeight() - size);
        const float s = size * (0.3f + 0.7f * rnd.nextFloat());
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.035f + rnd.nextFloat() * 0.03f));
        g.fillEllipse (x, y, s, s * 0.8f);
    }
}

void drawTweed (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (r.toNearestInt());
    g.fillAll (juce::Colour (0xffcfb27a));
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 5.0f)
    {
        g.setColour (juce::Colour (0x33704a1e));
        g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.6f);
        g.setColour (juce::Colour (0x18ffffff));
        g.drawLine (x + 2.5f, r.getBottom(), x + 2.5f + r.getHeight(), r.getY(), 1.0f);
    }
}

void drawBrushed (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom)
{
    g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
    g.fillRect (r);
    juce::Random rnd (5);
    for (float y = r.getY(); y < r.getBottom(); y += 1.5f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.012f + rnd.nextFloat() * 0.018f));
        g.drawHorizontalLine (static_cast<int> (y), r.getX(), r.getRight());
    }
}
} // namespace

//==============================================================================
class SalaEditor::Content final : public juce::Component
{
public:
    explicit Content (SalaProcessor& p) : processor (p), room (p.state), plan (p.state, room.sound())
    {
        setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (room);
        addAndMakeVisible (strip);
        addAndMakeVisible (hero);
        addAndMakeVisible (leftArrow);
        addAndMakeVisible (rightArrow);
        addAndMakeVisible (hints);
        hints.owner = this;
        hints.painter = &Content::paintHints;
        hints.setTitle ("Hints");
        hints.setInterceptsMouseClicks (false, false); // o primeiro clique vale e também as fecha
        addMouseListener (this, true);
        addChildComponent (plan);
        addChildComponent (drawer);
        addAndMakeVisible (header);
        for (auto* c : { &hero, &header, &drawer })
        {
            c->owner = this;
            c->setBufferedToImage (true); // a cena redesenha sem parar por baixo
        }
        strip.setBufferedToImage (true);
        leftArrow.setBufferedToImage (true);
        rightArrow.setBufferedToImage (true);
        drawer.setOpaque (true);

        buildHero();
        buildDrawer();
        buildHeader();

        strip.onPick = [this] (int i) {
            if (i != arenaIndex)
                goTo (i, i > arenaIndex ? 1 : -1);
        };
        leftArrow.onClick = [this] { step (-1); };
        rightArrow.onClick = [this] { step (1); };

        lastOnsets = processor.telemetry().onsets.load();
        setSize (W, H);
        room.onSurface = [this] (int surface, juce::Point<int> at) {
            chooseMaterial (surface, room.localAreaToGlobal (juce::Rectangle<int> (at.x, at.y, 1, 1)));
        };
        room.onSource = [this] (juce::Point<int> at) { chooseSource (room.localAreaToGlobal (juce::Rectangle<int> (at.x, at.y, 1, 1))); };
        plan.setVisible (processor.state.state.getProperty (planProperty, true));
        planButton.setToggleState (plan.isVisible(), juce::dontSendNotification);
        juce::PropertiesFile user (userOptions());
        hints.setVisible (! user.getBoolValue ("hintsSeen") && ! static_cast<bool> (processor.state.state.getProperty (hintsProperty, false)));
        drawerOpen = processor.state.state.getProperty (drawerProperty, true);
        controlsButton.setToggleState (drawerOpen, juce::dontSendNotification);
        drawerPosition = drawerOpen ? 1.0 : 0.0;
        applySkin();
        poll (0.0);
    }

    ~Content() override
    {
        hero.setLookAndFeel (nullptr);
        setLookAndFeel (nullptr);
    }

    void poll (double seconds)
    {
        if (loadSkin (processor.state) != skinIndex)
            applySkin();

        // Só refaz a conta da sala quando algum valor muda.
        const auto p = processor.params();
        const auto name = processor.state.state.getProperty (presets::nameProperty).toString();
        const int place = sala::currentArena (processor.state);
        std::array<float, SalaDef::numParams + 1> now {};
        for (std::size_t i = 0; i < SalaDef::numParams; ++i)
            now[i] = processor.state.getRawParameterValue (SalaDef::specs()[i].id)->load();
        now.back() = static_cast<float> (p.bpm);
        if (now != snapshot || name != presetName || place != arenaIndex)
        {
            snapshot = now;
            presetName = name;
            sceneChanged (p, place);
        const auto* hint = sala::skyHint (sala::allArenas()[static_cast<std::size_t> (place)], p);
            materials[2].setTooltip (hint != nullptr ? hint : "Click to choose what the ceiling is made of");
        }

        refreshSource();
        const bool open = processor.state.state.getProperty (drawerProperty, true);
        if (open != drawerOpen)
        {
            drawerOpen = open;
            controlsButton.setToggleState (open, juce::dontSendNotification);
        }
        const double goal = drawerOpen ? 1.0 : 0.0;
        if (std::abs (goal - drawerPosition) > 1.0e-6)
        {
            const double move = seconds / 0.26;
            drawerPosition = drawerOpen ? juce::jmin (1.0, drawerPosition + move) : juce::jmax (0.0, drawerPosition - move);
            layoutScene();
        }

        const auto& t = processor.telemetry();
        const unsigned onsets = t.onsets.load();
        sinceOnset += seconds;
        if (onsets != lastOnsets && sinceOnset > 0.28)
        {
            const float db = juce::Decibels::gainToDecibels (t.onsetLevel.load(), -80.0f);
            room.ping (juce::jmap (juce::jlimit (-46.0f, -8.0f, db), -46.0f, -8.0f, 0.4f, 1.0f));
            sinceOnset = 0.0;
        }
        lastOnsets = onsets;
        if (greeting > 0.0 && (greeting -= seconds) <= 0.0)
            room.ping (0.9f); // mostra como o lugar responde
        // Mexeu na sala: um pulso mostra a consequência, no máximo um a cada meio segundo.
        sinceEcho += seconds;
        if (echoWanted && sinceEcho >= 0.5)
        {
            echoWanted = false;
            sinceEcho = 0.0;
            room.ping (0.8f);
        }

        const bool off = bypass.getToggleState();
        room.setBypassed (off);
        room.tick (seconds, off ? 0.0f : t.late.load());
        if (drawer.isVisible())
            response.setPlayheads (room.sound().playheads (scene));
        if (plan.isVisible() && room.isAnimating())
            plan.repaint();
        strip.tick (seconds);

        // Subida instantânea, queda suave.
        const auto fall = static_cast<float> (std::exp (-seconds * 4.5));
        const float in = juce::jmax (processor.takeInputPeak(), inLevel * fall), out = juce::jmax (processor.takeOutputPeak(), outLevel * fall);
        if (juce::jmax (in, out, juce::jmax (inLevel, outLevel)) > 5.0e-4f)
            header.repaint (meterArea);
        inLevel = in;
        outLevel = out;
    }

    void resized() override { layoutScene(); }

    // Qualquer clique fecha as dicas; elas não voltam sozinhas.
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! hints.isVisible() || e.eventComponent == &helpButton)
            return;
        hints.setVisible (false);
        processor.state.state.setProperty (hintsProperty, true, nullptr);
        juce::PropertiesFile user (userOptions());
        user.setValue ("hintsSeen", true);
        user.saveIfNeeded();
    }

private:
    struct Knob
    {
        juce::String id;
        int tab = 0;
        juce::Slider slider;
        juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::String id;
        int tab = 0;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    struct Toggle final : juce::TextButton
    {
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    // Partes da janela que o Content desenha.
    struct Part : juce::Component
    {
        Content* owner = nullptr;
        void (Content::*painter) (juce::Graphics&) = nullptr;
        void paint (juce::Graphics& g) override { (owner->*painter) (g); }
    };

    enum Tab { roomTab = 0, reverbTab, delayTab, outputTab, numTabs };

    //==============================================================================
    void styleKnob (juce::Component& parent, Knob& k, const juce::String& label)
    {
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        k.name.setText (upper (label), juce::dontSendNotification);
        for (auto* l : { &k.name, &k.value })
        {
            l->setJustificationType (juce::Justification::centred);
            l->setBorderSize ({ 0, 0, 0, 0 });
            l->setMinimumHorizontalScale (0.8f);
            parent.addAndMakeVisible (*l);
        }
        k.name.setInterceptsMouseClicks (false, false);
        k.name.setFont (smallCaps (11.0f, 0.07f));
        k.value.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 12.0f, juce::Font::plain)));
        parent.addAndMakeVisible (k.slider);
    }

    Knob& addKnob (juce::Component& parent, std::vector<std::unique_ptr<Knob>>& list, int onTab, const char* id)
    {
        auto k = std::make_unique<Knob>();
        k->id = id;
        k->tab = onTab;
        const auto spec = std::find_if (SalaDef::specs().begin(), SalaDef::specs().end(), [&] (const ParamSpec& s) { return k->id == s.id; });
        styleKnob (parent, *k, utf8 (spec->label));
        k->slider.setTitle (utf8 (spec->name));
        k->slider.setTooltip (tooltipFor (k->id));
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, id, k->slider);
        k->value.setEditable (false, true); // duplo clique para digitar
        k->value.onTextChange = [this, raw = k.get()] {
            raw->slider.setValue (raw->slider.getValueFromText (raw->value.getText()));
            refreshValues();
        };
        list.push_back (std::move (k));
        return *list.back();
    }

    void setupToggle (juce::Component& parent, Toggle& b, const char* id, const juce::String& text)
    {
        b.setButtonText (text);
        b.setTitle (processor.state.getParameter (id)->getName (64));
        b.setClickingTogglesState (true);
        b.getProperties().set ("kind", "pill");
        b.setTooltip (tooltipFor (id));
        b.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, id, b);
        parent.addAndMakeVisible (b);
    }

    //==============================================================================
    void buildHero()
    {
        hero.painter = &Content::paintHero;
        hero.setLookAndFeel (&heroLook);
        addKnob (hero, heroKnobs, 0, "mix");
        addKnob (hero, heroKnobs, 0, "decay");
        setupSizeKnob();
        for (std::size_t i = 0; i < materials.size(); ++i)
        {
            materials[i].onClick = [this, i] { chooseMaterial (static_cast<int> (i), materials[i].getScreenBounds()); };
            hero.addAndMakeVisible (materials[i]);
        }
        source.onClick = [this] { chooseSource (source.getScreenBounds()); };
        hero.addAndMakeVisible (source);
        setupToggle (hero, heroDelay, "delayon", "Delay");
        ping.setTooltip ("Sends a pulse of light through the room, without sound");
        ping.getProperties().set ("filled", true);
        ping.getProperties().set ("size", 16.0f);
        ping.onClick = [this] { room.ping(); };
        hero.addAndMakeVisible (ping);
    }

    // O objeto que soa: o que a pessoa escolheu ou, em Auto, o do cenário.
    int chosenSource() const { return sala::sprite::findSource (processor.state.state.getProperty (sourceProperty).toString()); }
    int arenaSource() const { return juce::jmax (0, sala::sprite::findSource (sala::allArenas()[static_cast<std::size_t> (sala::currentArena (processor.state))].source)); }

    void refreshSource()
    {
        const int chosen = chosenSource(), now = chosen >= 0 ? chosen : arenaSource();
        const auto& item = sala::sprite::sources[static_cast<std::size_t> (now)];
        room.setSource (item.key);
        if (now != sourceShown)
        {
            sourceShown = now;
            source.text = item.name;
            source.image = {};
            source.repaint();
        }
        if (! source.image.isValid())
        {
            source.image = painter->objectThumbnail (item.key);
            if (source.image.isValid())
                source.repaint();
            else if (! askedObjects && room.isReady()) // depois do primeiro fundo, uma a uma
            {
                askedObjects = true;
                for (const auto& s : sala::sprite::sources)
                    painter->requestObjectThumbnail (s.key);
            }
        }
    }

    void chooseSource (juce::Rectangle<int> screenArea)
    {
        const int chosen = chosenSource();
        const auto& place = sala::sprite::sources[static_cast<std::size_t> (arenaSource())];
        juce::PopupMenu menu;
        menu.setLookAndFeel (&lookAndFeel);
        menu.addSectionHeader ("Source");
        const juce::String automatic = "Auto (" + juce::String (place.name) + ")";
        menu.addCustomItem (100, std::make_unique<SourceItem> (automatic, painter->objectThumbnail (place.key), chosen < 0), nullptr, automatic);
        for (std::size_t i = 0; i < sala::sprite::sources.size(); ++i)
        {
            const auto& item = sala::sprite::sources[i];
            menu.addCustomItem (static_cast<int> (i) + 1, std::make_unique<SourceItem> (item.name, painter->objectThumbnail (item.key), chosen == static_cast<int> (i)), nullptr, item.name);
        }
        juce::Component::SafePointer<Content> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (screenArea), [safe] (int result) {
            if (safe == nullptr || result <= 0)
                return;
            const juce::String key = result == 100 ? "" : sala::sprite::sources[static_cast<std::size_t> (result - 1)].key;
            safe->processor.state.state.setProperty (sourceProperty, key, nullptr);
        });
    }

    static constexpr int openAirItem = 100;

    // Lista de materiais de uma superfície (0 = paredes, 1 = piso, 2 = teto).
    void chooseMaterial (int surface, juce::Rectangle<int> screenArea)
    {
        static const char* ids[] { "walls", "floor", "ceiling" };
        auto* param = processor.state.getParameter (ids[surface]);
        const int now = juce::roundToInt (param->convertFrom0to1 (param->getValue()));
        juce::PopupMenu menu;
        menu.setLookAndFeel (&lookAndFeel);
        menu.addSectionHeader (param->getName (64));
        // Sem teto é uma escolha de teto como as outras.
        auto* sky = surface == 2 ? processor.state.getParameter ("openair") : nullptr;
        const bool open = sky != nullptr && sky->getValue() > 0.5f;
        if (sky != nullptr)
        {
            menu.addItem (openAirItem, "Open air (no ceiling, no walls)", true, open);
            menu.addSeparator();
        }
        for (int m = 0; m < sala::numMaterials; ++m)
            menu.addCustomItem (m + 1, std::make_unique<MaterialItem> (m, m == now && ! open), nullptr, sala::materialName (m));
        room.setSelected (surface);
        juce::Component::SafePointer<Content> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (screenArea), [safe, param, sky] (int result) {
            if (safe == nullptr)
                return;
            safe->room.setSelected (-1);
            if (result <= 0)
                return;
            if (sky != nullptr)
            {
                sky->beginChangeGesture();
                sky->setValueNotifyingHost (result == openAirItem ? 1.0f : 0.0f);
                sky->endChangeGesture();
            }
            if (result == openAirItem)
                return;
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (result - 1)));
            param->endChangeGesture();
        });
    }

    // Size não é parâmetro: escala as três dimensões juntas, mantendo a proporção.
    void setupSizeKnob()
    {
        styleKnob (hero, size, "Size");
        size.slider.setTitle ("Room Size");
        size.slider.setTooltip ("Scales width, length and height together");
        juce::NormalisableRange<double> range (8.0, 48000.0);
        range.setSkewForCentre (std::sqrt (8.0 * 48000.0));
        size.slider.setNormalisableRange (range);
        static const char* ids[] { "width", "length", "height" };
        for (std::size_t i = 0; i < 3; ++i)
            dimensions[i] = std::make_unique<juce::ParameterAttachment> (*processor.state.getParameter (ids[i]), [] (float) {});
        size.slider.onDragStart = [this] {
            sizing = true;
            sizeBase = processor.params();
            for (auto& d : dimensions)
                d->beginGesture();
        };
        size.slider.onDragEnd = [this] {
            for (auto& d : dimensions)
                d->endGesture();
            sizing = false;
        };
        size.slider.onValueChange = [this] {
            const auto base = sizing ? sizeBase : processor.params();
            const double dims[] { base.width, base.length, base.height }, top[] { 40.0, 60.0, 20.0 };
            double k = std::cbrt (size.slider.getValue() / (dims[0] * dims[1] * dims[2]));
            for (std::size_t i = 0; i < 3; ++i)
                k = juce::jmin (k, top[i] / dims[i]);
            for (std::size_t i = 0; i < 3; ++i)
                k = juce::jmax (k, 2.0 / dims[i]);
            for (std::size_t i = 0; i < 3; ++i)
            {
                const auto v = static_cast<float> (juce::jlimit (2.0, top[i], dims[i] * k));
                if (sizing)
                    dimensions[i]->setValueAsPartOfGesture (v);
                else
                    dimensions[i]->setValueAsCompleteGesture (v);
            }
        };
    }

    void buildDrawer()
    {
        drawer.painter = &Content::paintDrawer;
        drawer.setTitle ("Controls panel");
        static const char* names[numTabs] { "Room", "Reverb", "Delay", "Output" };
        for (int i = 0; i < numTabs; ++i)
        {
            auto& b = tabs[static_cast<std::size_t> (i)];
            b.setButtonText (names[i]);
            b.setTitle (juce::String (names[i]) + " tab");
            b.getProperties().set ("kind", "pill");
            b.onClick = [this, i] { showTab (i); };
            drawer.addAndMakeVisible (b);
        }
        for (auto* id : { "width", "length", "height" })
            addKnob (drawer, knobs, roomTab, id);
        for (auto* id : { "decay", "damping", "diffusion", "predelay", "early", "late", "motion" })
            addKnob (drawer, knobs, reverbTab, id);
        for (auto* id : { "delaytime", "feedback", "delaytone", "delaylevel", "delaytoroom" })
            addKnob (drawer, knobs, delayTab, id);
        for (auto* id : { "lowcut", "highcut", "stereo", "mix", "output" })
            addKnob (drawer, knobs, outputTab, id);
        for (auto* id : { "walls", "floor", "ceiling", "delaysync" })
        {
            auto c = std::make_unique<Choice>();
            c->id = id;
            c->tab = c->id == "delaysync" ? delayTab : roomTab;
            auto* param = processor.state.getParameter (id);
            c->box.addItemList (param->getAllValueStrings(), 1);
            c->box.setTitle (param->getName (64));
            c->box.setTooltip (tooltipFor (id));
            c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.state, id, c->box);
            drawer.addAndMakeVisible (c->box);
            choices.push_back (std::move (c));
        }
        setupToggle (drawer, freeze, "freeze", "Freeze the tail");
        setupToggle (drawer, openAir, "openair", "Open air");
        setupToggle (drawer, delayOn, "delayon", "Delay on");
        setupToggle (drawer, pingPong, "pingpong", "Ping-pong");
        drawer.addAndMakeVisible (response);
        drawer.addAndMakeVisible (bands);
    }

    void buildHeader()
    {
        header.painter = &Content::paintHeader;
        setupToggle (header, bypass, "bypass", "Bypass");
        bypass.getProperties().set ("kind", "chip");
        for (auto* b : { &previousPreset, &nextPreset })
        {
            b->getProperties().set ("kind", "arrow");
            header.addAndMakeVisible (*b);
        }
        previousPreset.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9"));
        nextPreset.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xba"));
        previousPreset.setTitle ("Previous preset");
        nextPreset.setTitle ("Next preset");
        previousPreset.setTooltip ("Previous preset");
        nextPreset.setTooltip ("Next preset");
        previousPreset.onClick = [this] { stepPreset (-1); };
        nextPreset.onClick = [this] { stepPreset (1); };
        presetButton.setTooltip ("Choose a preset. An asterisk means it was changed");
        presetButton.onClick = [this] { showPresetMenu(); };
        header.addAndMakeVisible (presetButton);

        for (int s = 0; s < numSkins; ++s)
            layoutBox.addItem (utf8 (skinName (s)), s + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.setTooltip ("Look of the window");
        layoutBox.onChange = [this] {
            storeSkin (processor.state, layoutBox.getSelectedId() - 1);
            applySkin();
        };
        header.addAndMakeVisible (layoutBox);

        planButton.getProperties().set ("kind", "chip");
        planButton.setClickingTogglesState (true);
        planButton.setTooltip ("Map from above, to place speaker and listener precisely");
        planButton.onClick = [this] {
            plan.setVisible (planButton.getToggleState());
            processor.state.state.setProperty (planProperty, plan.isVisible(), nullptr);
            layoutScene();
        };
        header.addAndMakeVisible (planButton);
        helpButton.getProperties().set ("kind", "arrow");
        helpButton.setTitle ("Help");
        helpButton.setTooltip ("Shows the three hints again");
        helpButton.onClick = [this] { hints.setVisible (! hints.isVisible()); };
        header.addAndMakeVisible (helpButton);
        controlsButton.getProperties().set ("kind", "pill");
        controlsButton.setClickingTogglesState (true);
        controlsButton.setTooltip ("Opens the side panel with every control");
        controlsButton.onClick = [this] { processor.state.state.setProperty (drawerProperty, controlsButton.getToggleState(), nullptr); };
        header.addAndMakeVisible (controlsButton);
    }

    void showTab (int t)
    {
        tab = t;
        for (int i = 0; i < numTabs; ++i)
            tabs[static_cast<std::size_t> (i)].setToggleState (i == t, juce::dontSendNotification);
        for (auto& k : knobs)
            for (juce::Component* c : { static_cast<juce::Component*> (&k->slider), static_cast<juce::Component*> (&k->name), static_cast<juce::Component*> (&k->value) })
                c->setVisible (k->tab == t);
        for (auto& c : choices)
            c->box.setVisible (c->tab == t);
        freeze.setVisible (t == reverbTab);
        openAir.setVisible (t == reverbTab);
        delayOn.setVisible (t == delayTab);
        pingPong.setVisible (t == delayTab);
        layoutDrawer();
        drawer.repaint();
    }

    Choice& choice (const juce::String& id)
    {
        for (auto& c : choices)
            if (c->id == id)
                return *c;
        jassertfalse;
        return *choices.front();
    }

    //==============================================================================
    void sceneChanged (const sala::Params& p, int place)
    {
        scene.update (p);
        const auto& list = sala::allArenas();
        const auto& arena = list[static_cast<std::size_t> (place)];
        const bool arrived = place != arenaIndex;
        const auto shape = [] (const sala::Params& q) {
            return std::array<float, 11> { q.width, q.length, q.height, q.sourceX, q.sourceY, q.listenerX, q.listenerY,
                                           static_cast<float> (q.walls), static_cast<float> (q.floor), static_cast<float> (q.ceiling), q.openAir ? 1.0f : 0.0f };
        };
        echoWanted = ! arrived && (echoWanted || shape (p) != lastShape);
        lastShape = shape (p);
        const std::array<int, 3> made { p.walls, p.floor, p.ceiling };
        for (std::size_t i = 0; i < made.size(); ++i)
        {
            materials[i].material = made[i];
            materials[i].sky = i == 2 && p.openAir;
            materials[i].repaint();
        }
        const int direction = arenaIndex < 0 ? 0 : (arrivalDirection != 0 ? arrivalDirection : (place > arenaIndex ? 1 : -1));
        arenaIndex = place;
        arrivalDirection = 0;
        room.show (scene, arena, place, static_cast<int> (list.size()), direction);
        response.setScene (scene);
        bands.setScene (scene);
        plan.setScene (scene, juce::Colour (arena.accent));
        if (arrived)
        {
            strip.setCurrent (place);
            heroLook.accent = leftArrow.accent = rightArrow.accent = juce::Colour (arena.accent);
            for (auto& m : materials)
                m.accent = source.accent = juce::Colour (arena.accent);
            hero.repaint();
            leftArrow.repaint();
            rightArrow.repaint();
            greeting = 0.75;
        }
        if (! sizing)
            size.slider.setValue (scene.volume(), juce::dontSendNotification);
        refreshValues();

        const auto* preset = currentPreset();
        presetButton.setButtonText ((preset != nullptr ? utf8 (preset->name) : presetName) + (preset != nullptr && isModified (*preset) ? " *" : ""));
        if (tab == roomTab)
            drawer.repaint();
    }

    void refreshValues()
    {
        for (auto* list : { &knobs, &heroKnobs })
            for (auto& k : *list)
            {
                auto text = k->slider.getTextFromValue (k->slider.getValue());
                const bool level = k->id == "early" || k->id == "late" || k->id == "delaylevel";
                if (level && k->slider.getValue() <= -35.95)
                    text = "Off";
                if (k->id == "delaytime")
                {
                    const bool synced = scene.p.delaySync != 0;
                    if (synced)
                        text = juce::String (juce::roundToInt (SalaDef::delaySeconds (scene.p) * 1000.0)) + " ms";
                    k->slider.setAlpha (synced ? 0.45f : 1.0f);
                }
                if (! k->value.isBeingEdited())
                    k->value.setText (text, juce::dontSendNotification);
            }
        size.value.setText (volumeText (scene.volume()), juce::dontSendNotification);
    }

    //==============================================================================
    const FactoryPreset* currentPreset() const
    {
        return presetName.isEmpty() ? &sala::factoryPresets().front() : sala::findPreset (presetName);
    }

    bool isModified (const FactoryPreset& preset) const
    {
        for (const auto& s : SalaDef::specs())
        {
            auto* param = processor.state.getParameter (s.id);
            float wanted = param->getDefaultValue();
            for (const auto& [key, value] : preset.values)
                if (juce::String (key) == s.id)
                    wanted = param->convertTo0to1 (value);
            if (std::abs (param->getValue() - wanted) > 1.0e-3f)
                return true;
        }
        return false;
    }

    void loadPreset (const FactoryPreset& preset, const juce::String& arenaKey)
    {
        presets::apply (processor.state, preset);
        processor.state.state.setProperty (sala::arenaProperty, arenaKey, nullptr);
        poll (0.0);
        greeting = 0.75;
    }

    // Vai para um cenário: entra com o preset dele.
    void goTo (int index, int direction)
    {
        const auto& arena = sala::allArenas()[static_cast<std::size_t> (index)];
        arrivalDirection = direction;
        if (const auto* preset = sala::findPreset (arena.preset))
            loadPreset (*preset, arena.key);
    }

    void step (int direction)
    {
        const int count = static_cast<int> (sala::allArenas().size());
        goTo ((arenaIndex + direction + count) % count, direction);
    }

    void stepPreset (int direction)
    {
        const auto& list = sala::factoryPresets();
        const auto* now = currentPreset();
        const int count = static_cast<int> (list.size());
        const int index = now == nullptr ? 0 : static_cast<int> (now - list.data());
        const auto& next = list[static_cast<std::size_t> ((index + direction + count) % count)];
        arrivalDirection = direction;
        loadPreset (next, sala::arenaKeyFor (next.name));
    }

    void showPresetMenu()
    {
        const auto& list = sala::factoryPresets();
        const auto* now = currentPreset();
        juce::PopupMenu menu;
        menu.setLookAndFeel (&lookAndFeel);
        for (std::size_t i = 0; i < list.size();)
        {
            const juce::String category (list[i].category);
            juce::PopupMenu sub;
            bool holdsCurrent = false;
            for (; i < list.size() && category == list[i].category; ++i)
            {
                holdsCurrent = holdsCurrent || &list[i] == now;
                sub.addItem (static_cast<int> (i) + 1, utf8 (list[i].name), true, &list[i] == now);
            }
            menu.addSubMenu (category, sub, true, nullptr, holdsCurrent);
        }
        juce::Component::SafePointer<Content> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withMinimumWidth (presetButton.getWidth()),
                            [safe] (int result) {
                                if (safe == nullptr || result <= 0)
                                    return;
                                const auto& preset = sala::factoryPresets()[static_cast<std::size_t> (result - 1)];
                                safe->loadPreset (preset, sala::arenaKeyFor (preset.name));
                            });
    }

    //==============================================================================
    void applySkin()
    {
        skinIndex = loadSkin (processor.state);
        const auto& p = palette (skinIndex);
        lookAndFeel.setSkin (skinIndex);
        lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, p.header.darker (0.2f));
        lookAndFeel.setColour (juce::TooltipWindow::textColourId, p.text);
        lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, p.accent.withAlpha (0.6f));
        heroLook.skinIndex = skinIndex;
        presetButton.skinIndex = skinIndex;
        room.setSkin (skinIndex);
        response.setSkin (skinIndex);
        bands.setSkin (skinIndex);
        layoutBox.setSelectedId (skinIndex + 1, juce::dontSendNotification);
        styleLayoutBox (layoutBox, skinIndex);
        layoutBox.setColour (juce::ComboBox::backgroundColourId, juce::Colours::black.withAlpha (0.4f));

        const auto ink = drawerInk();
        for (auto& k : knobs)
        {
            k->name.setColour (juce::Label::textColourId, ink);
            k->value.setColour (juce::Label::textColourId, skinIndex == tweed ? ink.withAlpha (0.8f) : p.accent);
            k->value.setColour (juce::Label::textWhenEditingColourId, ink);
            k->value.setColour (juce::Label::outlineWhenEditingColourId, ink.withAlpha (0.5f));
            k->slider.setColour (juce::Slider::rotarySliderOutlineColourId, ink);
        }
        std::vector<Knob*> onGlass { &size };
        for (auto& k : heroKnobs)
            onGlass.push_back (k.get());
        for (auto* k : onGlass)
        {
            k->name.setJustificationType (juce::Justification::centredLeft);
            k->value.setJustificationType (juce::Justification::centredLeft);
            k->name.setFont (smallCaps (10.0f, 0.06f));
            k->value.setFont (juce::Font (juce::FontOptions (sans(), 14.0f, juce::Font::bold)));
            k->name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.78f));
            for (int id : { juce::Label::textColourId, juce::Label::textWhenEditingColourId })
                k->value.setColour (id, juce::Colours::white);
        }
        for (auto& c : choices)
        {
            c->box.setColour (juce::ComboBox::backgroundColourId, skinIndex == tweed ? juce::Colours::black.withAlpha (0.07f) : juce::Colours::black.withAlpha (0.35f));
            c->box.setColour (juce::ComboBox::outlineColourId, ink.withAlpha (0.35f));
            c->box.setColour (juce::ComboBox::textColourId, ink);
            c->box.setColour (juce::ComboBox::arrowColourId, ink);
        }
        const auto pill = [] (juce::TextButton& b, juce::Colour off, juce::Colour offText, juce::Colour on, juce::Colour onText) {
            b.setColour (juce::TextButton::buttonColourId, off);
            b.setColour (juce::TextButton::textColourOffId, offText);
            b.setColour (juce::TextButton::buttonOnColourId, on);
            b.setColour (juce::TextButton::textColourOnId, onText);
        };
        const auto on = skinIndex == tweed ? burgundy : p.accent;
        std::vector<juce::TextButton*> pills { &freeze, &delayOn, &pingPong };
        for (auto& b : tabs)
            pills.push_back (&b);
        for (auto* b : pills)
            pill (*b, juce::Colours::black.withAlpha (skinIndex == tweed ? 0.10f : 0.35f), ink.withAlpha (0.85f), on, inkFor (on));
        pill (controlsButton, p.accent.withAlpha (0.92f), inkFor (p.accent), juce::Colours::white, juce::Colour (0xff1c1712));

        showTab (tab);
        layoutScene();
        for (juce::Component* c : { static_cast<juce::Component*> (&hero), static_cast<juce::Component*> (&header), static_cast<juce::Component*> (&drawer) })
            c->repaint();
    }

    juce::Colour drawerInk() const { return skinIndex == tweed ? tweedInk : palette (skinIndex).text; }

    //==============================================================================
    void layoutScene()
    {
        const double t = drawerPosition * drawerPosition * (3.0 - 2.0 * drawerPosition);
        const int edge = W - juce::roundToInt (drawerW * t);
        room.setBounds (0, 0, W, H);
        room.setCovered (W - edge);
        room.setEditing (drawerOpen, drawerW);
        header.setBounds (0, 0, W, headerH);
        drawer.setBounds (edge, headerH, drawerW, H - headerH);
        drawer.setVisible (drawerPosition > 0.0);
        strip.setBounds (0, H - stripH, edge, stripH);
        hero.setBounds ((edge - heroW) / 2, H - stripH - 78, heroW, 74);
        leftArrow.setBounds (12, 330, 58, 120);
        rightArrow.setBounds (edge - 70, 330, 58, 120);
        plan.setBounds (edge - planSize - 12, headerH + 12, planSize, planSize);
        room.setCornerWidth (plan.isVisible() ? planSize : 0);
        hints.setBounds (0, 0, edge, H);
        layoutHeader();
        layoutHero();
        layoutDrawer();
        repaint();
    }

    void layoutHeader()
    {
        const int y = (headerH - 28) / 2;
        previousPreset.setBounds (258, y + 2, 24, 24);
        presetButton.setBounds (288, y, 236, 28);
        nextPreset.setBounds (530, y + 2, 24, 24);
        bypass.setBounds (572, y, 88, 28);
        meterArea = { 676, 5, 150, headerH - 10 };
        layoutBox.setBounds (842, y, 118, 28);
        helpButton.setBounds (972, y + 1, 26, 26);
        planButton.setBounds (1010, y, 72, 28);
        controlsButton.setBounds (1096, y - 2, 162, 32);
    }

    void layoutHero()
    {
        // Barra baixa: nome e valor ao lado do botão, para não tapar o ouvinte.
        auto r = hero.getLocalBounds().reduced (12, 8);
        const auto cell = [&] (std::size_t i, Knob& k, int w) {
            auto c = r.removeFromLeft (w).withSizeKeepingCentre (w, 48);
            r.removeFromLeft (6);
            heroCells[i] = c;
            c.removeFromLeft (3);
            k.slider.setBounds (c.removeFromLeft (46).withSizeKeepingCentre (46, 46));
            c.removeFromLeft (4);
            c = c.withSizeKeepingCentre (c.getWidth(), 34);
            k.name.setBounds (c.removeFromTop (16));
            k.value.setBounds (c);
        };
        cell (0, *heroKnobs[0], 92);
        cell (1, size, 118);
        cell (2, *heroKnobs[1], 100);
        source.setBounds (r.removeFromLeft (100).withSizeKeepingCentre (100, 48));
        r.removeFromLeft (6);
        ping.setBounds (r.removeFromRight (72).withSizeKeepingCentre (72, 48));
        r.removeFromRight (6);
        heroDelay.setBounds (r.removeFromRight (62).withSizeKeepingCentre (62, 36));
        r.removeFromRight (6);
        const int w = (r.getWidth() - 12) / 3;
        for (auto& m : materials)
        {
            m.setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w, 48));
            r.removeFromLeft (6);
        }
    }

    void placeKnob (Knob& k, juce::Rectangle<int> cell, int maxKnob)
    {
        const int d = juce::jmin (maxKnob, cell.getWidth() - 4, cell.getHeight() - 36);
        auto r = cell.withSizeKeepingCentre (cell.getWidth(), d + 36);
        k.slider.setBounds (r.removeFromTop (d).withSizeKeepingCentre (d, d));
        r.removeFromTop (3);
        k.name.setBounds (r.removeFromTop (16));
        k.value.setBounds (r.removeFromTop (16));
    }

    void layoutKnobs (int forTab, juce::Rectangle<int> r, int columns, int rowH)
    {
        std::vector<Knob*> mine;
        for (auto& k : knobs)
            if (k->tab == forTab)
                mine.push_back (k.get());
        const int cellW = r.getWidth() / columns;
        for (std::size_t i = 0; i < mine.size();)
        {
            const int n = juce::jmin (columns, static_cast<int> (mine.size() - i));
            auto row = r.removeFromTop (rowH).withSizeKeepingCentre (cellW * n, rowH);
            for (int c = 0; c < n; ++c)
                placeKnob (*mine[i++], row.removeFromLeft (cellW), 78);
        }
    }

    juce::Rectangle<int> drawerInside() const { return drawer.getLocalBounds().withTrimmedLeft (24).withTrimmedRight (20).withTrimmedTop (16).withTrimmedBottom (16); }

    void layoutDrawer()
    {
        auto r = drawerInside();
        auto top = r.removeFromTop (34);
        const int w = (top.getWidth() - 3 * 6) / numTabs;
        for (auto& b : tabs)
        {
            b.setBounds (top.removeFromLeft (w));
            top.removeFromLeft (6);
        }
        bands.setBounds (r.removeFromBottom (124));
        r.removeFromBottom (12);
        response.setBounds (r.removeFromBottom (170));
        r.removeFromBottom (14);
        r.removeFromTop (14);
        if (tab == roomTab)
        {
            factsArea = r.removeFromTop (104);
            r.removeFromTop (8);
            layoutKnobs (roomTab, r.removeFromTop (132), 3, 132);
            r.removeFromTop (8);
            const int rowH = r.getHeight() / 3;
            for (auto* id : { "walls", "floor", "ceiling" })
            {
                auto row = r.removeFromTop (rowH).withSizeKeepingCentre (r.getWidth(), 30);
                row.removeFromLeft (128);
                choice (id).box.setBounds (row);
            }
        }
        else if (tab == reverbTab)
        {
            auto row = r.removeFromBottom (34);
            freeze.setBounds (row.removeFromLeft (row.getWidth() / 2 - 5));
            row.removeFromLeft (10);
            openAir.setBounds (row);
            layoutKnobs (reverbTab, r, 3, r.getHeight() / 3);
        }
        else if (tab == delayTab)
        {
            auto row = r.removeFromTop (34);
            delayOn.setBounds (row.removeFromLeft (row.getWidth() / 2 - 5));
            row.removeFromLeft (10);
            pingPong.setBounds (row);
            r.removeFromTop (12);
            row = r.removeFromTop (32);
            row.removeFromLeft (128);
            choice ("delaysync").box.setBounds (row);
            r.removeFromTop (12);
            layoutKnobs (delayTab, r, 3, juce::jmin (150, r.getHeight() / 2));
        }
        else
        {
            r.removeFromTop (20);
            layoutKnobs (outputTab, r, 3, juce::jmin (156, r.getHeight() / 2));
        }
    }

    //==============================================================================
    void paintHero (juce::Graphics& g)
    {
        const auto r = hero.getLocalBounds().toFloat().reduced (1.0f);
        const float corner = skinIndex == estudio ? 8.0f : (skinIndex == tweed ? 34.0f : 14.0f);
        const auto tint = skinIndex == estudio ? juce::Colour (0xff15181c) : (skinIndex == tweed ? juce::Colour (0xff24140f) : juce::Colour (0xff17120e));
        g.setGradientFill (juce::ColourGradient (tint.brighter (0.25f).withAlpha (0.44f), 0.0f, 0.0f, tint.withAlpha (0.66f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        const auto edge = skinIndex == estudio ? juce::Colour (0xffb9b6ae) : gold;
        g.setColour (edge.withAlpha (0.4f));
        g.drawRoundedRectangle (r.reduced (3.5f), corner - 3.0f, 1.0f);
        for (const auto& cell : heroCells) // cada botão com seu valor, no mesmo molde das amostras
        {
            const auto c = cell.toFloat().reduced (1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.30f));
            g.fillRoundedRectangle (c, 9.0f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawRoundedRectangle (c, 9.0f, 1.0f);
        }
    }

    // Três balões curtos sobre a cena: mover, mudar a sala, ouvir com os olhos.
    void paintHints (juce::Graphics& g)
    {
        const auto free = hints.getLocalBounds().toFloat().withTrimmedTop (226.0f).withTrimmedBottom (12.0f).reduced (84.0f, 0.0f);
        const auto accent = heroLook.accent;
        const auto balloon = [&] (int number, const juce::String& title, const juce::String& text, juce::Rectangle<float> box, juce::Point<float> tip) {
            juce::Path p;
            p.addRoundedRectangle (box, 11.0f);
            const float x = juce::jlimit (box.getX() + 22.0f, box.getRight() - 22.0f, tip.x);
            const float base = tip.y > box.getCentreY() ? box.getBottom() - 1.0f : box.getY() + 1.0f;
            if (tip.x < box.getX() - 2.0f) // de lado
                p.addTriangle (box.getX() + 1.0f, tip.y - 9.0f, box.getX() + 1.0f, tip.y + 9.0f, tip.x, tip.y);
            else
                p.addTriangle (x - 10.0f, base, x + 10.0f, base, tip.x, tip.y);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillPath (p, juce::AffineTransform::translation (2.0f, 4.0f));
            g.setColour (juce::Colour (0xfffaf6ec));
            g.fillPath (p);
            const auto disc = juce::Rectangle<float> (28.0f, 28.0f).withCentre ({ box.getX() + 24.0f, box.getCentreY() });
            g.setColour (accent);
            g.fillEllipse (disc);
            g.setColour (inkFor (accent));
            g.setFont (juce::Font (juce::FontOptions (sans(), 17.0f, juce::Font::bold)));
            g.drawText (juce::String (number), disc, juce::Justification::centred);
            const auto words = box.withTrimmedLeft (48.0f).withTrimmedRight (8.0f).withSizeKeepingCentre (box.getWidth() - 56.0f, 38.0f);
            g.setColour (juce::Colour (0xff1a1512));
            g.setFont (juce::Font (juce::FontOptions (sans(), 15.5f, juce::Font::bold)));
            g.drawText (title, words.withHeight (20.0f), juce::Justification::centredLeft);
            g.setFont (juce::Font (juce::FontOptions (sans(), 13.0f, juce::Font::plain)));
            g.drawText (text, words.withTrimmedTop (20.0f), juce::Justification::centredLeft);
        };
        const auto bar = hero.getBounds().toFloat();
        const float y = bar.getY() - 65.0f;
        const auto swatches = materials[1].getBounds().toFloat() + bar.getPosition(), button = ping.getBounds().toFloat() + bar.getPosition();
        const auto speaker = room.badgePoint();
        // Em cima do botão da caixa; sem espaço entre ele e o título, ao lado, abaixo da planta.
        const bool above = speaker.y - 90.0f >= free.getY();
        const auto first = above ? juce::Rectangle<float> (270.0f, 56.0f).withCentre ({ speaker.x, speaker.y - 62.0f }).constrainedWithin (free)
                                 : juce::Rectangle<float> (speaker.x + 60.0f, juce::jmax (speaker.y - 28.0f, 274.0f), 262.0f, 56.0f).constrainedWithin (free);
        balloon (1, "Move the sound", "Drag the source or the listener", first, speaker.translated (above ? 0.0f : 18.0f, above ? -17.0f : 0.0f));
        balloon (3, "See it bounce", "Press PING", { bar.getRight() - 178.0f, y, 178.0f, 52.0f }, { button.getCentreX(), button.getY() - 2.0f });
        balloon (2, "Change the room", "Drag W, L, H or click a wall", { bar.getX() + 440.0f, y, 252.0f, 52.0f }, { swatches.getCentreX(), swatches.getY() - 2.0f });
    }

    void paintHeader (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto r = header.getLocalBounds().toFloat();
        if (skinIndex == estudio)
            drawBrushed (g, r, juce::Colour (0xd62e3134), juce::Colour (0xd617191b));
        else if (skinIndex == oficina)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xd2352012), 0.0f, 0.0f, juce::Colour (0xc0140d08), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            juce::Random rnd (4);
            for (int i = 0; i < 16; ++i) // veios
            {
                juce::Path grain;
                const float y = rnd.nextFloat() * r.getHeight();
                grain.startNewSubPath (0.0f, y);
                for (float x = 0.0f; x < r.getWidth() + 80.0f; x += 80.0f)
                    grain.lineTo (x, y + std::sin (x * 0.004f + y) * 2.5f);
                g.setColour ((rnd.nextBool() ? juce::Colours::black : juce::Colour (0xffc08a55)).withAlpha (0.14f));
                g.strokePath (grain, juce::PathStrokeType (1.2f));
            }
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xd63a1d18), 0.0f, 0.0f, juce::Colour (0xc81d0f0c), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            drawTweed (g, r.withTop (r.getBottom() - 6.0f));
        }
        if (skinIndex != tweed)
        {
            g.setColour ((skinIndex == oficina ? gold : juce::Colours::white).withAlpha (0.35f));
            g.fillRect (r.withTop (r.getBottom() - 1.0f));
        }

        const auto title = skinIndex == tweed ? juce::String ("Sala") : juce::String ("SALA");
        const auto font = titleFont (skinIndex, skinIndex == tweed ? 32.0f : 28.0f);
        g.setColour (p.accent);
        g.setFont (font);
        g.drawText (title, 22, 0, 140, headerH - (skinIndex == tweed ? 5 : 0), juce::Justification::centredLeft);
        const int x = 22 + static_cast<int> (juce::GlyphArrangement::getStringWidth (font, title)) + 14;
        g.setColour (p.text.withAlpha (0.65f));
        g.setFont (smallCaps (10.0f, 0.12f));
        g.drawText ("ROOM REVERB", x, 14, 250 - x, 13, juce::Justification::centredLeft);
        g.drawText ("+ DELAY", x, 27, 250 - x, 13, juce::Justification::centredLeft);
        paintMeters (g);
    }

    void paintMeters (juce::Graphics& g)
    {
        const auto toPos = [] (float peak) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -60.0f) + 60.0f) / 63.0f); };
        const std::pair<const char*, float> meters[] { { "INPUT", inLevel }, { "OUTPUT", outLevel } };
        if (skinIndex == estudio)
        {
            auto r = meterArea.toFloat();
            const float w = (r.getWidth() - 10.0f) / 2.0f;
            for (const auto& [label, level] : meters)
            {
                const auto m = r.removeFromLeft (w);
                r.removeFromLeft (10.0f);
                const auto ink = juce::Colour (0xff3a3026);
                g.setColour (juce::Colour (0xffefe3c2));
                g.fillRoundedRectangle (m, 3.0f);
                g.setColour (juce::Colour (0xff6b5a3a));
                g.drawRoundedRectangle (m, 3.0f, 1.0f);
                g.setColour (ink);
                g.setFont (smallCaps (8.0f, 0.15f));
                g.drawText (label, m.reduced (5.0f, 3.0f), juce::Justification::topLeft);
                const juce::Point<float> pivot (m.getCentreX(), m.getBottom() + 8.0f);
                const float len = m.getHeight() + 1.0f, a = -0.75f + 1.5f * toPos (level);
                juce::Path arc;
                arc.addCentredArc (pivot.x, pivot.y, len - 8.0f, len - 8.0f, 0.0f, -0.75f, 0.75f, true);
                g.strokePath (arc, juce::PathStrokeType (1.0f));
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (m.toNearestInt());
                g.setColour (juce::Colour (0xffb03024));
                g.drawLine (pivot.x, pivot.y, pivot.x + len * std::sin (a), pivot.y - len * std::cos (a), 1.6f);
            }
            return;
        }
        auto r = meterArea.toFloat().withSizeKeepingCentre (static_cast<float> (meterArea.getWidth()), 26.0f);
        for (const auto& [label, level] : meters)
        {
            auto row = r.removeFromTop (11.0f);
            r.removeFromTop (4.0f);
            g.setColour (palette (skinIndex).text.withAlpha (0.65f));
            g.setFont (smallCaps (8.5f, 0.15f));
            g.drawText (label, row.removeFromLeft (50.0f), juce::Justification::centredLeft);
            const auto bar = row.reduced (0.0f, 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRoundedRectangle (bar, 2.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7bbf5a), bar.getX(), 0, juce::Colour (0xffe8463a), bar.getRight(), 0, false));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * toPos (level)), 2.0f);
        }
    }

    void paintDrawer (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto r = drawer.getLocalBounds().toFloat();
        const auto spine = r.withWidth (9.0f);
        if (skinIndex == estudio)
        {
            drawBrushed (g, r, juce::Colour (0xff35373a), juce::Colour (0xff202224));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6c6e), 0.0f, 0.0f, juce::Colour (0xff1a1b1c), spine.getRight(), 0.0f, false));
            g.fillRect (spine);
        }
        else if (skinIndex == tweed)
        {
            g.fillAll (tweedCream);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.3f), 0.0f, 0.0f, juce::Colours::transparentWhite, 0.0f, r.getCentreY(), false));
            g.fillRect (r);
            drawTweed (g, spine);
            g.setColour (juce::Colour (0xff4a3020));
            g.fillRect (spine.withX (spine.getRight()).withWidth (2.0f));
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a231d), 0.0f, 0.0f, juce::Colour (0xff141010), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            drawSpeckles (g, r, 3, 2.4f);
            g.setColour (gold.withAlpha (0.8f));
            g.fillRect (spine.withX (7.0f).withWidth (1.6f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6e4a2c), 0.0f, 0.0f, juce::Colour (0xff3a2415), 0.0f, r.getBottom(), false));
            g.fillRect (spine.withWidth (7.0f));
        }

        const auto ink = drawerInk();
        const auto caption = [&] (const juce::String& text, juce::Rectangle<int> box) {
            g.setColour (ink);
            g.setFont (smallCaps (11.5f, 0.1f));
            g.drawText (text, box, juce::Justification::centredLeft);
        };
        if (tab == roomTab)
        {
            const double rt = scene.midRt60();
            const auto s = scene.source(), l = scene.listener();
            const std::pair<const char*, juce::String> facts[] {
                { scene.p.openAir ? "MAIN ECHO" : "RT60", scene.p.freeze ? juce::String ("Frozen") : scene.p.openAir ? juce::String (scene.mainEcho(), 2) + " s" : juce::String (rt, rt < 9.995 ? 2 : 1) + " s" },
                { "FIRST REFLECTION", juce::String (scene.firstReflection() * 1000.0, 1) + " ms" },
                { "VOLUME", volumeText (scene.volume()) },
                { "DISTANCE", juce::String ((s - l).length(), 1) + " m" } };
            auto area = factsArea;
            for (int row = 0; row < 2; ++row)
            {
                auto line = area.removeFromTop (factsArea.getHeight() / 2);
                for (int column = 0; column < 2; ++column)
                {
                    const auto& fact = facts[row * 2 + column];
                    auto box = line.removeFromLeft (factsArea.getWidth() / 2);
                    g.setColour (ink.withAlpha (0.65f));
                    g.setFont (smallCaps (10.0f, 0.1f));
                    g.drawText (fact.first, box.removeFromTop (14), juce::Justification::centredLeft);
                    g.setColour (skinIndex == tweed ? burgundy : p.accent);
                    g.setFont (juce::Font (juce::FontOptions (sans(), 23.0f, juce::Font::bold)));
                    g.drawText (fact.second, box.removeFromTop (28), juce::Justification::centredLeft);
                }
            }
            g.setColour (ink.withAlpha (0.2f));
            g.drawHorizontalLine (factsArea.getBottom(), static_cast<float> (factsArea.getX()), static_cast<float> (factsArea.getRight()));
            const std::pair<const char*, int> rows[] { { "walls", scene.p.walls }, { "floor", scene.p.floor }, { "ceiling", scene.p.ceiling } };
            for (const auto& [id, material] : rows)
            {
                const auto box = choice (id).box.getBounds();
                const auto swatch = juce::Rectangle<int> (factsArea.getX(), box.getY() + 3, 26, box.getHeight() - 6).toFloat();
                drawSwatch (g, swatch, material);
                caption (upper (id), box.withX (factsArea.getX() + 36).withWidth (90));
            }
        }
        else if (tab == delayTab)
        {
            const auto box = choice ("delaysync").box.getBounds();
            caption ("SYNC", box.withX (drawerInside().getX()).withWidth (110));
        }
        for (const auto& b : { response.getBounds(), bands.getBounds() })
        {
            g.setColour (juce::Colours::black);
            g.drawRect (b.expanded (2), 2);
        }
    }

    //==============================================================================
    SalaProcessor& processor;
    SkinLookAndFeel lookAndFeel;
    HeroLook heroLook;
    sala::RoomView room;
    sala::PlanView plan;
    ArenaStrip strip;
    SideArrow leftArrow { -1 }, rightArrow { 1 };
    Part hero, header, drawer, hints;
    std::array<MaterialButton, 3> materials { MaterialButton ("Walls"), MaterialButton ("Floor"), MaterialButton ("Ceiling") };
    SourceButton source;
    int sourceShown = -1;
    bool askedObjects = false;
    juce::SharedResourcePointer<sala::ArenaPainter> painter;
    sala::ResponseView response;
    sala::BandView bands;

    std::vector<std::unique_ptr<Knob>> heroKnobs, knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    Knob size;
    std::array<juce::Rectangle<int>, 3> heroCells;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 3> dimensions;
    bool sizing = false;
    sala::Params sizeBase;
    Toggle heroDelay, freeze, openAir, delayOn, pingPong, bypass;
    juce::TextButton ping { "Ping" }, planButton { "Plan" }, controlsButton { "Controls" }, helpButton { "?" }, previousPreset, nextPreset;
    std::array<juce::TextButton, numTabs> tabs;
    PresetButton presetButton;
    juce::ComboBox layoutBox;

    sala::RoomScene scene;
    std::array<float, SalaDef::numParams + 1> snapshot {};
    juce::String presetName;
    int arenaIndex = -1, arrivalDirection = 0, tab = roomTab, skinIndex = -1;
    bool drawerOpen = false;
    double drawerPosition = 0.0, greeting = 0.0, sinceOnset = 1.0, sinceEcho = 1.0;
    bool echoWanted = false;
    std::array<float, 11> lastShape {};
    unsigned lastOnsets = 0;
    juce::Rectangle<int> meterArea, factsArea;
    float inLevel = 0.0f, outLevel = 0.0f;
    juce::TooltipWindow tooltips { this, 600 };
};

//==============================================================================
SalaEditor::SalaEditor (SalaProcessor& p)
    : AudioProcessorEditor (p), content (std::make_unique<Content> (p))
{
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (logicalWidth * 6 / 10, logicalHeight * 6 / 10, logicalWidth * 3 / 2, logicalHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (logicalWidth) / logicalHeight);
    setSize (logicalWidth * 85 / 100, logicalHeight * 85 / 100);
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

SalaEditor::~SalaEditor() = default;

void SalaEditor::resized()
{
    content->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (logicalWidth)));
}

void SalaEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    content->poll (juce::jlimit (0.0, 0.1, (now - lastTick) * 0.001));
    lastTick = now;
}

juce::AudioProcessorEditor* SalaProcessor::createEditor() { return new SalaEditor (*this); }
