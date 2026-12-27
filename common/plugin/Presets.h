#pragma once

#include "ParamSpec.h"

#include <utility>
#include <vector>

// Presets de fábrica: só guardam o que difere do padrão, em valores reais
// (Hz, dB, índice da opção), pelo ID do parâmetro.
struct FactoryPreset
{
    const char* category;
    const char* name;
    std::vector<std::pair<const char*, float>> values;
};

namespace presets
{
inline const juce::Identifier nameProperty { "preset" };

// Volta tudo ao padrão (menos o bypass e os IDs em "keep") e aplica o preset. Chamar na thread da janela.
inline void apply (juce::AudioProcessorValueTreeState& state, const FactoryPreset& preset,
                   const juce::StringArray& keep = {})
{
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto& id = ranged->paramID;
            if (id == "bypass" || keep.contains (id))
                continue;
            float target = ranged->getDefaultValue();
            for (const auto& [key, value] : preset.values)
                if (id == key)
                    target = ranged->convertTo0to1 (value);
            ranged->beginChangeGesture();
            ranged->setValueNotifyingHost (target);
            ranged->endChangeGesture();
        }
    state.state.setProperty (nameProperty, utf8 (preset.name), nullptr);
}

// Todos os IDs existem e os valores cabem na faixa? Devolve o primeiro erro, ou vazio.
inline juce::String validate (juce::AudioProcessorValueTreeState& state, const std::vector<FactoryPreset>& list)
{
    for (const auto& preset : list)
        for (const auto& [key, value] : preset.values)
        {
            auto* p = state.getParameter (key);
            if (p == nullptr)
                return utf8 (preset.name) + ": parametro desconhecido " + key;
            const auto range = p->getNormalisableRange().getRange();
            if (value < range.getStart() || value > range.getEnd())
                return utf8 (preset.name) + ": fora da faixa " + key;
        }
    return {};
}
} // namespace presets
