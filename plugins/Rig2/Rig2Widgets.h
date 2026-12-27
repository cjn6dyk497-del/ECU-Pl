#pragma once

// Controles da janela do Rig 2. Os knobs usam as fotos das peças; o resto segue o layout escolhido.

#include "../../common/ui/Skin.h"
#include "Rig2Art.h"
#include "Rig2Processor.h"

namespace rig2::ui
{
using namespace skin;
using Images = juce::SharedResourcePointer<art::Store>;

inline const juce::Colour gold { 0xffd8c38a };
inline const juce::Colour burgundy { 0xff7a1f2b };

struct Look
{
    int skinIndex = 0;
    juce::Colour accent { 0xffe2b65c };
    float corner (float h) const { return skinIndex == estudio ? 3.0f : (skinIndex == oficina ? 7.0f : juce::jmin (14.0f, h * 0.5f)); }
};

inline juce::Font words (float height, bool bold = true) { return juce::Font (juce::FontOptions (sans(), height, bold ? juce::Font::bold : juce::Font::plain)); }

inline float valueOf (const juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    const auto* raw = s.getRawParameterValue (id);
    jassert (raw != nullptr);
    return raw != nullptr ? raw->load() : 0.0f;
}
inline int choiceOf (const juce::AudioProcessorValueTreeState& s, const juce::String& id) { return juce::roundToInt (valueOf (s, id)); }
inline bool isOn (const juce::AudioProcessorValueTreeState& s, const juce::String& id) { return valueOf (s, id) >= 0.5f; }
inline void setValue (juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
{
    if (auto* p = s.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

juce::String tipFor (const juce::String& id); // Rig2Editor.cpp

//==============================================================================
// Knob fotografado. O nome embaixo vira o valor quando o mouse está em cima.
class Knob final : public juce::Slider
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& id, juce::String text, int filmStyle)
        : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox), label (std::move (text)), style (filmStyle), attachment (state, id, *this)
    {
        auto* p = state.getParameter (id);
        setTitle (p->getName (64));
        setTooltip (tipFor (id) + " (double-click: back to normal)");
        setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        setMouseDragSensitivity (190);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    juce::Colour ink { juce::Colours::white }, plate { juce::Colours::transparentBlack };
    float fontSize = 10.0f;

    // Centro e raio no componente de fora; "drop" = do centro até o meio do nome.
    void place (juce::Point<float> centre, float r, float drop, float width)
    {
        radius = r;
        labelDrop = drop;
        const float top = r * 1.32f, w = juce::jmax (width, 2.0f * top);
        setBounds (juce::Rectangle<float> (centre.x - 0.5f * w, centre.y - top, w, top + drop + fontSize * 0.5f + 5.0f).toNearestInt());
        middle = centre - getPosition().toFloat();
    }

    void paint (juce::Graphics& g) override
    {
        const auto position = static_cast<float> (valueToProportionOfLength (getValue()));
        {
            juce::Graphics::ScopedSaveState saved (g);
            art::drawKnob (g, images.get(), style, middle, radius, position);
        }
        const bool live = isMouseOverOrDragging() || hasKeyboardFocus (true);
        if (isMouseOverOrDragging())
        {
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawEllipse (juce::Rectangle<float> (2 * radius, 2 * radius).withCentre (middle).expanded (1.5f), 1.4f);
        }
        const auto font = smallCaps (fontSize, 0.04f);
        const auto text = live ? getTextFromValue (getValue()) : upper (label);
        auto area = juce::Rectangle<float> (static_cast<float> (getWidth()), fontSize + 6.0f).withCentre ({ static_cast<float> (getWidth()) * 0.5f, middle.y + labelDrop });
        const bool lit = live && plate.isTransparent();
        if (! plate.isTransparent() || lit)
        {
            const float w = juce::jmin (static_cast<float> (getWidth()), juce::GlyphArrangement::getStringWidth (font, text) + 11.0f);
            g.setColour (lit ? juce::Colours::black.withAlpha (0.78f) : plate);
            g.fillRoundedRectangle (area.withSizeKeepingCentre (w, area.getHeight()), 4.0f);
        }
        g.setColour (lit ? juce::Colours::white : ink);
        g.setFont (font);
        g.drawFittedText (text, area.toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }

private:
    Images images;
    const juce::String label;
    const int style;
    float radius = 20.0f, labelDrop = 30.0f;
    juce::Point<float> middle;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
};

//==============================================================================
// Área clicável sobre uma foto: aparece só com o mouse em cima.
class HotSpot final : public juce::Button
{
public:
    HotSpot (const juce::String& name, const juce::String& tip, std::function<void()> click) : juce::Button (name)
    {
        setTitle (name);
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = std::move (click);
    }
    const Look* look = nullptr;
    bool round = false, tag = false;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        if (! over && ! hasKeyboardFocus (false))
            return;
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        const auto accent = look != nullptr ? look->accent : juce::Colours::white;
        g.setColour (accent.withAlpha (round ? 0.9f : 0.10f));
        if (round)
        {
            g.drawEllipse (r, 1.6f);
            return;
        }
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (accent.withAlpha (0.9f));
        g.drawRoundedRectangle (r, 6.0f, 1.6f);
        if (! tag)
            return;
        const auto font = smallCaps (11.0f, 0.06f);
        const float w = juce::jmin (r.getWidth() - 6.0f, juce::GlyphArrangement::getStringWidth (font, upper (getName())) + 16.0f);
        const auto chip = juce::Rectangle<float> (w, 19.0f).withCentre ({ r.getCentreX(), r.getY() + 13.0f });
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (juce::Colours::white);
        g.setFont (font);
        g.drawFittedText (upper (getName()), chip.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }
};

// Opção de uma lista: texto, explicação e foto (à esquerda, em cima ou no fundo). Ligada quando é a escolhida.
class Option final : public juce::Button
{
public:
    enum Layout { row, card, picture };
    Option (const Look& l, const juce::String& name, const juce::String& more, std::function<void()> click) : juce::Button (name), look (l), hint (more)
    {
        setTitle (name);
        if (more.isNotEmpty())
            setTooltip (name + ": " + more);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onClick = std::move (click);
    }
    Layout layout = row;
    juce::Image image;
    float fontSize = 14.0f, imageWidth = 0.0f; // imageWidth: largura da foto no formato row (0 = pela altura)
    bool centred = false, light = false, arrow = false; // light = luzinha de ligado; arrow = abre um menu
    juce::String text; // no lugar do nome

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const bool on = getToggleState();
        const auto r = getLocalBounds().toFloat().reduced (down ? 2.0f : 1.0f);
        const float corner = look.corner (r.getHeight());
        juce::Path shape;
        shape.addRoundedRectangle (r, corner);
        const auto fill = on && layout != picture ? look.accent.withMultipliedSaturation (0.95f) : juce::Colour (0xff0c0a09).withAlpha (over ? 0.86f : 0.70f);
        g.setGradientFill (juce::ColourGradient (fill.brighter (on ? 0.18f : 0.05f), 0.0f, r.getY(), fill.darker (on ? 0.12f : 0.0f), 0.0f, r.getBottom(), false));
        g.fillPath (shape);
        const auto ink = on && layout != picture ? inkFor (look.accent) : juce::Colours::white;

        const auto label = text.isNotEmpty() ? text : getName();
        auto space = r.reduced (centred ? 4.0f : 11.0f, 2.0f);
        if (layout == picture && image.isValid())
        {
            juce::Graphics::ScopedSaveState saved (g);
            g.reduceClipRegion (shape);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (image, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
            g.fillAll (juce::Colours::black.withAlpha (on ? 0.0f : (over ? 0.12f : 0.38f)));
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, r.getBottom() - 52.0f, juce::Colours::black.withAlpha (0.9f), 0.0f, r.getBottom(), false));
            g.fillRect (r.withTop (r.getBottom() - 52.0f));
            space = r.withTop (r.getBottom() - 40.0f).reduced (10.0f, 3.0f);
        }
        else if (layout == card && image.isValid())
        {
            const auto window = space.removeFromTop (r.getHeight() - 42.0f).reduced (4.0f, 3.0f);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setOpacity (1.0f);
            g.drawImage (image, window, juce::RectanglePlacement::centred);
        }
        else if (image.isValid())
        {
            const auto window = space.removeFromLeft (imageWidth > 0.0f ? imageWidth : r.getHeight() * 1.15f).reduced (0.0f, 1.5f);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.setOpacity (1.0f);
            g.drawImage (image, window, juce::RectanglePlacement::centred);
            space.removeFromLeft (9.0f);
        }
        if (light)
        {
            const auto dot = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ space.getX() + 6.0f, r.getCentreY() });
            g.setColour (on ? inkFor (look.accent) : juce::Colours::white.withAlpha (0.35f));
            if (on) g.fillEllipse (dot); else g.drawEllipse (dot.reduced (0.7f), 1.4f);
            space.removeFromLeft (17.0f);
        }
        if (arrow)
        {
            const auto end = space.removeFromRight (15.0f).getCentre();
            juce::Path p;
            p.addTriangle (end.x - 4.5f, end.y - 2.5f, end.x + 4.5f, end.y - 2.5f, end.x, end.y + 3.0f);
            g.setColour (on ? inkFor (look.accent) : look.accent);
            g.fillPath (p);
        }
        const auto side = centred || layout == card ? juce::Justification::centred : juce::Justification::centredLeft;
        g.setColour (ink);
        g.setFont (words (fontSize));
        if (hint.isEmpty())
            g.drawFittedText (label, space.toNearestInt(), side, 1, 0.75f);
        else
        {
            const auto both = space.withSizeKeepingCentre (space.getWidth(), fontSize + 19.0f);
            g.drawFittedText (label, both.withHeight (fontSize + 4.0f).toNearestInt(), side, 1, 0.75f);
            g.setFont (words (11.0f, false));
            g.setColour (ink.withAlpha (0.82f));
            g.drawFittedText (hint, both.withTop (both.getBottom() - 15.0f).toNearestInt(), side, 1, 0.7f);
        }
        g.setColour (on ? look.accent.brighter (0.4f) : (over ? look.accent.withAlpha (0.9f) : juce::Colours::white.withAlpha (0.20f)));
        g.strokePath (shape, juce::PathStrokeType (on ? 2.0f : 1.0f));
        if (hasKeyboardFocus (false))
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawRoundedRectangle (r.reduced (3.0f), corner, 1.0f);
        }
    }

private:
    const Look& look;
    const juce::String hint;
};

// Agulha do compressor, sobre a foto do medidor.
class Needle final : public juce::Component
{
public:
    Needle() { setInterceptsMouseClicks (false, false); }
    float pointsPerMetre = 2400.0f;

    void setReduction (float db, double seconds)
    {
        // Mesmas marcas do mostrador: 20, 10, 7, 5, 3, 1 e 0 dB.
        static constexpr float marks[][2] { { 0, 0.72f }, { 1, 0.66f }, { 3, 0.55f }, { 5, 0.43f }, { 7, 0.32f }, { 10, 0.20f }, { 20, 0.0f } };
        float target = 0.0f;
        db = juce::jlimit (0.0f, 20.0f, std::abs (db));
        for (std::size_t i = 0; i + 1 < std::size (marks); ++i)
            if (db >= marks[i][0] && db <= marks[i + 1][0])
                target = juce::jmap (db, marks[i][0], marks[i + 1][0], marks[i][1], marks[i + 1][1]);
        const float next = position + (target - position) * static_cast<float> (1.0 - std::exp (-seconds / 0.09));
        if (std::abs (next - position) > 0.0005f)
        {
            position = next;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        // O componente cobre o vidro (88 x 62 mm); o eixo fica 42% da altura abaixo do meio.
        const float k = pointsPerMetre, r = 0.062f * 0.72f * 1.05f * k, angle = juce::degreesToRadians (138.0f - 96.0f * position);
        const juce::Point<float> pivot (static_cast<float> (getWidth()) * 0.5f, static_cast<float> (getHeight()) * 0.5f + 0.42f * 0.062f * k);
        const auto tip = pivot + juce::Point<float> (1.25f * r * std::cos (angle), -r * std::sin (angle));
        const auto start = pivot + (tip - pivot) * 0.17f;
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawLine ({ start.translated (2.0f, 3.0f), tip.translated (2.0f, 3.0f) }, 2.0f);
        g.setColour (juce::Colour (0xff1a120c));
        g.drawLine ({ start, tip }, 1.8f);
    }

private:
    float position = 0.72f;
};
} // namespace rig2::ui
