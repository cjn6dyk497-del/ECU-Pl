#include "PedalView.h"

using namespace skin;

namespace
{
const juce::Colour cream { 0xffefe6da };
const juce::Colour tweedCream { 0xffefe4cc };
const juce::Colour tweedInk { 0xff2a1c15 };
const juce::Colour burgundy { 0xff7a1f2b };
const juce::Colour gold { 0xffd8c38a };
const juce::Colour ledRed { 0xffff4a2e };
const juce::Colour ledAmber { 0xffffb347 };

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
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.55f), c.x, c.y, colour.withAlpha (0.0f), c.x + r * 3.0f, c.y, true));
        g.fillEllipse (c.x - r * 3.0f, c.y - r * 3.0f, r * 6.0f, r * 6.0f);
    }
    g.setColour (on ? colour : colour.darker (0.85f).withSaturation (0.3f));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.15f));
    g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.6f, r * 0.5f);
}

// Textura martelada: pequenas manchas claras e escuras, sempre iguais para o mesmo pedal.
void drawHammered (juce::Graphics& g, juce::Rectangle<float> r, int seed)
{
    juce::Random rnd (seed * 7919 + 13);
    const int count = static_cast<int> (r.getWidth() * r.getHeight() / 140.0f);
    for (int i = 0; i < count; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * r.getWidth();
        const float y = r.getY() + rnd.nextFloat() * r.getHeight();
        const float s = 2.0f + rnd.nextFloat() * 5.0f;
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.035f + rnd.nextFloat() * 0.03f));
        g.fillEllipse (x, y, s, s * 0.8f);
    }
}
} // namespace

//==============================================================================
void Footswitch::paintButton (juce::Graphics& g, bool over, bool down)
{
    const bool on = getToggleState();
    auto r = getLocalBounds().toFloat();

    if (skinIndex == estudio)
    {
        // Chave de alavanca com LED âmbar.
        const auto& p = palette (estudio);
        auto col = r.withSizeKeepingCentre (28.0f, r.getHeight());
        drawLed (g, { col.getCentreX(), col.getY() + 7.0f }, 4.0f, ledAmber, on);
        auto plate = juce::Rectangle<float> (col.getCentreX() - 9.0f, col.getY() + 18.0f, 18.0f, 30.0f);
        g.setColour (juce::Colour (0xff0d0e0f));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (juce::Colour (0xff4a4c4e));
        g.drawRoundedRectangle (plate, 4.0f, 1.0f);
        const float leverY = on ? plate.getY() + 3.0f : plate.getCentreY() + 1.0f;
        auto lever = juce::Rectangle<float> (plate.getCentreX() - 4.0f, leverY, 8.0f, plate.getHeight() * 0.5f - 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0efec), lever.getX(), 0, juce::Colour (0xff8d8c88), lever.getRight(), 0, false));
        g.fillRoundedRectangle (lever, 3.5f);
        g.setColour (p.dim);
        g.setFont (smallCaps (9.0f));
        g.drawText (on ? "ON" : "OFF", juce::Rectangle<float> (r.getX(), plate.getBottom() + 3.0f, r.getWidth(), 12.0f),
                    juce::Justification::centred);
        return;
    }

    // Chave de pisar cromada.
    const float d = juce::jmin (r.getHeight() - 6.0f, 46.0f);
    const float totalW = compact ? d : d + 118.0f;
    auto area = r.withSizeKeepingCentre (totalW, d);
    auto knob = area.removeFromLeft (d);
    const auto c = knob.getCentre();

    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (knob.translated (0.0f, 3.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f4f2), c.x - d * 0.3f, c.y - d * 0.4f,
                                             juce::Colour (0xff7c7b78), c.x + d * 0.4f, c.y + d * 0.5f, true));
    g.fillEllipse (knob);
    auto inner = knob.reduced (d * 0.17f).translated (0.0f, down ? 1.0f : 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d8d4), inner.getX(), inner.getY(),
                                             juce::Colour (0xff9c9b97), inner.getRight(), inner.getBottom(), false));
    g.fillEllipse (inner);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (knob, 1.0f);
    if (over)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillEllipse (knob);
    }

    if (compact)
        return;

    const auto ink = findColour (juce::Label::textColourId);
    area.removeFromLeft (12.0f);
    drawLed (g, { area.getX() + 5.0f, area.getCentreY() }, 4.5f, ledRed, on);
    g.setColour (ink);
    g.setFont (smallCaps (11.0f));
    g.drawText (on ? "ON" : "BYPASS", area.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
}

//==============================================================================
PedalView::PedalView (juce::AudioProcessorValueTreeState& state, const PedalInfo& pedalInfo, const juce::String& idPrefix,
                      const juce::String& powerParamId, bool powerIsBypass)
    : info (pedalInfo), pedal (pedalInfo.index)
{
    for (const auto& spec : *info.specs)
    {
        const auto id = idPrefix + spec.id;
        if (spec.isChoice())
        {
            auto c = std::make_unique<Choice>();
            c->caption = upper (utf8 (spec.label));
            const auto names = spec.choiceList();
            if (names.size() <= 3)
            {
                for (int i = 0; i < names.size(); ++i)
                {
                    auto b = std::make_unique<juce::TextButton> (names[i]);
                    b->getProperties().set ("kind", "pill");
                    b->setTitle (utf8 (spec.name) + ": " + names[i]);
                    b->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0)
                                          | (i < names.size() - 1 ? juce::Button::ConnectedOnRight : 0));
                    b->onClick = [cp = c.get(), i] { cp->attachment->setValueAsCompleteGesture (static_cast<float> (i)); };
                    addAndMakeVisible (*b);
                    c->buttons.push_back (std::move (b));
                }
                auto* param = state.getParameter (id);
                c->attachment = std::make_unique<juce::ParameterAttachment> (*param, [cp = c.get()] (float v) {
                    const int index = juce::roundToInt (v);
                    for (int i = 0; i < static_cast<int> (cp->buttons.size()); ++i)
                        cp->buttons[static_cast<std::size_t> (i)]->setToggleState (i == index, juce::dontSendNotification);
                });
                c->attachment->sendInitialUpdate();
            }
            else
            {
                c->combo = std::make_unique<juce::ComboBox>();
                c->combo->addItemList (names, 1);
                c->combo->setTitle (utf8 (spec.name));
                addAndMakeVisible (*c->combo);
                c->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *c->combo);
            }
            choices.push_back (std::move (c));
            continue;
        }

        auto k = std::make_unique<Knob>();
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->slider.setTitle (utf8 (spec.name));
        k->slider.setRotaryParameters (juce::degreesToRadians (-135.0f) + juce::MathConstants<float>::twoPi,
                                       juce::degreesToRadians (135.0f) + juce::MathConstants<float>::twoPi, true);
        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, k->slider);
        k->slider.setDoubleClickReturnValue (true, spec.defaultValue);
        k->name.setText (upper (utf8 (spec.label)), juce::dontSendNotification);
        k->name.setJustificationType (juce::Justification::centred);
        k->name.setInterceptsMouseClicks (false, false);
        k->value.setJustificationType (juce::Justification::centred);
        k->value.setInterceptsMouseClicks (false, false);
        auto* kp = k.get();
        k->slider.onValueChange = [kp] { kp->value.setText (kp->slider.getTextFromValue (kp->slider.getValue()), juce::dontSendNotification); };
        k->slider.onValueChange();
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->name);
        addAndMakeVisible (k->value);
        knobs.push_back (std::move (k));
    }

    power.setTitle ("Toggle " + utf8 (info.name));
    powerAttachment = std::make_unique<juce::ParameterAttachment> (*state.getParameter (powerParamId), [this, powerIsBypass] (float v) {
        power.setToggleState ((v >= 0.5f) != powerIsBypass, juce::dontSendNotification);
        repaint();
        if (onPowerChanged)
            onPowerChanged();
    });
    power.onClick = [this, powerIsBypass] {
        powerAttachment->setValueAsCompleteGesture (power.getToggleState() != powerIsBypass ? 1.0f : 0.0f);
    };
    powerAttachment->sendInitialUpdate();
    addAndMakeVisible (power);

    for (auto* b : { &moveUp, &moveDown })
    {
        b->getProperties().set ("kind", "arrow");
        addChildComponent (*b);
    }
    moveUp.setTitle ("Move " + utf8 (info.name) + " earlier");
    moveDown.setTitle ("Move " + utf8 (info.name) + " later");
    moveUp.onClick = [this] { if (onMove) onMove (-1); };
    moveDown.onClick = [this] { if (onMove) onMove (1); };
}

PedalView::~PedalView() = default;

void PedalView::setLook (int s, Shape newShape)
{
    skinIndex = s;
    shape = newShape;
    power.skinIndex = s;
    power.compact = false;
    moveUp.setVisible (shape == Shape::rack && onMove != nullptr);
    moveDown.setVisible (shape == Shape::rack && onMove != nullptr);
    applyColours();
    resized();
    repaint();
}

juce::Colour PedalView::bodyColour() const
{
    if (shape == Shape::rack)
        return juce::Colour (0xff2a2c2e);
    if (skinIndex == tweed)
        return tweedCream;
    return palette (skinIndex).pedal[static_cast<std::size_t> (pedal)];
}

juce::Colour PedalView::inkColour() const
{
    if (shape == Shape::rack)
        return palette (estudio).text;
    if (shape == Shape::amp)
        return skinIndex == tweed ? tweedInk : juce::Colour (0xff2a2117);
    if (skinIndex == tweed)
        return tweedInk;
    return inkFor (bodyColour());
}

void PedalView::applyColours()
{
    const auto ink = inkColour();
    const auto& p = palette (skinIndex);
    const auto accent = palette (skinIndex).pedal[static_cast<std::size_t> (pedal)];

    juce::Colour pillBase, pillText, pillOn, pillOnText;
    if (shape == Shape::rack)
    {
        pillBase = juce::Colour (0xff0c0d0e); pillText = p.dim; pillOn = ledAmber; pillOnText = juce::Colour (0xff141414);
    }
    else if (skinIndex == tweed)
    {
        pillBase = shape == Shape::amp ? juce::Colour (0xff2e1f19) : juce::Colour (0xffe2d6bc);
        pillText = shape == Shape::amp ? juce::Colour (0xffe9dcc4) : juce::Colour (0xff3a2a22);
        pillOn = shape == Shape::amp ? burgundy : accent;
        pillOnText = tweedCream;
    }
    else if (shape == Shape::amp)
    {
        pillBase = juce::Colour (0xff0f0d0b); pillText = cream.withAlpha (0.75f); pillOn = cream; pillOnText = juce::Colour (0xff17120e);
    }
    else
    {
        pillBase = juce::Colours::black.withAlpha (0.22f); pillText = ink.withAlpha (0.85f);
        pillOn = juce::Colour (0xff1b1714); pillOnText = cream;
    }

    for (auto& c : choices)
    {
        for (auto& b : c->buttons)
        {
            b->setColour (juce::TextButton::buttonColourId, pillBase);
            b->setColour (juce::TextButton::buttonOnColourId, pillOn);
            b->setColour (juce::TextButton::textColourOffId, pillText);
            b->setColour (juce::TextButton::textColourOnId, pillOnText);
        }
        if (c->combo != nullptr)
        {
            c->combo->setColour (juce::ComboBox::backgroundColourId, pillBase);
            c->combo->setColour (juce::ComboBox::outlineColourId, pillText.withAlpha (0.3f));
            c->combo->setColour (juce::ComboBox::textColourId, pillText);
            c->combo->setColour (juce::ComboBox::arrowColourId, pillText);
        }
    }

    const bool onPanel = shape == Shape::amp && skinIndex == oficina;
    for (auto& k : knobs)
    {
        k->slider.getProperties().set ("onPanel", onPanel);
        k->slider.setColour (juce::Slider::rotarySliderOutlineColourId, ink);
        k->name.setColour (juce::Label::textColourId, ink);
        k->value.setColour (juce::Label::textColourId, ink.withAlpha (0.7f));
        k->name.setFont (smallCaps (shape == Shape::rack ? 10.5f : 10.5f, 0.1f));
        k->value.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::plain)));
        if (shape == Shape::rack)
            k->value.setColour (juce::Label::textColourId, ledAmber.withAlpha (0.85f));
    }

    juce::Colour footInk = ink;
    if (shape == Shape::amp)
        footInk = skinIndex == tweed ? juce::Colour (0xffe9dcc4) : ink;
    power.setColour (juce::Label::textColourId, footInk);
}

//==============================================================================
void PedalView::placeKnob (Knob& k, juce::Rectangle<int> cell, int maxKnob)
{
    const int size = juce::jmax (24, juce::jmin (maxKnob, cell.getWidth() - 6, cell.getHeight() - 28));
    auto knob = cell.removeFromTop (size).withSizeKeepingCentre (size, size);
    k.slider.setBounds (knob);
    k.name.setBounds (cell.removeFromTop (14).expanded (6, 0));
    k.value.setBounds (cell.removeFromTop (13).expanded (6, 0));
}

void PedalView::layoutKnobs (juce::Rectangle<int> area, int columns, int maxKnob)
{
    const int n = static_cast<int> (knobs.size());
    const int rows = (n + columns - 1) / columns;
    const int rowH = juce::jmin (maxKnob + 32, area.getHeight() / juce::jmax (1, rows));
    area = area.withSizeKeepingCentre (area.getWidth(), rowH * rows);
    for (int row = 0; row < rows; ++row)
    {
        auto rowArea = area.removeFromTop (rowH);
        const int inRow = juce::jmin (columns, n - row * columns);
        const int colW = rowArea.getWidth() / columns;
        rowArea = rowArea.withSizeKeepingCentre (colW * inRow, rowH);
        for (int col = 0; col < inRow; ++col)
            placeKnob (*knobs[static_cast<std::size_t> (row * columns + col)], rowArea.removeFromLeft (colW), maxKnob);
    }
}

void PedalView::layoutKnobRow (juce::Rectangle<int> area, int maxKnob)
{
    const int n = juce::jmax (1, static_cast<int> (knobs.size()));
    const int colW = juce::jmin (area.getWidth() / n, maxKnob + 56);
    area = area.withSizeKeepingCentre (colW * n, area.getHeight());
    const int h = juce::jmin (area.getHeight(), maxKnob + 30);
    for (auto& k : knobs)
        placeKnob (*k, area.removeFromLeft (colW).withSizeKeepingCentre (colW, h), maxKnob);
}

void PedalView::layoutChoice (Choice& c, juce::Rectangle<int> area)
{
    if (c.combo != nullptr)
    {
        c.combo->setBounds (area);
        return;
    }
    const int n = static_cast<int> (c.buttons.size());
    const int w = area.getWidth() / juce::jmax (1, n);
    for (auto& b : c.buttons)
        b->setBounds (area.removeFromLeft (w));
}

void PedalView::layoutCard()
{
    auto r = getLocalBounds().reduced (12, 10);
    titleArea = r.removeFromTop (skinIndex == tweed ? 40 : 50);
    if (skinIndex == tweed)
        r.removeFromTop (12);

    for (auto& c : choices)
    {
        auto row = r.removeFromTop (24);
        if (c->combo != nullptr)
            row.removeFromLeft (44); // rótulo "SYNC" desenhado em paint()
        layoutChoice (*c, row);
        r.removeFromTop (6);
    }

    auto foot = r.removeFromBottom (62);
    power.setBounds (foot.withSizeKeepingCentre (juce::jmin (foot.getWidth(), 190), 52));
    const int columns = knobs.size() <= 4 ? 2 : 3;
    layoutKnobs (r.reduced (0, 4), columns, columns == 2 ? 56 : 46);
}

void PedalView::layoutRack()
{
    auto r = getLocalBounds().reduced (10, 8);
    r.removeFromLeft (18); // orelha do rack
    auto arrows = r.removeFromLeft (24);
    moveUp.setBounds (arrows.removeFromTop (arrows.getHeight() / 2).withSizeKeepingCentre (22, 22));
    moveDown.setBounds (arrows.withSizeKeepingCentre (22, 22));
    r.removeFromRight (18);
    titleArea = r.removeFromLeft (170).withTrimmedLeft (10);

    auto choiceArea = r.removeFromLeft (262).reduced (4, 0);
    const int nChoices = static_cast<int> (choices.size());
    const int rowH = 24, gap = 8;
    choiceArea = choiceArea.withSizeKeepingCentre (choiceArea.getWidth(), nChoices * rowH + (nChoices - 1) * gap);
    for (auto& c : choices)
    {
        auto row = choiceArea.removeFromTop (rowH);
        row.removeFromLeft (58); // legenda desenhada em paint()
        layoutChoice (*c, row);
        choiceArea.removeFromTop (gap);
    }

    power.setBounds (r.removeFromRight (64));
    layoutKnobRow (r.reduced (6, 0), 50);
}

void PedalView::layoutAmp()
{
    auto r = getLocalBounds();
    if (skinIndex == tweed)
    {
        auto inner = r.reduced (14);
        panelArea = inner.removeFromTop (juce::jmin (128, inner.getHeight() / 2));
        auto plate = panelArea.reduced (14, 8);
        titleArea = plate.removeFromLeft (150);
        layoutKnobRow (plate, 46);

        inner.removeFromTop (12);
        auto right = inner.removeFromRight (300);
        grilleArea = inner.withTrimmedRight (12);
        auto rows = right.reduced (16, 6);
        auto foot = rows.removeFromBottom (54);
        power.setBounds (foot);
        rows = rows.withSizeKeepingCentre (rows.getWidth(), static_cast<int> (choices.size()) * 34);
        for (auto& c : choices)
        {
            auto row = rows.removeFromTop (34).withSizeKeepingCentre (rows.getWidth(), 26);
            row.removeFromLeft (70);
            layoutChoice (*c, row);
        }
        return;
    }

    // Oficina: cabeçote de tolex com painel dourado.
    auto inner = r.reduced (18, 12);
    auto top = inner.removeFromTop (44);
    titleArea = top;
    auto right = top.removeFromRight (460);
    for (int i = static_cast<int> (choices.size()) - 1; i >= 0; --i)
    {
        auto block = right.removeFromRight (232).withSizeKeepingCentre (232, 26);
        block.removeFromLeft (68);
        layoutChoice (*choices[static_cast<std::size_t> (i)], block);
        right.removeFromRight (12);
    }

    inner.removeFromTop (8);
    panelArea = inner;
    auto panel = inner.reduced (18, 10);
    power.setBounds (panel.removeFromRight (190).withTrimmedLeft (12));
    layoutKnobRow (panel, 62);
}

void PedalView::resized()
{
    switch (shape)
    {
        case Shape::card: layoutCard(); break;
        case Shape::rack: layoutRack(); break;
        case Shape::amp:  layoutAmp(); break;
    }
}

//==============================================================================
void PedalView::paint (juce::Graphics& g)
{
    switch (shape)
    {
        case Shape::card: paintCard (g); break;
        case Shape::rack: paintRack (g); break;
        case Shape::amp:  paintAmp (g); break;
    }
}

void PedalView::paintCard (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);
    const auto body = bodyColour();
    const auto ink = inkColour();
    const auto name = utf8 (info.name);
    const auto subtitle = upper (utf8 (info.subtitle));

    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 10.0f);

    if (skinIndex == tweed)
    {
        g.setColour (body);
        g.fillRoundedRectangle (b, 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.25f), b.getX(), b.getY(),
                                                 juce::Colours::transparentWhite, b.getX(), b.getCentreY(), false));
        g.fillRoundedRectangle (b, 8.0f);

        auto band = b.withHeight (static_cast<float> (titleArea.getBottom()) + 2.0f);
        const auto accent = palette (tweed).pedal[static_cast<std::size_t> (pedal)];
        juce::Path p;
        p.addRoundedRectangle (band.getX(), band.getY(), band.getWidth(), band.getHeight(), 8.0f, 8.0f, true, true, false, false);
        g.setColour (accent);
        g.fillPath (p);
        g.setColour (tweedCream);
        g.setFont (titleFont (tweed, 22.0f));
        g.drawText (name, titleArea.withTrimmedTop (4), juce::Justification::centredLeft);
        g.setColour (tweedCream.withAlpha (0.85f));
        g.setFont (smallCaps (10.0f));
        g.drawText (subtitle, titleArea.withTrimmedTop (4), juce::Justification::centredRight);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawRoundedRectangle (b, 8.0f, 1.0f);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (body.brighter (0.12f), b.getX(), b.getY(), body.darker (0.25f), b.getX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 10.0f);
        drawHammered (g, b.reduced (3.0f), pedal);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawRoundedRectangle (b.reduced (1.0f), 10.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawRoundedRectangle (b, 10.0f, 1.2f);

        for (auto pt : { b.getTopLeft() + juce::Point<float> (9, 9), b.getTopRight() + juce::Point<float> (-9, 9),
                         b.getBottomLeft() + juce::Point<float> (9, -9), b.getBottomRight() + juce::Point<float> (-9, -9) })
            drawScrew (g, pt, 3.2f, body.interpolatedWith (juce::Colours::grey, 0.6f));

        drawLed (g, { static_cast<float> (titleArea.getRight()) - 4.0f, static_cast<float> (titleArea.getY()) + 12.0f }, 4.5f, ledRed, isOn());

        g.setColour (ink);
        g.setFont (titleFont (oficina, 24.0f));
        g.drawText (upper (name), titleArea.withHeight (30), juce::Justification::centredLeft);
        g.setColour (ink.withAlpha (0.7f));
        g.setFont (smallCaps (10.0f, 0.2f));
        g.drawText (subtitle, titleArea.withTrimmedTop (30), juce::Justification::topLeft);
    }

    for (auto& c : choices)
        if (c->combo != nullptr)
        {
            g.setColour (ink.withAlpha (0.75f));
            g.setFont (smallCaps (10.0f));
            g.drawText (c->caption, c->combo->getBounds().withX (titleArea.getX()).withWidth (42), juce::Justification::centredLeft);
        }
}

void PedalView::paintRack (juce::Graphics& g)
{
    const auto& p = palette (estudio);
    const auto b = getLocalBounds().toFloat().reduced (1.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35373a), b.getX(), b.getY(), juce::Colour (0xff222426), b.getX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 4.0f);
    juce::Random rnd (pedal + 3);
    for (float y = b.getY() + 2.0f; y < b.getBottom() - 2.0f; y += 1.5f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.012f + rnd.nextFloat() * 0.018f));
        g.drawHorizontalLine (static_cast<int> (y), b.getX() + 2.0f, b.getRight() - 2.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine (static_cast<int> (b.getY()) + 1, b.getX() + 4.0f, b.getRight() - 4.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (b, 4.0f, 1.0f);

    // Orelhas do rack com furos.
    for (float x : { b.getX() + 14.0f, b.getRight() - 14.0f })
        for (float y : { b.getY() + 14.0f, b.getBottom() - 14.0f })
        {
            g.setColour (juce::Colour (0xff0c0d0e));
            g.fillRoundedRectangle (x - 5.0f, y - 3.0f, 10.0f, 6.0f, 3.0f);
        }

    g.setColour (isOn() ? p.text : p.dim);
    g.setFont (titleFont (estudio, 24.0f));
    g.drawText (upper (utf8 (info.name)), titleArea.withTrimmedBottom (titleArea.getHeight() / 2 - 6).withTrimmedTop (titleArea.getHeight() / 2 - 22),
                juce::Justification::bottomLeft);
    g.setColour (p.dim);
    g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::plain)));
    g.drawText (upper (utf8 (info.subtitle)), titleArea.withTrimmedTop (titleArea.getHeight() / 2 + 8), juce::Justification::topLeft);

    for (auto& c : choices)
    {
        auto ref = c->combo != nullptr ? c->combo->getBounds() : c->buttons.front()->getBounds();
        g.setColour (p.dim);
        g.setFont (smallCaps (9.5f));
        g.drawText (c->caption, ref.withX (ref.getX() - 58).withWidth (56), juce::Justification::centredLeft);
    }

    // Separadores entre blocos.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawVerticalLine (titleArea.getRight() + 2, b.getY() + 12.0f, b.getBottom() - 12.0f);
    g.drawVerticalLine (power.getX() - 4, b.getY() + 12.0f, b.getBottom() - 12.0f);
}

void PedalView::paintAmp (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (2.0f);

    if (skinIndex == tweed)
    {
        // Tweed: linhas diagonais sobre bege, painel cromado, tela escura.
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 12.0f);
        g.setColour (juce::Colour (0xffcfb27a));
        g.fillRoundedRectangle (b, 12.0f);
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (b, 12.0f);
            g.reduceClipRegion (clip);
            for (float x = b.getX() - b.getHeight(); x < b.getRight(); x += 5.0f)
            {
                g.setColour (juce::Colour (0x33704a1e));
                g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.6f);
                g.setColour (juce::Colour (0x18ffffff));
                g.drawLine (x + 2.5f, b.getBottom(), x + 2.5f + b.getHeight(), b.getY(), 1.0f);
            }
        }
        g.setColour (juce::Colour (0xff4a3020));
        g.drawRoundedRectangle (b, 12.0f, 3.0f);

        const auto plate = panelArea.toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f7f5), plate.getX(), plate.getY(),
                                                 juce::Colour (0xffb9b9b5), plate.getX(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (plate, 6.0f, 1.0f);

        g.setColour (burgundy);
        g.setFont (titleFont (tweed, 30.0f));
        g.drawText (utf8 (info.name), titleArea.withTrimmedBottom (titleArea.getHeight() / 2 - 8), juce::Justification::bottomLeft);
        g.setColour (tweedInk.withAlpha (0.75f));
        g.setFont (smallCaps (10.0f, 0.2f));
        g.drawText ("AMP + CABINET", titleArea.withTrimmedTop (titleArea.getHeight() / 2 + 10), juce::Justification::topLeft);

        const auto grille = grilleArea.toFloat();
        g.setColour (juce::Colour (0xff2a1a12));
        g.fillRoundedRectangle (grille, 6.0f);
        for (float x = grille.getX() + 3.0f; x < grille.getRight() - 2.0f; x += 4.0f)
        {
            g.setColour (juce::Colour (0x40c8a070));
            g.drawVerticalLine (static_cast<int> (x), grille.getY() + 3.0f, grille.getBottom() - 3.0f);
        }
        auto logo = grille.withSizeKeepingCentre (128.0f, 40.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (logo.translated (0, 2), 3.0f);
        g.setColour (burgundy);
        g.fillRoundedRectangle (logo, 3.0f);
        g.setColour (tweedCream);
        g.setFont (titleFont (tweed, 24.0f));
        g.drawText (utf8 (info.name), logo, juce::Justification::centred);

        // Painel de controles à direita da tela.
        auto side = juce::Rectangle<float> (grille.getRight() + 12.0f, grille.getY(), b.getRight() - 12.0f - grille.getRight() - 12.0f, grille.getHeight());
        g.setColour (juce::Colour (0xe61f1410));
        g.fillRoundedRectangle (side, 6.0f);
        for (auto& c : choices)
        {
            auto ref = c->buttons.front()->getBounds();
            g.setColour (juce::Colour (0xffe9dcc4));
            g.setFont (smallCaps (10.0f, 0.2f));
            g.drawText (c->caption, ref.withX (ref.getX() - 70).withWidth (68), juce::Justification::centredLeft);
        }
        return;
    }

    // Oficina: tolex preto, vivo dourado e painel dourado escovado.
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 12.0f);
    g.setColour (juce::Colour (0xff141210));
    g.fillRoundedRectangle (b, 12.0f);
    {
        juce::Random rnd (91);
        for (int i = 0; i < 2600; ++i)
        {
            const float x = b.getX() + rnd.nextFloat() * b.getWidth(), y = b.getY() + rnd.nextFloat() * b.getHeight();
            g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f));
            g.fillRect (x, y, 1.5f, 1.5f);
        }
    }
    g.setColour (gold.withAlpha (0.85f));
    g.drawRoundedRectangle (b.reduced (5.0f), 9.0f, 1.6f);

    auto title = titleArea.toFloat();
    g.setColour (juce::Colour (0xffe2c87a));
    g.setFont (titleFont (oficina, 30.0f));
    const auto name = upper (utf8 (info.name));
    g.drawText (name, title, juce::Justification::centredLeft);
    const float nameW = juce::GlyphArrangement::getStringWidth (titleFont (oficina, 30.0f), name);
    g.setColour (cream.withAlpha (0.6f));
    g.setFont (smallCaps (10.5f, 0.25f));
    g.drawText (juce::String::fromUTF8 ("TUBE HEAD \xc2\xb7 3 CHANNELS"), title.withTrimmedLeft (nameW + 18.0f),
                juce::Justification::centredLeft);

    for (auto& c : choices)
    {
        auto ref = c->buttons.front()->getBounds();
        g.setColour (cream.withAlpha (0.65f));
        g.setFont (smallCaps (10.0f, 0.2f));
        g.drawText (c->caption, ref.withX (ref.getX() - 68).withWidth (62), juce::Justification::centredRight);
    }

    const auto panel = panelArea.toFloat();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6d29a), panel.getX(), panel.getY(),
                                             juce::Colour (0xffb59a5c), panel.getX(), panel.getBottom(), false));
    g.fillRoundedRectangle (panel, 6.0f);
    for (float y = panel.getY() + 2.0f; y < panel.getBottom() - 2.0f; y += 2.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (static_cast<int> (y), panel.getX() + 3.0f, panel.getRight() - 3.0f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (panel, 6.0f, 1.2f);
    g.drawVerticalLine (power.getX() - 6, panel.getY() + 14.0f, panel.getBottom() - 14.0f);
}

void PedalView::paintOverChildren (juce::Graphics& g)
{
    if (isOn())
        return;
    // Desligado: o pedal fica levemente apagado, como no hardware sem LED.
    g.setColour (juce::Colours::black.withAlpha (shape == Shape::rack ? 0.22f : 0.3f));
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    if (shape == Shape::rack)
        r = r.withTrimmedRight (static_cast<float> (getWidth() - power.getX() + 6));
    g.fillRoundedRectangle (r, shape == Shape::rack ? 4.0f : 10.0f);
}
