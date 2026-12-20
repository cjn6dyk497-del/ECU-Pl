#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

// Descrição de um parâmetro: usada para criar o parâmetro do host e o knob.
struct ParamSpec
{
    const char* id;
    const char* name;     // nome completo, mostrado no host
    const char* label;    // rótulo curto no knob
    float min, max, step, defaultValue;
    int decimals;
    const char* suffix;
    bool logarithmic = false; // frequências
};

// Aparência da janela.
struct EditorStyle
{
    const char* title;
    const char* subtitle;
    juce::uint32 accent; // cor ARGB
    int columns;
};

inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (const std::vector<ParamSpec>& specs)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : specs)
    {
        juce::NormalisableRange<float> range (s.min, s.max, s.step);
        if (s.logarithmic)
            range.setSkewForCentre (std::sqrt (s.min * s.max));

        const int decimals = s.decimals;
        const juce::String suffix (juce::CharPointer_UTF8 (s.suffix));
        auto attributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [decimals, suffix] (float v, int) { return juce::String (v, decimals) + suffix; });

        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { s.id, 1 },
                                                                 juce::String (juce::CharPointer_UTF8 (s.name)),
                                                                 range, s.defaultValue, attributes));
    }
    return layout;
}
