#include "PedalEditor.h"

using namespace skin;

namespace
{
constexpr int headerH = 48;
constexpr int margin = 20;
} // namespace

//==============================================================================
class PedalEditor::Content final : public juce::Component
{
public:
    Content (juce::AudioProcessorValueTreeState& s, const PedalInfo& i)
        : state (s), info (i), view (s, i, {}, "bypass", true)
    {
        setLookAndFeel (&lookAndFeel);
        for (int k = 0; k < numSkins; ++k)
            layoutBox.addItem (utf8 (skinName (k)), k + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.onChange = [this] {
            storeSkin (state, layoutBox.getSelectedId() - 1);
            update();
        };
        addAndMakeVisible (layoutBox);
        addAndMakeVisible (view);
        update();
    }

    ~Content() override { setLookAndFeel (nullptr); }

    std::function<void()> onSkinChanged;

    // Aplica o layout guardado no estado (também depois de carregar um preset).
    void update()
    {
        const int wanted = loadSkin (state);
        if (wanted == skinIndex)
            return;
        skinIndex = wanted;
        lookAndFeel.setSkin (skinIndex);
        layoutBox.setSelectedId (skinIndex + 1, juce::dontSendNotification);
        styleLayoutBox (layoutBox, skinIndex);

        const auto shape = skinIndex == estudio ? PedalView::Shape::rack
                                                : (info.isAmp ? PedalView::Shape::amp : PedalView::Shape::card);
        view.setLook (skinIndex, shape);

        juce::Point<int> size { 300, 440 };
        if (shape == PedalView::Shape::rack)
            size = { 1140, 124 };
        else if (shape == PedalView::Shape::amp)
            size = skinIndex == tweed ? juce::Point<int> { 1120, 290 } : juce::Point<int> { 1120, 260 };
        setSize (size.x + 2 * margin, headerH + size.y + 2 * margin);
        resized();
        repaint();
        if (onSkinChanged)
            onSkinChanged();
    }

    void resized() override
    {
        layoutBox.setBounds (getWidth() - margin - 130, 10, 130, 28);
        view.setBounds (getLocalBounds().withTrimmedTop (headerH).reduced (margin));
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = palette (skinIndex);
        const auto w = static_cast<float> (getWidth());
        g.fillAll (p.background);
        const auto body = getLocalBounds().withTrimmedTop (headerH);

        if (skinIndex == oficina)
        {
            if (! info.isAmp)
                paintWood (g, body.reduced (6).toFloat());
        }
        else if (skinIndex == tweed)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2820), w * 0.5f, 0.0f, p.background,
                                                     w * 0.5f, static_cast<float> (getHeight()) * 0.8f, true));
            g.fillAll();
        }

        g.setColour (skinIndex == estudio ? juce::Colour (0xff1e2022) : p.header);
        g.fillRect (0, 0, getWidth(), headerH);
        g.setColour (p.accent.withAlpha (0.25f));
        g.drawHorizontalLine (headerH - 1, 0.0f, w);
        g.setColour (p.dim);
        g.setFont (smallCaps (10.0f, 0.25f));
        g.drawText ("LAYOUT", margin, 10, 80, 28, juce::Justification::centredLeft);
    }

private:
    juce::AudioProcessorValueTreeState& state;
    const PedalInfo info;
    SkinLookAndFeel lookAndFeel;
    PedalView view;
    juce::ComboBox layoutBox;
    int skinIndex = -1;
};

//==============================================================================
PedalEditor::PedalEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& state, const PedalInfo& info)
    : AudioProcessorEditor (p), content (std::make_unique<Content> (state, info))
{
    addAndMakeVisible (*content);
    setResizable (true, true);
    fitToSkin();
    content->onSkinChanged = [this] { fitToSkin(); };
    startTimerHz (5);
}

PedalEditor::~PedalEditor() = default;

void PedalEditor::fitToSkin()
{
    const juce::ScopedValueSetter<bool> guard (fitting, true);
    const int w = content->getWidth(), h = content->getHeight();
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (w) / h);
    setResizeLimits (w * 7 / 10, h * 7 / 10, w * 2, h * 2);
    setSize (juce::roundToInt (static_cast<float> (w) * scale), juce::roundToInt (static_cast<float> (h) * scale));
    content->setTransform (juce::AffineTransform::scale (scale));
}

void PedalEditor::resized()
{
    if (fitting || content == nullptr)
        return;
    scale = static_cast<float> (getWidth()) / static_cast<float> (content->getWidth());
    content->setTransform (juce::AffineTransform::scale (scale));
}

void PedalEditor::timerCallback()
{
    content->update();
}
