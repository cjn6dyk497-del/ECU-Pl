#pragma once

#include "PedalView.h"

// Janela de um pedal avulso, com os mesmos três layouts do Rig. O tamanho muda
// com o layout (pedal em pé, módulo de rack ou cabeçote); a escala que o usuário
// escolheu ao redimensionar é mantida.
class PedalEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    PedalEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&, const PedalInfo&);
    ~PedalEditor() override;

    void resized() override;

private:
    class Content;
    void timerCallback() override;
    void fitToSkin();

    std::unique_ptr<Content> content;
    float scale = 1.0f;
    bool fitting = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalEditor)
};
