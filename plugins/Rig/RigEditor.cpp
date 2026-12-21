#include "RigEditor.h"

using namespace skin;

namespace
{
constexpr int W = RigEditor::logicalWidth;
constexpr int H = RigEditor::logicalHeight;
constexpr int headerH = 64;
const juce::Colour cream { 0xffefe6da };

juce::String arrow() { return juce::String::fromUTF8 ("\xe2\x86\x92"); }
} // namespace

//==============================================================================
class RigEditor::Content final : public juce::Component
{
public:
    explicit Content (RigProcessor& p) : processor (p)
    {
        setLookAndFeel (&lookAndFeel);

        for (int i = 0; i < rig::numPedals; ++i)
        {
            auto v = std::make_unique<PedalView> (processor, i);
            v->onMove = [this] (int pedal, int dir) { processor.movePedal (pedal, dir); refreshOrder(); };
            v->onPowerChanged = [this] { repaint(); };
            addAndMakeVisible (*v);
            views[static_cast<std::size_t> (i)] = std::move (v);

            auto& chip = chips[static_cast<std::size_t> (i)];
            const auto name = utf8 (pedalInfo()[static_cast<std::size_t> (i)].name);
            chip.name.setButtonText (name);
            chip.name.getProperties().set ("kind", "chip");
            chip.name.setClickingTogglesState (true);
            chip.name.setTitle ("Toggle " + name);
            chip.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                processor.state, RigProcessor::onParamId (i), chip.name);
            for (auto* b : { &chip.left, &chip.right })
                b->getProperties().set ("kind", "arrow");
            chip.left.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9"));
            chip.right.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xba"));
            chip.left.setTitle ("Move " + name + " earlier");
            chip.right.setTitle ("Move " + name + " later");
            chip.left.onClick = [this, i] { processor.movePedal (i, -1); refreshOrder(); };
            chip.right.onClick = [this, i] { processor.movePedal (i, 1); refreshOrder(); };
            for (auto* b : { &chip.name, &chip.left, &chip.right })
                addChildComponent (*b);
        }

        for (int s = 0; s < numSkins; ++s)
            layoutBox.addItem (utf8 (skinName (s)), s + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.onChange = [this] {
            processor.setSkin (layoutBox.getSelectedId() - 1);
            applySkin();
        };
        addAndMakeVisible (layoutBox);

        setSize (W, H);
        order = processor.getOrder();
        applySkin();
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void poll()
    {
        if (processor.getSkin() != skinIndex)
            applySkin();
        if (processor.getOrder() != order)
            refreshOrder();

        // Balística simples: subida instantânea, queda suave.
        const float in = processor.takeInputPeak(), out = processor.takeOutputPeak();
        inLevel = juce::jmax (in, inLevel * 0.86f);
        outLevel = juce::jmax (out, outLevel * 0.86f);
        repaint (meterArea);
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

        if (skinIndex == oficina)
            paintOficinaBoard (g);
        if (skinIndex != estudio)
            paintChainArrows (g);
    }

    void resized() override
    {
        layoutBox.setBounds (W - 190, 18, 160, 28);
        meterArea = juce::Rectangle<int> (W - 470, 8, 200, headerH - 16);

        for (auto& c : chips)
            for (auto* b : { &c.name, &c.left, &c.right })
                b->setVisible (skinIndex != estudio);

        if (skinIndex == estudio)
            layoutEstudio();
        else if (skinIndex == oficina)
            layoutOficina();
        else
            layoutTweed();
    }

private:
    struct Chip
    {
        juce::TextButton name, left, right;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    void applySkin()
    {
        skinIndex = processor.getSkin();
        lookAndFeel.setSkin (skinIndex);
        layoutBox.setSelectedId (skinIndex + 1, juce::dontSendNotification);
        const auto& p = palette (skinIndex);
        layoutBox.setColour (juce::ComboBox::backgroundColourId, skinIndex == estudio ? juce::Colour (0xff0a0a0a) : p.header.brighter (0.08f));
        layoutBox.setColour (juce::ComboBox::outlineColourId, p.accent.withAlpha (0.6f));
        layoutBox.setColour (juce::ComboBox::textColourId, p.accent);
        layoutBox.setColour (juce::ComboBox::arrowColourId, p.accent);

        for (int i = 0; i < rig::numPedals; ++i)
        {
            PedalView::Shape shape = PedalView::Shape::card;
            if (skinIndex == estudio)
                shape = PedalView::Shape::rack;
            else if (i == rig::valvula)
                shape = PedalView::Shape::amp;
            views[static_cast<std::size_t> (i)]->setLook (skinIndex, shape);
        }
        resized();
        repaint();
    }

    void refreshOrder()
    {
        order = processor.getOrder();
        resized();
        repaint();
    }

    // Faixa da cadeia: [‹ NOME ›] → [‹ NOME ›] → ...
    void layoutChain (juce::Rectangle<int> area)
    {
        chainArea = area;
        auto r = area.withTrimmedLeft (130);
        const int slotW = r.getWidth() / rig::numPedals;
        for (int slot = 0; slot < rig::numPedals; ++slot)
        {
            auto& chip = chips[static_cast<std::size_t> (order[static_cast<std::size_t> (slot)])];
            auto cell = r.removeFromLeft (slotW).withSizeKeepingCentre (slotW - 34, 30);
            chip.left.setBounds (cell.removeFromLeft (22));
            chip.right.setBounds (cell.removeFromRight (22));
            chip.name.setBounds (cell.reduced (2, 0));
            chip.left.setEnabled (slot > 0);
            chip.right.setEnabled (slot < rig::numPedals - 1);
        }
    }

    void layoutOficina()
    {
        layoutChain ({ 24, headerH + 8, W - 48, 40 });
        boardArea = { 24, headerH + 58, W - 48, 430 };
        auto r = boardArea.reduced (26, 22);
        constexpr int slotW = 54, gap = 14;
        const int cardW = (r.getWidth() - slotW - gap * (rig::numPedals - 1)) / (rig::numPedals - 1);
        for (int slot = 0; slot < rig::numPedals; ++slot)
        {
            const int pedal = order[static_cast<std::size_t> (slot)];
            if (pedal == rig::valvula)
                ampSlot = r.removeFromLeft (slotW);
            else
                views[static_cast<std::size_t> (pedal)]->setBounds (r.removeFromLeft (cardW));
            r.removeFromLeft (gap);
        }
        views[rig::valvula]->setBounds (24, boardArea.getBottom() + 16, W - 48, H - boardArea.getBottom() - 16 - 34);
    }

    void layoutEstudio()
    {
        auto r = juce::Rectangle<int> (16, headerH + 12, W - 32, H - headerH - 24);
        const int rowH = r.getHeight() / rig::numPedals;
        for (int slot = 0; slot < rig::numPedals; ++slot)
        {
            auto row = r.removeFromTop (rowH).reduced (0, 4);
            views[static_cast<std::size_t> (order[static_cast<std::size_t> (slot)])]->setBounds (row);
        }
    }

    void layoutTweed()
    {
        views[rig::valvula]->setBounds (40, headerH + 12, W - 80, 290);
        layoutChain ({ 40, headerH + 314, W - 80, 40 });
        auto r = juce::Rectangle<int> (40, headerH + 362, W - 80, H - headerH - 362 - 20);
        constexpr int gap = 16;
        const int cardW = (r.getWidth() - gap * (rig::numPedals - 2)) / (rig::numPedals - 1);
        for (int slot = 0; slot < rig::numPedals; ++slot)
        {
            const int pedal = order[static_cast<std::size_t> (slot)];
            if (pedal == rig::valvula)
                continue;
            views[static_cast<std::size_t> (pedal)]->setBounds (r.removeFromLeft (cardW));
            r.removeFromLeft (gap);
        }
    }

    void paintHeader (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        auto header = juce::Rectangle<int> (0, 0, W, headerH);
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
        else
        {
            g.setColour (juce::Colour (0xff4a3329));
            g.drawHorizontalLine (headerH - 1, 40, W - 40);
        }

        const int left = skinIndex == tweed ? 40 : 28;
        const auto title = skinIndex == tweed ? juce::String ("Rig") : juce::String ("RIG");
        const auto titleF = titleFont (skinIndex, skinIndex == tweed ? 34.0f : 30.0f);
        g.setColour (p.accent);
        g.setFont (titleF);
        g.drawText (title, left, 0, 200, headerH, juce::Justification::centredLeft);
        const float tw = juce::GlyphArrangement::getStringWidth (titleF, title);
        g.setColour (p.dim);
        g.setFont (smallCaps (11.0f, 0.3f));
        g.drawText (juce::String ("GUITAR RIG  ") + juce::String::fromUTF8 ("\xc2\xb7") + "  " + upper (utf8 (skinName (skinIndex))),
                    left + static_cast<int> (tw) + 18, 0, 360, headerH, juce::Justification::centredLeft);

        g.setColour (p.dim);
        g.setFont (smallCaps (10.0f, 0.25f));
        g.drawText ("LAYOUT", W - 260, 18, 64, 28, juce::Justification::centredRight);

        paintMeters (g);
    }

    void paintMeters (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto toPos = [] (float peak) {
            const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
            return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 63.0f);
        };
        const std::pair<const char*, float> meters[] { { "INPUT", inLevel }, { "OUTPUT", outLevel } };

        if (skinIndex == estudio)
        {
            // Dois VUs de ponteiro.
            auto r = meterArea.toFloat();
            const float w = (r.getWidth() - 10.0f) / 2.0f;
            for (const auto& [label, level] : meters)
            {
                auto m = r.removeFromLeft (w);
                r.removeFromLeft (10.0f);
                g.setColour (juce::Colour (0xffefe3c2));
                g.fillRoundedRectangle (m, 3.0f);
                g.setColour (juce::Colour (0xff6b5a3a));
                g.drawRoundedRectangle (m, 3.0f, 1.0f);
                g.setColour (juce::Colour (0xff3a3026));
                g.setFont (smallCaps (8.5f, 0.2f));
                g.drawText (utf8 (label), m.reduced (6.0f, 3.0f), juce::Justification::topLeft);
                g.setColour (juce::Colour (0xffc0392b));
                g.drawText ("+3", m.reduced (6.0f, 3.0f), juce::Justification::topRight);
                const auto pivot = juce::Point<float> (m.getCentreX(), m.getBottom() + 8.0f);
                const float len = m.getHeight() + 2.0f;
                juce::Path arc;
                arc.addCentredArc (pivot.x, pivot.y, len - 8.0f, len - 8.0f, 0.0f, -0.7f, 0.7f, true);
                g.setColour (juce::Colour (0xff3a3026));
                g.strokePath (arc, juce::PathStrokeType (1.0f));
                const float a = -0.7f + 1.4f * toPos (level);
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (m.toNearestInt());
                g.setColour (juce::Colour (0xff1a1a1a));
                g.drawLine (pivot.x, pivot.y, pivot.x + len * std::sin (a), pivot.y - len * std::cos (a), 1.4f);
            }
            return;
        }

        // Barras de LED.
        auto r = meterArea.toFloat().withSizeKeepingCentre (static_cast<float> (meterArea.getWidth()), 26.0f);
        for (const auto& [label, level] : meters)
        {
            auto row = r.removeFromTop (11.0f);
            r.removeFromTop (4.0f);
            g.setColour (p.dim);
            g.setFont (smallCaps (8.5f, 0.2f));
            g.drawText (utf8 (label), row.removeFromLeft (52.0f), juce::Justification::centredLeft);
            auto bar = row.reduced (0.0f, 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (bar, 2.0f);
            const float pos = toPos (level);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7bbf5a), bar.getX(), 0, juce::Colour (0xffe8463a), bar.getRight(), 0, false));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * pos), 2.0f);
        }
    }

    void paintOficinaBoard (juce::Graphics& g)
    {
        // Pedalboard de madeira com veios.
        const auto b = boardArea.toFloat();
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
                for (float x = b.getX(); x <= b.getRight(); x += 80.0f)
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

        // Posição do amp na cadeia.
        const auto s = ampSlot.toFloat();
        g.setColour (juce::Colour (0xff141210));
        g.fillRoundedRectangle (s, 6.0f);
        g.setColour (juce::Colour (0xffd8c38a).withAlpha (0.8f));
        g.drawRoundedRectangle (s.reduced (3.0f), 4.0f, 1.2f);
        {
            juce::Graphics::ScopedSaveState st (g);
            g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, s.getCentreX(), s.getCentreY()));
            const auto rotated = juce::Rectangle<float> (s.getHeight(), s.getWidth()).withCentre (s.getCentre());
            g.setColour (juce::Colour (0xffe2c87a));
            g.setFont (titleFont (oficina, 22.0f));
            g.drawText (juce::String::fromUTF8 ("V\xc3\x81LVULA"), rotated.withTrimmedLeft (40.0f), juce::Justification::centred);
        }
        g.setColour (cream.withAlpha (0.6f));
        g.setFont (smallCaps (9.5f, 0.2f));
        g.drawText (juce::String ("AMP ") + juce::String::fromUTF8 ("\xe2\x86\x93"), s.withTrimmedTop (s.getHeight() - 30.0f), juce::Justification::centred);

        g.setColour (palette (oficina).dim);
        g.setFont (smallCaps (9.5f, 0.25f));
        g.drawText (juce::String::fromUTF8 ("CLICK A NAME TO TOGGLE  \xc2\xb7  \xe2\x80\xb9 \xe2\x80\xba CHANGE THE ORDER  \xc2\xb7  DOUBLE-CLICK A KNOB TO RESET"),
                    juce::Rectangle<int> (24, H - 30, W - 48, 24), juce::Justification::centredRight);
    }

    void paintChainArrows (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        g.setColour (p.dim);
        g.setFont (smallCaps (10.0f, 0.25f));
        g.drawText ("SIGNAL CHAIN", chainArea.withWidth (130), juce::Justification::centredLeft);
        auto r = chainArea.withTrimmedLeft (130);
        const int slotW = r.getWidth() / rig::numPedals;
        g.setFont (juce::Font (juce::FontOptions (16.0f)));
        for (int slot = 1; slot < rig::numPedals; ++slot)
            g.drawText (arrow(), r.getX() + slot * slotW - 12, r.getY(), 24, r.getHeight(), juce::Justification::centred);
    }

    RigProcessor& processor;
    SkinLookAndFeel lookAndFeel;
    std::array<std::unique_ptr<PedalView>, rig::numPedals> views;
    std::array<Chip, rig::numPedals> chips;
    juce::ComboBox layoutBox;
    int skinIndex = -1;
    rig::Order order {};
    juce::Rectangle<int> chainArea, boardArea, ampSlot, meterArea;
    float inLevel = 0.0f, outLevel = 0.0f;
};

//==============================================================================
RigEditor::RigEditor (RigProcessor& p)
    : AudioProcessorEditor (p), rigProcessor (p), content (std::make_unique<Content> (p))
{
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (logicalWidth * 6 / 10, logicalHeight * 6 / 10, logicalWidth * 3 / 2, logicalHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (logicalWidth) / logicalHeight);
    setSize (logicalWidth * 85 / 100, logicalHeight * 85 / 100);
    startTimerHz (30);
}

RigEditor::~RigEditor() = default;

void RigEditor::resized()
{
    const float scale = static_cast<float> (getWidth()) / static_cast<float> (logicalWidth);
    content->setTransform (juce::AffineTransform::scale (scale));
}

void RigEditor::timerCallback()
{
    content->poll();
}
