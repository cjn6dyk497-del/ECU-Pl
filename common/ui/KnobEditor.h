#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../plugin/ParamSpec.h"

class KnobLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit KnobLookAndFeel (juce::Colour accent);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;

private:
    juce::Colour accent;
};

// Janela genérica: título + grade de knobs, um por parâmetro.
class KnobEditor final : public juce::AudioProcessorEditor
{
public:
    KnobEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&,
                const std::vector<ParamSpec>&, const EditorStyle&);
    ~KnobEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    EditorStyle style;
    KnobLookAndFeel lookAndFeel;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KnobEditor)
};
