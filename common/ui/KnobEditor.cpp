#include "KnobEditor.h"

namespace
{
constexpr int margin = 12;
constexpr int headerHeight = 48;
constexpr int cellWidth = 130;
constexpr int cellHeight = 140;
}

KnobLookAndFeel::KnobLookAndFeel (juce::Colour accentColour) : accent (accentColour)
{
    setColour (juce::Slider::textBoxTextColourId, ui::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, ui::text);
    setColour (juce::ComboBox::backgroundColourId, ui::background);
    setColour (juce::ComboBox::textColourId, ui::text);
    setColour (juce::ComboBox::outlineColourId, ui::dim.withAlpha (0.6f));
    setColour (juce::ComboBox::arrowColourId, ui::text);
    setColour (juce::PopupMenu::backgroundColourId, ui::background);
    setColour (juce::PopupMenu::textColourId, ui::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, ui::panel.brighter (0.3f));
    setColour (juce::TextButton::buttonColourId, ui::background);
    setColour (juce::TextButton::textColourOffId, ui::text);
    setColour (juce::TextButton::textColourOnId, ui::background);
}

void KnobLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                        float sliderPos, float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    constexpr float track = 4.0f;

    juce::Path arcBg;
    arcBg.addCentredArc (centre.x, centre.y, radius - track, radius - track, 0.0f, startAngle, endAngle, true);
    g.setColour (ui::dim.withAlpha (0.35f));
    g.strokePath (arcBg, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - track, radius - track, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (arc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobRadius = radius - track * 3.0f;
    g.setColour (ui::panel.brighter (0.15f));
    g.fillEllipse (centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobRadius + 4.0f, 3.0f, knobRadius * 0.5f, 1.5f);
    g.setColour (ui::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

ControlPanel::ControlPanel (juce::AudioProcessorValueTreeState& state, const std::vector<ParamSpec>& specs,
                            int numColumns, const juce::String& idPrefix)
    : columns (juce::jmax (1, numColumns))
{
    for (const auto& spec : specs)
    {
        auto c = std::make_unique<Control>();
        const auto id = idPrefix + spec.id;

        c->label.setText (utf8 (spec.label), juce::dontSendNotification);
        c->label.setJustificationType (juce::Justification::centred);
        c->label.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        addAndMakeVisible (c->label);

        if (spec.isChoice())
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (spec.choiceList(), 1);
            c->combo->setTitle (utf8 (spec.name));
            addAndMakeVisible (*c->combo);
            c->comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *c->combo);
        }
        else
        {
            c->slider = std::make_unique<juce::Slider>();
            c->slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
            c->slider->setTitle (utf8 (spec.name));
            addAndMakeVisible (*c->slider);
            c->sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *c->slider);
        }
        controls.push_back (std::move (c));
    }
}

int ControlPanel::preferredHeight (int) const
{
    const int rows = (static_cast<int> (controls.size()) + columns - 1) / columns;
    return rows * cellHeight;
}

void ControlPanel::resized()
{
    auto area = getLocalBounds();
    const int rows = (static_cast<int> (controls.size()) + columns - 1) / columns;
    const int rowHeight = area.getHeight() / juce::jmax (1, rows);

    for (int row = 0; row < rows; ++row)
    {
        auto rowArea = area.removeFromTop (rowHeight);
        const int colWidth = rowArea.getWidth() / columns;
        for (int col = 0; col < columns; ++col)
        {
            const auto index = static_cast<std::size_t> (row * columns + col);
            if (index >= controls.size())
                break;
            auto cell = rowArea.removeFromLeft (colWidth).reduced (4);
            auto& c = *controls[index];
            c.label.setBounds (cell.removeFromTop (20));
            if (c.combo != nullptr)
                c.combo->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 120), 30));
            else
                c.slider->setBounds (cell);
        }
    }
}

KnobEditor::KnobEditor (juce::AudioProcessor& processorRef, juce::AudioProcessorValueTreeState& state,
                        const std::vector<ParamSpec>& specs, const EditorStyle& editorStyle)
    : AudioProcessorEditor (processorRef),
      style (editorStyle),
      lookAndFeel (juce::Colour (editorStyle.accent)),
      controls (state, specs, editorStyle.columns)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (controls);

    const int columns = juce::jmax (1, style.columns);
    setSize (juce::jmax (columns * cellWidth, 360) + 2 * margin + 16,
             headerHeight + controls.preferredHeight (0) + 2 * margin + 16);
}

KnobEditor::~KnobEditor()
{
    setLookAndFeel (nullptr);
}

void KnobEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::background);

    auto area = getLocalBounds().reduced (margin);
    auto header = area.removeFromTop (headerHeight);

    g.setColour (juce::Colour (style.accent));
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (utf8 (style.title), header, juce::Justification::centredLeft);

    g.setColour (ui::dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (utf8 (style.subtitle), header, juce::Justification::centredRight);

    g.setColour (ui::panel);
    g.fillRoundedRectangle (area.toFloat(), 10.0f);
}

void KnobEditor::resized()
{
    auto area = getLocalBounds().reduced (margin);
    area.removeFromTop (headerHeight);
    controls.setBounds (area.reduced (8));
}
