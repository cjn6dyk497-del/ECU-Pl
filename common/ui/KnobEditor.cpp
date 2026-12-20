#include "KnobEditor.h"

namespace
{
const juce::Colour background { 0xff1d1a17 };
const juce::Colour panel      { 0xff2a2521 };
const juce::Colour text       { 0xffefe6da };
const juce::Colour dim        { 0xff8c8177 };

constexpr int margin = 12;
constexpr int headerHeight = 48;
constexpr int cellWidth = 140;
constexpr int cellHeight = 150;

juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
}

KnobLookAndFeel::KnobLookAndFeel (juce::Colour accentColour) : accent (accentColour)
{
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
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
    g.setColour (dim.withAlpha (0.35f));
    g.strokePath (arcBg, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - track, radius - track, 0.0f, startAngle, angle, true);
    g.setColour (accent);
    g.strokePath (arc, juce::PathStrokeType (track, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobRadius = radius - track * 3.0f;
    g.setColour (panel.brighter (0.15f));
    g.fillEllipse (centre.x - knobRadius, centre.y - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobRadius + 4.0f, 3.0f, knobRadius * 0.5f, 1.5f);
    g.setColour (text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

KnobEditor::KnobEditor (juce::AudioProcessor& processorRef, juce::AudioProcessorValueTreeState& state,
                        const std::vector<ParamSpec>& specs, const EditorStyle& editorStyle)
    : AudioProcessorEditor (processorRef), style (editorStyle), lookAndFeel (juce::Colour (editorStyle.accent))
{
    setLookAndFeel (&lookAndFeel);

    for (const auto& spec : specs)
    {
        auto k = std::make_unique<Knob>();
        k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
        addAndMakeVisible (k->slider);

        k->label.setText (utf8 (spec.label), juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        addAndMakeVisible (k->label);

        k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, spec.id, k->slider);
        knobs.push_back (std::move (k));
    }

    const int columns = juce::jmax (1, style.columns);
    const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
    setSize (juce::jmax (columns * cellWidth, 360) + 2 * margin + 16,
             headerHeight + rows * cellHeight + 2 * margin + 16);
}

KnobEditor::~KnobEditor()
{
    setLookAndFeel (nullptr);
}

void KnobEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    auto area = getLocalBounds().reduced (margin);
    auto header = area.removeFromTop (headerHeight);

    g.setColour (juce::Colour (style.accent));
    g.setFont (juce::FontOptions (30.0f, juce::Font::bold));
    g.drawText (utf8 (style.title), header, juce::Justification::centredLeft);

    g.setColour (dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (utf8 (style.subtitle), header, juce::Justification::centredRight);

    g.setColour (panel);
    g.fillRoundedRectangle (area.toFloat(), 10.0f);
}

void KnobEditor::resized()
{
    auto area = getLocalBounds().reduced (margin);
    area.removeFromTop (headerHeight);
    area.reduce (8, 8);

    const int columns = juce::jmax (1, style.columns);
    const int rows = (static_cast<int> (knobs.size()) + columns - 1) / columns;
    const int rowHeight = area.getHeight() / juce::jmax (1, rows);

    for (int row = 0; row < rows; ++row)
    {
        auto rowArea = area.removeFromTop (rowHeight);
        const int colWidth = rowArea.getWidth() / columns;
        for (int col = 0; col < columns; ++col)
        {
            const auto index = static_cast<std::size_t> (row * columns + col);
            if (index >= knobs.size())
                break;
            auto cell = rowArea.removeFromLeft (colWidth).reduced (4);
            knobs[index]->label.setBounds (cell.removeFromTop (20));
            knobs[index]->slider.setBounds (cell);
        }
    }
}
