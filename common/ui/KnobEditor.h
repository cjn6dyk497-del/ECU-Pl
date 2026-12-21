#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../plugin/ParamSpec.h"

namespace ui
{
const juce::Colour background { 0xff1d1a17 };
const juce::Colour panel      { 0xff2a2521 };
const juce::Colour text       { 0xffefe6da };
const juce::Colour dim        { 0xff8c8177 };
}

class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit KnobLookAndFeel (juce::Colour accent);

    void setAccent (juce::Colour c) { accent = c; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;

private:
    juce::Colour accent;
};

// Grade de controles de um pedal: um knob por parâmetro contínuo e um menu
// por parâmetro de opções (variação, canal, caixa...). Os parâmetros são
// procurados como idPrefix + spec.id.
class ControlPanel final : public juce::Component
{
public:
    ControlPanel (juce::AudioProcessorValueTreeState&, const std::vector<ParamSpec>&, int columns,
                  const juce::String& idPrefix = {});

    void resized() override;
    int preferredHeight (int width) const;

private:
    struct Control
    {
        juce::Label label;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
    };

    int columns;
    std::vector<std::unique_ptr<Control>> controls;
};

// Janela de um pedal individual: título + grade de controles.
class KnobEditor final : public juce::AudioProcessorEditor
{
public:
    KnobEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&,
                const std::vector<ParamSpec>&, const EditorStyle&);
    ~KnobEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    EditorStyle style;
    KnobLookAndFeel lookAndFeel;
    ControlPanel controls;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobEditor)
};
