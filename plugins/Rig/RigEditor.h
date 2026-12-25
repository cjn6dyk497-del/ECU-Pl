#pragma once

#include "../../common/ui/PedalView.h"
#include "RigProcessor.h"

// Janela do Rig. Tudo é desenhado numa área lógica de 1280x880 e escalado para o
// tamanho da janela, então o layout é idêntico em qualquer tamanho.
// O usuário troca o layout (Oficina, Estúdio, Tweed) no cabeçalho.
class RigEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RigEditor (RigProcessor&);
    ~RigEditor() override;

    void resized() override;

    static constexpr int logicalWidth = 1280;
    static constexpr int logicalHeight = 880;

private:
    class Content;
    void timerCallback() override;

    RigProcessor& rigProcessor;
    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RigEditor)
};
