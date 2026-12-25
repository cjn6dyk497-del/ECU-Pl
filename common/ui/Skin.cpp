#include "Skin.h"

namespace skin
{
namespace
{
const juce::Identifier skinProperty { "skin" };
}

int loadSkin (const juce::AudioProcessorValueTreeState& s)
{
    return juce::jlimit (0, numSkins - 1, static_cast<int> (s.state.getProperty (skinProperty, 0)));
}

void storeSkin (juce::AudioProcessorValueTreeState& s, int index)
{
    s.state.setProperty (skinProperty, juce::jlimit (0, numSkins - 1, index), nullptr);
}

void styleLayoutBox (juce::ComboBox& box, int s)
{
    const auto& p = palette (s);
    box.setColour (juce::ComboBox::backgroundColourId, s == estudio ? juce::Colour (0xff0a0a0a) : p.header.brighter (0.08f));
    box.setColour (juce::ComboBox::outlineColourId, p.accent.withAlpha (0.6f));
    box.setColour (juce::ComboBox::textColourId, p.accent);
    box.setColour (juce::ComboBox::arrowColourId, p.accent);
}

void paintWood (juce::Graphics& g, juce::Rectangle<float> b)
{
    // Pedalboard de madeira com veios.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (0.0f, 5.0f), 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6e4a2c), b.getX(), b.getY(), juce::Colour (0xff4a301b), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 12.0f);
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip;
        clip.addRoundedRectangle (b, 12.0f);
        g.reduceClipRegion (clip);
        juce::Random rnd (7);
        for (float y = b.getY(); y < b.getBottom(); y += 3.0f + rnd.nextFloat() * 4.0f)
        {
            juce::Path grain;
            grain.startNewSubPath (b.getX(), y);
            for (float x = b.getX(); x < b.getRight() + 80.0f; x += 80.0f)
                grain.lineTo (x, y + std::sin (x * 0.004f + y * 0.05f) * 3.0f);
            g.setColour ((rnd.nextBool() ? juce::Colours::black : juce::Colour (0xffc08a55)).withAlpha (0.08f + rnd.nextFloat() * 0.08f));
            g.strokePath (grain, juce::PathStrokeType (0.8f + rnd.nextFloat() * 1.4f));
        }
        for (int i = 1; i < 3; ++i) // ripas
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawHorizontalLine (static_cast<int> (b.getY() + b.getHeight() * static_cast<float> (i) / 3.0f), b.getX(), b.getRight());
        }
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (b, 12.0f, 1.5f);
}

SkinLookAndFeel::SkinLookAndFeel()
{
    setSkin (oficina);
}

void SkinLookAndFeel::setSkin (int s)
{
    skinIndex = juce::jlimit (0, numSkins - 1, s);
    const auto& p = palette (skinIndex);
    setColour (juce::Label::textColourId, p.text);
    setColour (juce::ComboBox::textColourId, p.pillText);
    setColour (juce::ComboBox::arrowColourId, p.pillText);
    setColour (juce::PopupMenu::backgroundColourId, p.header);
    setColour (juce::PopupMenu::textColourId, p.text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.accent);
    setColour (juce::PopupMenu::highlightedTextColourId, inkFor (p.accent));
    setColour (juce::TextButton::textColourOffId, p.pillText);
    setColour (juce::TextButton::textColourOnId, p.pillOnText);
}

void SkinLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto& p = palette (skinIndex);
    const bool onPanel = slider.getProperties().getWithDefault ("onPanel", false);
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 3.0f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    // Escala de marcações ao redor do knob.
    const auto tickColour = onPanel ? juce::Colour (0xff2a2117) : slider.findColour (juce::Slider::rotarySliderOutlineColourId);
    g.setColour (tickColour.withAlpha (0.7f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * static_cast<float> (i) / 10.0f;
        const float r1 = radius, r2 = radius - (i % 5 == 0 ? 4.5f : 2.5f);
        g.drawLine (c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), c.x + r2 * std::sin (a), c.y - r2 * std::cos (a), 1.2f);
    }

    const float r = radius - 6.0f;
    const auto knob = juce::Rectangle<float> (c.x - r, c.y - r, 2 * r, 2 * r);

    // Sombra.
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (knob.translated (0.0f, 2.5f).expanded (1.0f));

    if (p.knobStyle == KnobStyle::chickenHead)
    {
        // Saia preta e ponteira em forma de bico.
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a5a4e), c.x, c.y - r, juce::Colour (0xff1e1814), c.x, c.y + r, false));
        g.fillEllipse (knob.reduced (r * 0.12f));
        juce::Path head;
        head.startNewSubPath (0.0f, -r * 1.02f);
        head.quadraticTo (r * 0.5f, -r * 0.1f, r * 0.42f, r * 0.6f);
        head.quadraticTo (0.0f, r * 0.85f, -r * 0.42f, r * 0.6f);
        head.quadraticTo (-r * 0.5f, -r * 0.1f, 0.0f, -r * 1.02f);
        head.closeSubPath();
        const auto t = juce::AffineTransform::rotation (angle).translated (c);
        g.setColour (juce::Colour (0xff17110e));
        g.fillPath (head, t);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.strokePath (head, juce::PathStrokeType (1.0f), t);
        g.setColour (juce::Colour (0xfff3ead8));
        g.drawLine (c.x + r * 0.9f * std::sin (angle), c.y - r * 0.9f * std::cos (angle),
                    c.x + r * 0.45f * std::sin (angle), c.y - r * 0.45f * std::cos (angle), 2.0f);
        return;
    }

    const bool cream = p.knobStyle == KnobStyle::creamCap && ! onPanel;
    const auto body = cream ? p.knobBody : (onPanel ? p.knobOnPanel : p.knobBody);
    const auto pointer = cream ? p.knobPointer : juce::Colour (0xfff2efe8);

    // Saia serrilhada.
    g.setColour (body.darker (0.35f));
    g.fillEllipse (knob);
    g.setColour (body.darker (0.55f));
    for (int i = 0; i < 28; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * static_cast<float> (i) / 28.0f + angle;
        g.drawLine (c.x + r * 0.86f * std::sin (a), c.y - r * 0.86f * std::cos (a),
                    c.x + r * std::sin (a), c.y - r * std::cos (a), 1.0f);
    }

    // Tampa.
    const auto cap = knob.reduced (r * 0.16f);
    g.setGradientFill (juce::ColourGradient (body.brighter (0.25f), cap.getX(), cap.getY(),
                                             body.darker (0.2f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    if (p.knobStyle == KnobStyle::blackCap)
    {
        g.setColour (juce::Colour (0xffb9b6ae));
        g.drawEllipse (cap.reduced (1.0f), 1.4f); // anel de alumínio
    }

    const float a = angle;
    g.setColour (pointer);
    g.drawLine (c.x + r * 0.2f * std::sin (a), c.y - r * 0.2f * std::cos (a),
                c.x + r * 0.78f * std::sin (a), c.y - r * 0.78f * std::cos (a), 2.4f);
}

void SkinLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto& p = palette (skinIndex);
    const auto kind = b.getProperties().getWithDefault ("kind", "pill").toString();
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();

    if (kind == "pill")
    {
        const float corner = skinIndex == estudio ? 2.0f : (skinIndex == tweed ? r.getHeight() * 0.5f : 3.0f);
        auto base = b.findColour (juce::TextButton::buttonColourId);
        auto onCol = b.findColour (juce::TextButton::buttonOnColourId);
        g.setColour (on ? onCol : base);
        g.fillRoundedRectangle (r, corner);
        if (over && ! on)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (r, corner);
        }
        return;
    }

    // Chips da cadeia e setas.
    const auto edge = on ? p.accent : p.dim.withAlpha (0.45f);
    g.setColour (down ? p.accent.withAlpha (0.25f) : (over ? juce::Colours::white.withAlpha (0.05f) : juce::Colours::transparentBlack));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (edge);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, on ? 1.6f : 1.0f);
}

juce::Font SkinLookAndFeel::getTextButtonFont (juce::TextButton& b, int h)
{
    const auto kind = b.getProperties().getWithDefault ("kind", "pill").toString();
    if (kind == "arrow")
        return juce::Font (juce::FontOptions (sans(), juce::jmin (15.0f, h * 0.7f), juce::Font::bold));
    return smallCaps (juce::jmin (12.0f, static_cast<float> (h) * 0.5f), 0.06f);
}

void SkinLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto& p = palette (skinIndex);
    const auto kind = b.getProperties().getWithDefault ("kind", "pill").toString();
    const bool on = b.getToggleState();
    juce::Colour col;
    if (kind == "pill")
        col = b.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
    else
        col = on ? p.accent : p.text.withAlpha (b.isEnabled() ? 0.85f : 0.3f);

    g.setColour (col);
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.drawFittedText (upper (b.getButtonText()), b.getLocalBounds().reduced (3, 1), juce::Justification::centred, 1, 0.7f);
}

void SkinLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto& p = palette (skinIndex);
    const auto r = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    const float corner = skinIndex == tweed ? r.getHeight() * 0.5f : 3.0f;
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, corner);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (r, corner, 1.0f);

    juce::Path arrow;
    const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
    juce::ignoreUnused (p);
}

juce::Font SkinLookAndFeel::getComboBoxFont (juce::ComboBox& box)
{
    return smallCaps (juce::jmin (13.0f, box.getHeight() * 0.5f), 0.05f);
}

void SkinLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centred);
}

juce::Font SkinLookAndFeel::getPopupMenuFont()
{
    return juce::Font (juce::FontOptions (sans(), 15.0f, juce::Font::plain));
}
} // namespace skin
