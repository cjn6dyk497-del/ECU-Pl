#include "CoroEditor.h"

#include "../../common/ui/Skin.h"
#include "CoroPresets.h"

using namespace skin;

namespace
{
constexpr int W = CoroEditor::logicalWidth;
constexpr int H = CoroEditor::logicalHeight;
constexpr int headerH = 60;
constexpr int stripY = headerH + 8, stripH = 108;
constexpr int gridY = stripY + stripH + 12;
constexpr int footerH = 26;

const juce::Colour cream { 0xffefe6da };
const juce::Colour tweedCream { 0xffefe4cc };
const juce::Colour tweedInk { 0xff2a1c15 };
const juce::Colour gold { 0xffd8c38a };
const juce::Colour ledRed { 0xffff4a2e };
const juce::Colour ledAmber { 0xffffb347 };
const juce::Colour visorBack { 0xff0b0d0c };

// Cor de cada módulo, na ordem do sinal.
juce::Colour moduleColour (int skinIndex, int m)
{
    static const juce::Colour workshop[coro::numEffects] {
        juce::Colour (0xffb5862a), juce::Colour (0xffa83a2b), juce::Colour (0xff3d7c73), juce::Colour (0xff3b5580), juce::Colour (0xff6a4272),
        juce::Colour (0xff8c3a22), juce::Colour (0xff66713a), juce::Colour (0xffc4683a), juce::Colour (0xff46606b), juce::Colour (0xffe4dbc4) };
    static const juce::Colour bands[coro::numEffects] {
        juce::Colour (0xff8a6418), juce::Colour (0xff7a1f2b), juce::Colour (0xff2f5f57), juce::Colour (0xff34466b), juce::Colour (0xff5a3560),
        juce::Colour (0xff7c3018), juce::Colour (0xff505c2a), juce::Colour (0xff9a4b22), juce::Colour (0xff3a5058), juce::Colour (0xff4a3a2c) };
    if (skinIndex == estudio)
        return juce::Colour (0xff2a2c2e);
    return skinIndex == tweed ? bands[m] : workshop[m];
}

juce::Font monoFont (float height)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour base)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.5f), c.x - r, c.y - r, base.darker (0.5f), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (base.darker (0.8f));
    g.drawLine (c.x - r * 0.7f, c.y - r * 0.2f, c.x + r * 0.7f, c.y + r * 0.2f, 1.0f);
}

void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour colour, bool on)
{
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.55f), c.x, c.y, colour.withAlpha (0.0f), c.x + r * 2.6f, c.y, true));
        g.fillEllipse (c.x - r * 2.6f, c.y - r * 2.6f, r * 5.2f, r * 5.2f);
    }
    g.setColour (on ? colour : colour.darker (0.85f).withSaturation (0.3f));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.15f));
    g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.6f, r * 0.5f);
}

// Aço escovado do layout Studio.
void drawBrushed (juce::Graphics& g, juce::Rectangle<float> b, int seed, bool lit)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (lit ? 0xff3b3e41 : 0xff292b2d), b.getX(), b.getY(),
                                             juce::Colour (lit ? 0xff25282a : 0xff1c1e1f), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 5.0f);
    juce::Random rnd (seed + 3);
    for (float y = b.getY() + 2.0f; y < b.getBottom() - 2.0f; y += 1.5f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.010f + rnd.nextFloat() * 0.016f));
        g.drawHorizontalLine (static_cast<int> (y), b.getX() + 2.0f, b.getRight() - 2.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine (static_cast<int> (b.getY()) + 1, b.getX() + 4.0f, b.getRight() - 4.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (b, 5.0f, 1.0f);
}

//==============================================================================
// Chave liga/desliga dos módulos: luz + ON/OFF escrito.
class PowerSwitch final : public juce::Button
{
public:
    PowerSwitch() : juce::Button ("power") { setClickingTogglesState (true); }
    int skinIndex = oficina;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const bool on = getToggleState();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float corner = skinIndex == estudio ? 4.0f : r.getHeight() * 0.5f;

        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), corner);
        const auto fill = on ? (skinIndex == estudio ? ledAmber : juce::Colour (0xff1b1714)) : juce::Colour (0xff15120f);
        g.setColour (over ? fill.brighter (0.15f) : fill);
        g.fillRoundedRectangle (r, corner);
        g.setColour (on ? (skinIndex == estudio ? ledAmber.brighter (0.4f) : gold.withAlpha (0.9f)) : juce::Colour (0xff6d645a));
        g.drawRoundedRectangle (r, corner, 1.2f);

        // Alavanca que desliza, com a luz dentro.
        auto inner = r.reduced (3.0f);
        const float d = inner.getHeight();
        const auto thumb = on ? inner.removeFromRight (d) : inner.removeFromLeft (d);
        g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xfff6f5f1 : 0xff9c9a95), thumb.getX(), thumb.getY(),
                                                 juce::Colour (on ? 0xff9a9995 : 0xff4d4b48), thumb.getRight(), thumb.getBottom(), false));
        if (skinIndex == estudio)
            g.fillRoundedRectangle (thumb, 2.5f);
        else
            g.fillEllipse (thumb);
        drawLed (g, thumb.getCentre(), 3.0f, skinIndex == estudio ? ledAmber : ledRed, on);

        g.setColour (on ? (skinIndex == estudio ? juce::Colour (0xff141414) : cream) : juce::Colour (0xffb5aca0));
        g.setFont (smallCaps (10.5f, 0.06f));
        g.drawText (on ? "ON" : "OFF", inner, juce::Justification::centred);
    }
};

//==============================================================================
// Botão com o nome do preset; abre o menu.
class PresetButton final : public juce::Button
{
public:
    PresetButton() : juce::Button ("preset") {}
    int skinIndex = oficina;
    bool modified = false;
    juce::String text, category;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& p = palette (skinIndex);
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float corner = skinIndex == tweed ? r.getHeight() * 0.5f : 3.0f;
        g.setColour (skinIndex == estudio ? juce::Colour (0xff0a0a0a) : p.header.brighter (over ? 0.16f : 0.08f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (p.accent.withAlpha (over ? 1.0f : 0.6f));
        g.drawRoundedRectangle (r, corner, 1.0f);

        auto t = r.reduced (14.0f, 0.0f).withTrimmedRight (14.0f);
        juce::Path arrow;
        const float ax = r.getRight() - 16.0f, ay = r.getCentreY();
        arrow.addTriangle (ax - 4.5f, ay - 2.5f, ax + 4.5f, ay - 2.5f, ax, ay + 3.5f);
        g.setColour (p.accent);
        g.fillPath (arrow);

        g.setColour (p.dim);
        g.setFont (smallCaps (8.5f, 0.15f));
        g.drawText (upper (category), t.withHeight (15.0f).translated (0.0f, 2.0f), juce::Justification::centred);
        g.setColour (p.accent);
        g.setFont (juce::Font (juce::FontOptions (sans(), 15.0f, juce::Font::bold)));
        g.drawFittedText (text + (modified ? " *" : ""), t.withTrimmedTop (14.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }
};

//==============================================================================
// Botão redondo com rótulo, valor e dica.
struct Knob
{
    juce::Slider slider;
    juce::Label name, value;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    void attach (juce::Component& parent, juce::AudioProcessorValueTreeState& state, const juce::String& id, const CoroControl& c)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        slider.setTitle (utf8 (c.spec.name));
        slider.setTooltip (utf8 (c.tip));
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, slider);
        slider.setDoubleClickReturnValue (true, c.spec.defaultValue);
        name.setText (upper (utf8 (c.spec.label)), juce::dontSendNotification);
        for (auto* l : { &name, &value })
        {
            l->setJustificationType (juce::Justification::centred);
            l->setInterceptsMouseClicks (false, false);
            l->setMinimumHorizontalScale (0.8f);
            l->setBorderSize ({ 0, 0, 0, 0 });
            parent.addAndMakeVisible (*l);
        }
        slider.onValueChange = [this] { value.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification); };
        slider.onValueChange();
        parent.addAndMakeVisible (slider);
    }

    void style (juce::Colour ink, juce::Colour valueInk, bool onPanel)
    {
        slider.getProperties().set ("onPanel", onPanel);
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, ink);
        name.setColour (juce::Label::textColourId, ink);
        name.setFont (smallCaps (10.5f, 0.08f));
        value.setColour (juce::Label::textColourId, valueInk);
        value.setFont (monoFont (11.5f));
        slider.repaint();
    }

    void place (juce::Rectangle<int> cell, int size)
    {
        cell = cell.withSizeKeepingCentre (cell.getWidth(), size + 28);
        slider.setBounds (cell.removeFromTop (size).withSizeKeepingCentre (size, size));
        name.setBounds (cell.removeFromTop (14));
        value.setBounds (cell.removeFromTop (14));
    }

    void setAlpha (float a)
    {
        slider.setAlpha (a);
        name.setAlpha (juce::jmin (1.0f, a + 0.3f));
        value.setAlpha (juce::jmin (1.0f, a + 0.3f));
    }
};

// Escolha entre opções: botões lado a lado (até 4) ou lista (mais que 4).
struct Choice
{
    juce::String caption;
    std::vector<std::unique_ptr<juce::TextButton>> buttons;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
    juce::Rectangle<int> captionArea;
};

//==============================================================================
class ModuleView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModuleView (juce::AudioProcessorValueTreeState& s, int module)
        : state (s), index (module), def (corodef::modules()[static_cast<std::size_t> (module)])
    {
        setTooltip (utf8 (def.tip));
        for (const auto& c : def.controls)
        {
            if (c.spec.isChoice())
                addChoice (c);
            else
            {
                knobs.push_back (std::make_unique<Knob>());
                knobs.back()->attach (*this, state, CoroProcessor::paramId (index, c), c);
            }
        }
        if (index == coro::tune)
            addQuick ({ { "Natural", { 40, 85, 45 } }, { "Modern", { 75, 100, 15 } }, { "Robot", { 100, 100, 0 } } });
        if (index == coro::pitch)
            addQuick ({ { "Octave -", { -12, 0, -2, 100 } }, { "Reset", { 0, 0, 0, 100 } }, { "Octave +", { 12, 0, 2, 100 } } });

        power.setTitle ("Toggle " + utf8 (def.name));
        power.setTooltip ("Turn " + utf8 (def.name) + " on or off");
        powerAttachment = std::make_unique<juce::ParameterAttachment> (*state.getParameter (CoroProcessor::onParamId (index)), [this] (float v) {
            power.setToggleState (v >= 0.5f, juce::dontSendNotification);
            applyColours();
        });
        power.onClick = [this] { powerAttachment->setValueAsCompleteGesture (power.getToggleState() ? 1.0f : 0.0f); };
        powerAttachment->sendInitialUpdate();
        addAndMakeVisible (power);
    }

    void setLook (int s)
    {
        skinIndex = s;
        power.skinIndex = s;
        applyColours();
        resized();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 9);
        titleArea = r.removeFromTop (42);
        power.setBounds (titleArea.withTrimmedLeft (titleArea.getWidth() - 54).withSizeKeepingCentre (54, 22).translated (0, -4));
        r.removeFromTop (skinIndex == oficina ? 6 : 12);
        layoutChoices (r.removeFromTop (58));
        r.removeFromTop (4);
        layoutKnobs (r);
    }

    // Clicar no cabeçalho também liga e desliga.
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && e.getPosition().y < titleArea.getBottom())
            power.triggerClick();
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (e.getPosition().y < titleArea.getBottom() ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const bool on = power.getToggleState();
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const auto ink = inkColour();
        const auto number = juce::String (index + 1);
        const auto name = utf8 (def.name);

        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 9.0f);

        auto text = titleArea;
        if (skinIndex == tweed)
        {
            g.setColour (on ? tweedCream : juce::Colour (0xffb8ad96));
            g.fillRoundedRectangle (b, 8.0f);
            juce::Path band;
            band.addRoundedRectangle (b.getX(), b.getY(), b.getWidth(), static_cast<float> (titleArea.getBottom()), 8.0f, 8.0f, true, true, false, false);
            const auto accent = moduleColour (tweed, index);
            g.setColour (on ? accent : accent.interpolatedWith (juce::Colour (0xff3a322b), 0.65f));
            g.fillPath (band);
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.drawRoundedRectangle (b, 8.0f, 1.0f);
        }
        else if (skinIndex == estudio)
        {
            drawBrushed (g, b, index, on);
            g.setColour (on ? ledAmber : juce::Colour (0xff4a4c4e));
            g.fillRect (b.getX() + 10.0f, static_cast<float> (titleArea.getBottom()) + 2.0f, b.getWidth() - 20.0f, on ? 1.6f : 1.0f);
        }
        else
        {
            const auto body = bodyColour();
            g.setGradientFill (juce::ColourGradient (body.brighter (0.12f), b.getX(), b.getY(), body.darker (0.25f), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 9.0f);
            juce::Random rnd (index * 7919 + 13); // textura martelada, sempre igual
            for (int i = 0; i < 480; ++i)
            {
                const float x = b.getX() + 4.0f + rnd.nextFloat() * (b.getWidth() - 14.0f);
                const float y = b.getY() + 4.0f + rnd.nextFloat() * (b.getHeight() - 14.0f);
                const float s = 2.0f + rnd.nextFloat() * 5.0f;
                g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.03f + rnd.nextFloat() * 0.03f));
                g.fillEllipse (x, y, s, s * 0.8f);
            }
            g.setColour (juce::Colours::white.withAlpha (on ? 0.18f : 0.08f));
            g.drawRoundedRectangle (b.reduced (1.0f), 9.0f, 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawRoundedRectangle (b, 9.0f, 1.2f);
            for (auto pt : { b.getBottomLeft() + juce::Point<float> (8, -8), b.getBottomRight() + juce::Point<float> (-8, -8) })
                drawScrew (g, pt, 3.0f, body.interpolatedWith (juce::Colours::grey, 0.6f));
        }

        const auto titleInk = skinIndex == tweed ? tweedCream.withAlpha (on ? 1.0f : 0.75f) : ink;
        const auto f = titleFont (skinIndex, skinIndex == estudio ? 18.0f : 22.0f);
        const auto title = skinIndex == tweed ? name : upper (name);
        g.setColour (titleInk);
        g.setFont (f);
        g.drawText (title, text.withHeight (26), juce::Justification::centredLeft);
        g.setColour (titleInk.withMultipliedAlpha (0.8f));
        g.setFont (smallCaps (9.5f, 0.06f));
        g.drawText (number + juce::String::fromUTF8 (" \xc2\xb7 ") + upper (utf8 (def.subtitle)), text.withTrimmedTop (26), juce::Justification::topLeft);

        g.setColour (ink.withMultipliedAlpha (0.85f));
        g.setFont (smallCaps (9.5f, 0.08f));
        for (const auto& c : choices)
            if (! c->captionArea.isEmpty())
                g.drawText (c->caption, c->captionArea, juce::Justification::centredLeft);
    }

private:
    struct Quick
    {
        const char* name;
        std::vector<float> values; // na ordem dos botões giratórios
    };

    void addChoice (const CoroControl& spec)
    {
        auto c = std::make_unique<Choice>();
        const auto id = CoroProcessor::paramId (index, spec);
        const auto names = spec.spec.choiceList();
        c->caption = upper (utf8 (spec.spec.label));
        if (names.size() <= 4)
        {
            auto* cp = c.get();
            for (int i = 0; i < names.size(); ++i)
            {
                auto b = std::make_unique<juce::TextButton> (names[i]);
                b->getProperties().set ("kind", "pill");
                b->setTitle (utf8 (spec.spec.name) + ": " + names[i]);
                b->setTooltip (utf8 (spec.tip));
                b->onClick = [cp, i] { cp->attachment->setValueAsCompleteGesture (static_cast<float> (i)); };
                addAndMakeVisible (*b);
                c->buttons.push_back (std::move (b));
            }
            c->attachment = std::make_unique<juce::ParameterAttachment> (*state.getParameter (id), [this, cp] (float v) {
                for (int i = 0; i < static_cast<int> (cp->buttons.size()); ++i)
                    cp->buttons[static_cast<std::size_t> (i)]->setToggleState (i == juce::roundToInt (v), juce::dontSendNotification);
                updateShimmer();
            });
            c->attachment->sendInitialUpdate();
        }
        else
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (names, 1);
            c->combo->setTitle (utf8 (spec.spec.name));
            c->combo->setTooltip (utf8 (spec.tip));
            addAndMakeVisible (*c->combo);
            c->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *c->combo);
        }
        choices.push_back (std::move (c));
    }

    // Ajustes prontos para os módulos que só têm botões giratórios.
    void addQuick (std::vector<Quick> list)
    {
        auto c = std::make_unique<Choice>();
        c->caption = "QUICK SET";
        for (const auto& q : list)
        {
            auto b = std::make_unique<juce::TextButton> (utf8 (q.name));
            b->getProperties().set ("kind", "pill");
            b->setTooltip ("Sets the knobs below in one click");
            b->onClick = [this, values = q.values] {
                for (std::size_t i = 0; i < values.size(); ++i)
                {
                    auto* p = state.getParameter (CoroProcessor::paramId (index, def.controls[i]));
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->convertTo0to1 (values[i]));
                    p->endChangeGesture();
                }
            };
            addAndMakeVisible (*b);
            c->buttons.push_back (std::move (b));
        }
        const auto refresh = [this, cp = c.get(), list] {
            for (std::size_t q = 0; q < list.size(); ++q)
            {
                bool same = true;
                for (std::size_t i = 0; i < list[q].values.size(); ++i)
                    same = same && std::abs (knobs[i]->slider.getValue() - static_cast<double> (list[q].values[i])) < 0.05;
                cp->buttons[q]->setToggleState (same, juce::dontSendNotification);
            }
        };
        for (auto& k : knobs)
            k->slider.onValueChange = [previous = k->slider.onValueChange, refresh] { previous(); refresh(); };
        refresh();
        choices.push_back (std::move (c));
    }

    void layoutButtons (Choice& c, juce::Rectangle<int> area, int columns)
    {
        const int n = static_cast<int> (c.buttons.size());
        const int rows = (n + columns - 1) / columns;
        const int gap = 3, w = (area.getWidth() - gap * (columns - 1)) / columns, h = (area.getHeight() - gap * (rows - 1)) / rows;
        for (int i = 0; i < n; ++i)
            c.buttons[static_cast<std::size_t> (i)]->setBounds (area.getX() + (i % columns) * (w + gap), area.getY() + (i / columns) * (h + gap), w, h);
    }

    void layoutChoices (juce::Rectangle<int> area)
    {
        for (auto& c : choices)
            c->captionArea = {};

        if (index == coro::harmony)
        {
            // Quatro vozes em 2 x 2.
            for (int i = 0; i < 4; ++i)
            {
                auto cell = juce::Rectangle<int> (area.getX() + (i % 2) * (area.getWidth() / 2 + 3), area.getY() + (i / 2) * 31, area.getWidth() / 2 - 3, 26);
                choices[static_cast<std::size_t> (i)]->caption = juce::String (i + 1);
                choices[static_cast<std::size_t> (i)]->captionArea = cell.removeFromLeft (11);
                choices[static_cast<std::size_t> (i)]->combo->setBounds (cell);
            }
            return;
        }
        if (choices.size() == 2)
        {
            // Duas linhas com o nome à esquerda (Chop, Halo).
            for (int i = 0; i < 2; ++i)
            {
                auto row = juce::Rectangle<int> (area.getX(), area.getY() + i * 31, area.getWidth(), 26);
                auto& c = *choices[static_cast<std::size_t> (i)];
                c.captionArea = row.removeFromLeft (51);
                if (c.combo != nullptr)
                    c.combo->setBounds (row);
                else
                    layoutButtons (c, row, static_cast<int> (c.buttons.size()));
            }
            return;
        }
        auto& c = *choices.front();
        if (index == coro::vocoder || index == coro::grit || index == coro::radio)
        {
            layoutButtons (c, area.withHeight (57), 2);
            return;
        }
        // Uma linha só, com o nome em cima.
        c.captionArea = area.removeFromTop (18).withTrimmedTop (2);
        area.removeFromTop (4);
        layoutButtons (c, area.withHeight (28), static_cast<int> (c.buttons.size()));
    }

    void layoutKnobs (juce::Rectangle<int> r)
    {
        const auto row = [this] (juce::Rectangle<int> area, std::size_t first, std::size_t count, int size) {
            const int w = area.getWidth() / static_cast<int> (count);
            for (std::size_t i = 0; i < count; ++i)
                knobs[first + i]->place (area.removeFromLeft (w), size);
        };
        const int half = r.getHeight() / 2;
        auto top = r.removeFromTop (half);
        switch (knobs.size())
        {
            case 2: row (top.withHeight (2 * half), 0, 2, 74); break;       // Reverse
            case 3: row (top, 0, 1, 68); row (r, 1, 2, 58); break;          // o principal, maior, em cima
            case 5: row (top, 0, 3, 52); row (r, 3, 2, 52); break;          // Halo
            default: row (top, 0, 2, 58); row (r, 2, 2, 58); break;
        }
    }

    juce::Colour bodyColour() const
    {
        const auto c = moduleColour (oficina, index);
        return power.getToggleState() ? c : c.interpolatedWith (juce::Colour (0xff2b2621), 0.72f);
    }

    juce::Colour inkColour() const
    {
        const bool on = power.getToggleState();
        if (skinIndex == estudio)
            return on ? palette (estudio).text : juce::Colour (0xffb8b3aa);
        if (skinIndex == tweed)
            return tweedInk;
        return on ? inkFor (bodyColour()) : juce::Colour (0xffd6ccbe);
    }

    // O Halo escuro não tem brilho: o botão Shimmer fica apagado.
    void updateShimmer()
    {
        if (index != coro::halo || choices.empty() || knobs.size() < 3)
            return;
        const bool used = ! choices.front()->buttons[coro::haloDark]->getToggleState();
        knobs[2]->slider.setEnabled (used);
        if (! used)
            knobs[2]->setAlpha (0.25f);
        else
            knobs[2]->setAlpha (power.getToggleState() ? 1.0f : 0.6f);
    }

    void applyColours()
    {
        const bool on = power.getToggleState();
        const auto ink = inkColour();
        const auto accent = moduleColour (skinIndex, index);

        juce::Colour base, text, onFill, onText;
        if (skinIndex == estudio)
        {
            base = juce::Colour (0xff0c0d0e); text = juce::Colour (0xffb0aba3); onFill = ledAmber; onText = juce::Colour (0xff141414);
        }
        else if (skinIndex == tweed)
        {
            base = juce::Colour (0xffd9ccb0); text = juce::Colour (0xff3a2a22); onFill = accent; onText = tweedCream;
        }
        else
        {
            base = juce::Colours::black.withAlpha (0.24f); text = ink.withAlpha (0.92f); onFill = juce::Colour (0xff1b1714); onText = cream;
        }

        for (auto& c : choices)
        {
            for (auto& b : c->buttons)
            {
                b->setColour (juce::TextButton::buttonColourId, base);
                b->setColour (juce::TextButton::buttonOnColourId, onFill);
                b->setColour (juce::TextButton::textColourOffId, text);
                b->setColour (juce::TextButton::textColourOnId, onText);
                b->setAlpha (on ? 1.0f : 0.75f);
            }
            if (c->combo != nullptr)
            {
                c->combo->setColour (juce::ComboBox::backgroundColourId, base);
                c->combo->setColour (juce::ComboBox::outlineColourId, text.withAlpha (0.35f));
                c->combo->setColour (juce::ComboBox::textColourId, text);
                c->combo->setColour (juce::ComboBox::arrowColourId, text);
                c->combo->setAlpha (on ? 1.0f : 0.75f);
            }
        }
        for (auto& k : knobs)
        {
            k->style (ink, skinIndex == estudio ? (on ? ledAmber : ledAmber.withSaturation (0.35f)) : ink.withMultipliedAlpha (0.85f), false);
            k->setAlpha (on ? 1.0f : 0.6f);
        }
        updateShimmer();
        repaint();
    }

    juce::AudioProcessorValueTreeState& state;
    const int index;
    const CoroModule& def;
    int skinIndex = oficina;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    PowerSwitch power;
    std::unique_ptr<juce::ParameterAttachment> powerAttachment;
    juce::Rectangle<int> titleArea;
};

//==============================================================================
// Visor da afinação: nota cantada, desvio em cents, nota de destino e as notas do tom.
class PitchVisor final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PitchVisor() { setTooltip ("Left: the note you sing. Center: how far you are from that note. Right: the note that comes out. Keys: the notes of your song key."); }

    int skinIndex = oficina;

    void update (float detectedHz, float targetHz, int newKey, int newScale)
    {
        const bool voiced = detectedHz > 20.0f;
        if (voiced)
        {
            const float note = toNote (detectedHz), goal = targetHz > 20.0f ? toNote (targetHz) : note;
            const bool jump = hold <= 0.0f || std::abs (note - sung) > 0.8f;
            sung = jump ? note : sung + 0.35f * (note - sung);
            out = hold <= 0.0f || std::abs (goal - out) > 0.8f ? goal : out + 0.35f * (goal - out);
            hold = 1.0f;
        }
        else if (hold > 0.0f)
            hold = juce::jmax (0.0f, hold - 0.05f); // a última nota some aos poucos
        else if (newKey == key && newScale == scale)
            return;
        key = newKey;
        scale = newScale;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = palette (skinIndex);
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (visorBack.brighter (0.10f), 0, b.getY(), visorBack, 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (skinIndex == estudio ? juce::Colour (0xff4a4c4e) : gold.withAlpha (0.55f));
        g.drawRoundedRectangle (b, 6.0f, 1.2f);

        const auto accent = p.accent;
        const auto dim = juce::Colour (0xffa8a096);
        const bool active = hold > 0.0f;
        const float alpha = active ? 0.35f + 0.65f * hold : 1.0f;
        auto r = b.reduced (12.0f, 8.0f);

        const auto noteBlock = [&] (juce::Rectangle<float> area, const char* caption, float note, juce::Colour colour) {
            g.setColour (dim);
            g.setFont (smallCaps (9.5f, 0.14f));
            g.drawText (caption, area.removeFromTop (14.0f), juce::Justification::centred);
            g.setColour (active ? colour.withAlpha (alpha) : dim.withAlpha (0.5f));
            g.setFont (juce::Font (juce::FontOptions (sans(), 38.0f, juce::Font::bold)));
            g.drawText (active ? noteName (note) : juce::String::fromUTF8 ("\xe2\x80\x93"), area.removeFromTop (46.0f), juce::Justification::centred);
            g.setColour (dim);
            g.setFont (monoFont (11.0f));
            g.drawText (active ? juce::String (440.0 * std::pow (2.0, (static_cast<double> (note) - 69.0) / 12.0), 1) + " Hz" : juce::String ("no signal"),
                        area.removeFromTop (14.0f), juce::Justification::centred);
        };
        noteBlock (r.removeFromLeft (92.0f), "YOU SING", sung, juce::Colour (0xfff2ede2));

        // Régua de cents.
        auto keys = r.removeFromRight (196.0f);
        noteBlock (r.removeFromRight (92.0f), "COMES OUT", out, accent);
        auto meter = r.reduced (10.0f, 0.0f);
        const float cents = 100.0f * (sung - std::round (sung));
        const bool inTune = std::abs (cents) < 8.0f;
        const auto good = juce::Colour (0xff7fd08a);
        g.setColour (dim);
        g.setFont (smallCaps (9.5f, 0.14f));
        g.drawText ("TUNING", meter.removeFromTop (14.0f), juce::Justification::centred);
        auto text = meter.removeFromBottom (18.0f);
        const auto scaleArea = meter.reduced (4.0f, 6.0f);
        for (int i = -10; i <= 10; ++i)
        {
            const float x = scaleArea.getCentreX() + static_cast<float> (i) * scaleArea.getWidth() / 20.0f;
            const float h = i == 0 ? 1.0f : (i % 5 == 0 ? 0.65f : 0.38f);
            g.setColour (i == 0 ? good : dim.withAlpha (i % 5 == 0 ? 0.8f : 0.45f));
            g.drawLine (x, scaleArea.getCentreY() - 0.5f * h * scaleArea.getHeight(), x, scaleArea.getCentreY() + 0.5f * h * scaleArea.getHeight(), i == 0 ? 2.0f : 1.0f);
        }
        if (active)
        {
            const float x = scaleArea.getCentreX() + juce::jlimit (-50.0f, 50.0f, cents) * scaleArea.getWidth() / 100.0f;
            g.setColour ((inTune ? good : accent).withAlpha (alpha));
            g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, scaleArea.getHeight() + 6.0f).withCentre ({ x, scaleArea.getCentreY() }), 2.5f);
        }
        g.setColour (active ? (inTune ? good : accent).withAlpha (alpha) : dim);
        g.setFont (juce::Font (juce::FontOptions (sans(), 12.0f, juce::Font::bold)));
        const int rounded = juce::roundToInt (cents);
        g.drawText (! active ? juce::String ("Sing to see the note")
                             : (inTune ? juce::String ("In tune") : juce::String (std::abs (rounded)) + (rounded > 0 ? " cents sharp" : " cents flat")),
                    text, juce::Justification::centred);

        paintKeys (g, keys.withTrimmedLeft (10.0f), accent, dim);
    }

private:
    static float toNote (float hz) { return 69.0f + 12.0f * std::log2 (hz / 440.0f); }

    static juce::String noteName (float note)
    {
        static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int n = juce::roundToInt (note);
        return juce::String (names[((n % 12) + 12) % 12]) + juce::String (static_cast<int> (std::floor (n / 12.0)) - 1);
    }

    bool inScale (int note) const
    {
        static const int masks[coro::numScales] {
            0b101010110101, 0b010110101101, 0b100110101101, 0b001010010101, 0b010010101001, 0b111111111111 }; // bit 0 = tônica
        return ((masks[juce::jlimit (0, coro::numScales - 1, scale)] >> ((note - key + 12) % 12)) & 1) != 0;
    }

    void paintKeys (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour accent, juce::Colour dim)
    {
        g.setColour (dim);
        g.setFont (smallCaps (9.5f, 0.14f));
        g.drawText ("NOTES IN KEY", area.removeFromTop (14.0f), juce::Justification::centred);
        area = area.withTrimmedTop (4.0f).withTrimmedBottom (2.0f);
        const int target = hold > 0.0f ? ((juce::roundToInt (out) % 12) + 12) % 12 : -1;
        static const int white[] { 0, 2, 4, 5, 7, 9, 11 };
        static const std::pair<int, float> black[] { { 1, 1.0f }, { 3, 2.0f }, { 6, 4.0f }, { 8, 5.0f }, { 10, 6.0f } };
        const float w = area.getWidth() / 7.0f;
        const auto key1 = [&] (juce::Rectangle<float> k, int note, juce::Colour body) {
            const bool used = inScale (note);
            g.setColour (note == target ? accent : (used ? body : body.interpolatedWith (visorBack, 0.72f)));
            g.fillRoundedRectangle (k, 2.5f);
            g.setColour (visorBack);
            g.drawRoundedRectangle (k, 2.5f, 1.2f);
            if (used)
            {
                g.setColour (note == target ? juce::Colour (0xff1b1714) : accent.darker (0.15f));
                g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ k.getCentreX(), k.getBottom() - 8.0f }));
            }
        };
        for (int i = 0; i < 7; ++i)
            key1 ({ area.getX() + static_cast<float> (i) * w, area.getY(), w, area.getHeight() }, white[i], juce::Colour (0xffe9e4d8));
        for (const auto& [note, x] : black)
            key1 ({ area.getX() + x * w - 0.32f * w, area.getY(), 0.64f * w, area.getHeight() * 0.6f }, note, juce::Colour (0xff5c564e));
    }

    float sung = 69.0f, out = 69.0f, hold = 0.0f;
    int key = -1, scale = -1;
};

//==============================================================================
class Meters final : public juce::Component
{
public:
    int skinIndex = oficina;

    void update (float in, float out)
    {
        // Balística simples: subida instantânea, queda suave.
        const float oldIn = inLevel, oldOut = outLevel;
        inLevel = juce::jmax (in, inLevel * 0.86f);
        outLevel = juce::jmax (out, outLevel * 0.86f);
        if (std::abs (oldIn - inLevel) + std::abs (oldOut - outLevel) > 1.0e-5f)
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = palette (skinIndex);
        const std::pair<const char*, float> meters[] { { "IN", inLevel }, { "OUT", outLevel } };
        auto r = getLocalBounds().toFloat();

        if (skinIndex == estudio)
        {
            const float w = (r.getWidth() - 8.0f) / 2.0f;
            for (const auto& [label, level] : meters)
            {
                const auto m = r.removeFromLeft (w);
                r.removeFromLeft (8.0f);
                g.setColour (juce::Colour (0xffefe3c2));
                g.fillRoundedRectangle (m, 3.0f);
                g.setColour (juce::Colour (0xff6b5a3a));
                g.drawRoundedRectangle (m.reduced (0.5f), 3.0f, 1.0f);
                g.setColour (juce::Colour (0xff3a3026));
                g.setFont (smallCaps (9.0f, 0.12f));
                g.drawText (label, m.reduced (5.0f, 3.0f), juce::Justification::topLeft);
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (m.toNearestInt());
                const auto pivot = juce::Point<float> (m.getCentreX(), m.getBottom() + 8.0f);
                const float len = m.getHeight() + 2.0f;
                juce::Path arc;
                arc.addCentredArc (pivot.x, pivot.y, len - 8.0f, len - 8.0f, 0.0f, -0.7f, 0.7f, true);
                g.strokePath (arc, juce::PathStrokeType (1.0f));
                const float a = -0.7f + 1.4f * toPos (level);
                g.setColour (juce::Colour (0xff1a1a1a));
                g.drawLine (pivot.x, pivot.y, pivot.x + len * std::sin (a), pivot.y - len * std::cos (a), 1.4f);
            }
            return;
        }

        r = r.withSizeKeepingCentre (r.getWidth(), 30.0f);
        for (const auto& [label, level] : meters)
        {
            auto row = r.removeFromTop (15.0f);
            g.setColour (p.dim.brighter (0.2f));
            g.setFont (smallCaps (9.5f, 0.12f));
            g.drawText (label, row.removeFromLeft (30.0f), juce::Justification::centredLeft);
            const auto bar = row.reduced (0.0f, 4.0f);
            g.setColour (juce::Colour (0xff070605));
            g.fillRoundedRectangle (bar, 2.5f);
            g.setColour (p.dim.withAlpha (0.35f));
            g.drawRoundedRectangle (bar, 2.5f, 0.8f);
            const float pos = toPos (level);
            if (pos > 0.01f)
            {
                juce::ColourGradient grad (juce::Colour (0xff6fb857), bar.getX(), 0, juce::Colour (0xffe8463a), bar.getRight(), 0, false);
                grad.addColour (0.75, juce::Colour (0xffe2b65c));
                g.setGradientFill (grad);
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * pos), 2.5f);
            }
        }
    }

private:
    static float toPos (float peak)
    {
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -60.0f) + 60.0f) / 63.0f);
    }

    float inLevel = 0.0f, outLevel = 0.0f;
};
} // namespace

//==============================================================================
class CoroEditor::Content final : public juce::Component
{
public:
    explicit Content (CoroProcessor& p) : processor (p)
    {
        setLookAndFeel (&lookAndFeel);

        for (int m = 0; m < coro::numEffects; ++m)
        {
            views[static_cast<std::size_t> (m)] = std::make_unique<ModuleView> (processor.state, m);
            addAndMakeVisible (*views[static_cast<std::size_t> (m)]);
        }

        presetButton.setTitle ("Preset");
        presetButton.setTooltip ("Choose a sound. The asterisk means you changed it.");
        presetButton.onClick = [this] { showPresetMenu(); };
        addAndMakeVisible (presetButton);
        previous.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9"));
        next.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xba"));
        previous.setTitle ("Previous preset");
        next.setTitle ("Next preset");
        previous.setTooltip ("Previous preset");
        next.setTooltip ("Next preset");
        previous.onClick = [this] { stepPreset (-1); };
        next.onClick = [this] { stepPreset (1); };
        for (auto* b : { &previous, &next })
        {
            b->getProperties().set ("kind", "arrow");
            addAndMakeVisible (*b);
        }

        const auto& globals = corodef::globals();
        const auto attachBox = [this] (juce::ComboBox& box, const CoroControl& c) {
            box.addItemList (c.spec.choiceList(), 1);
            box.setTitle (utf8 (c.spec.name));
            box.setTooltip (utf8 (c.tip));
            addAndMakeVisible (box);
            return std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.state, c.spec.id, box);
        };
        keyAttachment = attachBox (keyBox, globals[0]);
        scaleAttachment = attachBox (scaleBox, globals[1]);
        findKeyButton.setTitle ("Find key");
        findKeyButton.setTooltip ("Press it and sing or play your track. Choir listens for a while and sets Key and Scale for you.");
        findKeyButton.onClick = [this] { findKeyClicked(); };
        addAndMakeVisible (findKeyButton);
        mixKnob.attach (*this, processor.state, "mix", globals[2]);
        outputKnob.attach (*this, processor.state, "output", globals[3]);

        for (int s = 0; s < numSkins; ++s)
            layoutBox.addItem (utf8 (skinName (s)), s + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.setTooltip ("Look of this window. The sound does not change.");
        layoutBox.onChange = [this] {
            storeSkin (processor.state, layoutBox.getSelectedId() - 1);
            applySkin();
        };
        addAndMakeVisible (layoutBox);

        bypassButton.getProperties().set ("kind", "pill");
        bypassButton.setClickingTogglesState (true);
        bypassButton.setTooltip ("Hear the original voice, without any effect");
        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, "bypass", bypassButton);
        addAndMakeVisible (bypassButton);

        addAndMakeVisible (visor);
        addAndMakeVisible (meters);
        setSize (W, H);
        applySkin();
        refreshPreset();
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void poll()
    {
        if (loadSkin (processor.state) != skinIndex)
            applySkin();
        meters.update (processor.takeInputPeak(), processor.takeOutputPeak());
        visor.update (processor.getDetectedHz(), processor.getTargetHz(), keyBox.getSelectedId() - 1, scaleBox.getSelectedId() - 1);
        pollKeyFinder();
        if (++ticks % 6 == 0)
            refreshPreset();
    }

    void resized() override
    {
        // Cabeçalho.
        previous.setBounds (286, 17, 26, 26);
        presetButton.setBounds (318, 12, 286, 36);
        next.setBounds (610, 17, 26, 26);
        meters.setBounds (680, 8, 196, headerH - 16);
        layoutBox.setBounds (970, 16, 136, 28);
        bypassButton.setBounds (W - 28 - 112, 16, 112, 28);

        // Faixa: tom da música | visor | mix e volume.
        strip = { sideMargin(), stripY, W - 2 * sideMargin(), stripH };
        auto r = strip.reduced (skinIndex == tweed ? 26 : 22, skinIndex == tweed ? 12 : 10);
        keyArea = r.removeFromLeft (236);
        keyArea = keyArea.withSizeKeepingCentre (keyArea.getWidth(), 80);
        findKeyButton.setBounds (keyArea.getRight() - 96, keyArea.getY() - 3, 96, 19);
        auto rows = keyArea.withTrimmedTop (20);
        keyBox.setBounds (rows.removeFromTop (27).withTrimmedLeft (52));
        rows.removeFromTop (6);
        scaleBox.setBounds (rows.removeFromTop (27).withTrimmedLeft (52));
        auto right = r.removeFromRight (190);
        mixKnob.place (right.removeFromLeft (95), 54);
        outputKnob.place (right, 54);
        r.removeFromRight (14);
        r.removeFromLeft (26);
        visor.setBounds (r.expanded (0, skinIndex == tweed ? 2 : 3));

        // Módulos em 5 x 2, na ordem do sinal.
        const int pad = skinIndex == oficina ? 12 : 0;
        board = { sideMargin(), gridY, W - 2 * sideMargin(), H - gridY - footerH - 4 };
        const auto grid = board.reduced (pad, pad);
        constexpr int gap = 10;
        const int w = (grid.getWidth() - 4 * gap) / 5, h = (grid.getHeight() - gap) / 2;
        for (int m = 0; m < coro::numEffects; ++m)
            views[static_cast<std::size_t> (m)]->setBounds (grid.getX() + (m % 5) * (w + gap), grid.getY() + (m / 5) * (h + gap), w, h);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = palette (skinIndex);
        g.fillAll (p.background);
        if (skinIndex == tweed)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2820), W * 0.5f, 0.0f, p.background, W * 0.5f, H * 0.7f, true));
            g.fillAll();
        }
        paintHeader (g);
        if (g.clipRegionIntersects (strip.expanded (6)))
            paintStrip (g);
        if (skinIndex == oficina && g.clipRegionIntersects (board.expanded (8)))
            paintWood (g, board.toFloat());

        g.setColour (p.dim);
        g.setFont (smallCaps (9.5f, 0.14f));
        g.drawText (juce::String::fromUTF8 ("SIGNAL FLOWS FROM 1 TO 10  \xc2\xb7  CLICK A MODULE NAME TO TURN IT ON OR OFF  \xc2\xb7  DOUBLE-CLICK A KNOB TO RESET"),
                    juce::Rectangle<int> (sideMargin(), H - footerH, W - 2 * sideMargin() - 14, footerH - 4), juce::Justification::centred);
    }

private:
    int sideMargin() const { return skinIndex == tweed ? 28 : 20; }

    // Procura do tom: ouvir -> aplicar o melhor palpite -> "Next guess" troca pelos seguintes,
    // porque uma melodia de poucas notas cabe em mais de um tom.
    void findKeyClicked()
    {
        auto& finder = processor.getKeyFinder();
        if (finder.isListening())
        {
            finder.stop();
            guess = -1;
        }
        else if (guess >= 0 && guess < 3)
            applyGuess (guess + 1);
        else
        {
            guess = -1;
            finder.start();
        }
        pollKeyFinder();
    }

    void applyGuess (int index)
    {
        guess = index;
        guessTicks = 0;
        const auto found = processor.getKeyFinder().guesses()[static_cast<std::size_t> (index)];
        for (const auto& [id, value] : { std::pair<const char*, int> { "key", found.key }, { "scale", found.scale } })
            if (auto* param = processor.state.getParameter (id))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (value)));
                param->endChangeGesture();
            }
    }

    void pollKeyFinder()
    {
        auto& finder = processor.getKeyFinder();
        if (finder.isListening() && finder.progress() >= 1.0)
        {
            finder.stop();
            applyGuess (0);
        }
        if (guess >= 0 && ++guessTicks > 30 * 30)
            guess = -1; // depois de meio minuto o botão volta ao começo
        const auto text = finder.isListening() ? "Sing... " + juce::String (juce::roundToInt (100.0 * finder.progress())) + "%"
                        : guess >= 0 && guess < 3 ? juce::String ("Next guess")
                                                  : juce::String ("Find key");
        if (findKeyButton.getButtonText() != text)
            findKeyButton.setButtonText (text);
    }

    void applySkin()
    {
        skinIndex = loadSkin (processor.state);
        lookAndFeel.setSkin (skinIndex);
        const auto& p = palette (skinIndex);
        lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0f0d0b));
        lookAndFeel.setColour (juce::TooltipWindow::textColourId, cream);
        lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, p.accent.withAlpha (0.6f));

        layoutBox.setSelectedId (skinIndex + 1, juce::dontSendNotification);
        styleLayoutBox (layoutBox, skinIndex);
        presetButton.skinIndex = visor.skinIndex = meters.skinIndex = skinIndex;

        bypassButton.setColour (juce::TextButton::buttonColourId, skinIndex == estudio ? juce::Colour (0xff0a0a0a) : p.header.brighter (0.25f));
        bypassButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffd8402c));
        bypassButton.setColour (juce::TextButton::textColourOffId, p.text.withAlpha (0.85f));
        bypassButton.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

        // Painel da faixa: dourado (Workshop), aço (Studio) ou cromado (Tweed).
        const bool dark = skinIndex == estudio;
        const auto ink = dark ? p.text : juce::Colour (0xff2a2117);
        for (auto* box : { &keyBox, &scaleBox })
        {
            box->setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff14110f));
            box->setColour (juce::ComboBox::outlineColourId, dark ? juce::Colour (0xff4a4c4e) : juce::Colour (0xff4a3a24));
            box->setColour (juce::ComboBox::textColourId, p.accent);
            box->setColour (juce::ComboBox::arrowColourId, p.accent);
        }
        findKeyButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff14110f));
        findKeyButton.setColour (juce::TextButton::textColourOffId, p.accent);
        for (auto* k : { &mixKnob, &outputKnob })
            k->style (ink, dark ? ledAmber : ink, skinIndex == oficina);

        for (auto& v : views)
            v->setLook (skinIndex);
        resized();
        repaint();
        for (auto* c : getChildren())
            c->repaint();
    }

    void refreshPreset()
    {
        const int index = coropresets::current (processor.state);
        const auto& preset = coropresets::list()[static_cast<std::size_t> (index)];
        const auto name = utf8 (preset.name), category = utf8 (preset.category);
        const bool modified = coropresets::isModified (processor.state, index);
        if (name == presetButton.text && category == presetButton.category && modified == presetButton.modified)
            return;
        presetButton.text = name;
        presetButton.category = category;
        presetButton.modified = modified;
        presetButton.repaint();
    }

    void choosePreset (int index)
    {
        coropresets::apply (processor.state, index);
        refreshPreset();
    }

    void stepPreset (int direction)
    {
        const int n = static_cast<int> (coropresets::list().size());
        choosePreset ((coropresets::current (processor.state) + direction + n) % n);
    }

    void showPresetMenu()
    {
        const auto& all = coropresets::list();
        const int now = coropresets::current (processor.state);
        juce::PopupMenu menu;
        menu.setLookAndFeel (&lookAndFeel);
        for (std::size_t i = 0; i < all.size();)
        {
            const juce::String category = utf8 (all[i].category);
            juce::PopupMenu sub;
            bool hasCurrent = false;
            for (; i < all.size() && category == utf8 (all[i].category); ++i)
            {
                const bool ticked = static_cast<int> (i) == now;
                hasCurrent = hasCurrent || ticked;
                sub.addItem (static_cast<int> (i) + 1, utf8 (all[i].name), true, ticked);
            }
            menu.addSubMenu (category, sub, true, nullptr, hasCurrent);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withMinimumWidth (presetButton.getWidth()),
                            [safe = juce::Component::SafePointer<Content> (this)] (int result) {
                                if (safe != nullptr && result > 0)
                                    safe->choosePreset (result - 1);
                            });
    }

    void paintHeader (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto header = juce::Rectangle<int> (0, 0, W, headerH);
        if (skinIndex == estudio)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2c2e), 0, 0, juce::Colour (0xff1b1c1d), 0, headerH, false));
            g.fillRect (header);
            g.setColour (juce::Colours::black);
            g.drawHorizontalLine (headerH - 1, 0, W);
        }
        else if (skinIndex == oficina)
        {
            g.setColour (p.header);
            g.fillRect (header);
        }

        const auto title = skinIndex == tweed ? juce::String ("Choir") : juce::String ("CHOIR");
        const auto f = titleFont (skinIndex, skinIndex == tweed ? 34.0f : 30.0f);
        g.setColour (p.accent);
        g.setFont (f);
        g.drawText (title, 28, 0, 200, headerH, juce::Justification::centredLeft);
        const int tw = juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, title));
        g.setColour (p.dim);
        g.setFont (smallCaps (10.5f, 0.2f));
        g.drawText ("VOCAL EFFECTS", 28 + tw + 16, 0, 140, headerH, juce::Justification::centredLeft);
        g.setFont (smallCaps (10.0f, 0.18f));
        g.drawText ("LAYOUT", 890, 16, 72, 28, juce::Justification::centredRight);
    }

    void paintStrip (juce::Graphics& g)
    {
        const auto b = strip.toFloat();
        juce::Colour ink { 0xff2a2117 };
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 9.0f);

        if (skinIndex == estudio)
        {
            drawBrushed (g, b, 41, true);
            ink = palette (estudio).text;
        }
        else
        {
            auto plate = b.reduced (6.0f);
            if (skinIndex == tweed)
            {
                g.setColour (juce::Colour (0xffcfb27a));
                g.fillRoundedRectangle (b, 10.0f);
                juce::Graphics::ScopedSaveState s (g);
                juce::Path clip;
                clip.addRoundedRectangle (b, 10.0f);
                g.reduceClipRegion (clip);
                for (float x = b.getX() - b.getHeight(); x < b.getRight(); x += 5.0f)
                {
                    g.setColour (juce::Colour (0x33704a1e));
                    g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.6f);
                }
            }
            else
            {
                g.setColour (juce::Colour (0xff141210));
                g.fillRoundedRectangle (b, 9.0f);
            }
            g.setColour (skinIndex == tweed ? juce::Colour (0xff4a3020) : gold.withAlpha (0.85f));
            g.drawRoundedRectangle (skinIndex == tweed ? b : b.reduced (2.5f), 8.0f, skinIndex == tweed ? 2.5f : 1.4f);
            if (skinIndex == tweed)
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f7f5), 0, plate.getY(), juce::Colour (0xffb9b9b5), 0, plate.getBottom(), false));
            else
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6d29a), 0, plate.getY(), juce::Colour (0xffb59a5c), 0, plate.getBottom(), false));
            g.fillRoundedRectangle (plate, 5.0f);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.drawRoundedRectangle (plate, 5.0f, 1.0f);
        }

        g.setColour (ink);
        g.setFont (smallCaps (10.5f, 0.12f));
        g.drawText ("YOUR SONG IS IN", keyArea.withHeight (16), juce::Justification::centredLeft);
        g.setFont (smallCaps (10.0f, 0.1f));
        g.drawText ("KEY", keyBox.getBounds().withX (keyArea.getX()).withWidth (50), juce::Justification::centredLeft);
        g.drawText ("SCALE", scaleBox.getBounds().withX (keyArea.getX()).withWidth (50), juce::Justification::centredLeft);
    }

    CoroProcessor& processor;
    SkinLookAndFeel lookAndFeel;
    std::array<std::unique_ptr<ModuleView>, coro::numEffects> views;
    PresetButton presetButton;
    juce::TextButton previous, next, bypassButton { "Bypass" }, findKeyButton { "Find key" };
    juce::ComboBox layoutBox, keyBox, scaleBox;
    Knob mixKnob, outputKnob;
    PitchVisor visor;
    Meters meters;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAttachment, scaleAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
    juce::TooltipWindow tooltips { this, 600 };
    juce::Rectangle<int> strip, keyArea, board;
    int skinIndex = -1, ticks = 0, guess = -1, guessTicks = 0;
};

//==============================================================================
CoroEditor::CoroEditor (CoroProcessor& p)
    : AudioProcessorEditor (p), content (std::make_unique<Content> (p))
{
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (logicalWidth * 6 / 10, logicalHeight * 6 / 10, logicalWidth * 3 / 2, logicalHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (logicalWidth) / logicalHeight);
    setSize (logicalWidth * 85 / 100, logicalHeight * 85 / 100);
    startTimerHz (30);
}

CoroEditor::~CoroEditor() = default;

void CoroEditor::resized()
{
    content->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (logicalWidth)));
}

void CoroEditor::timerCallback()
{
    content->poll();
}

juce::AudioProcessorEditor* CoroProcessor::createEditor()
{
    return new CoroEditor (*this);
}
