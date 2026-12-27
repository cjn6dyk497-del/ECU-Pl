#pragma once

#include "CoroProcessor.h"

// Janela do Coro. Tudo é desenhado numa área lógica de 1280x880 e escalado para o
// tamanho da janela. O usuário troca o layout (Workshop, Studio, Tweed) no cabeçalho.
class CoroEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CoroEditor (CoroProcessor&);
    ~CoroEditor() override;

    void resized() override;

    static constexpr int logicalWidth = 1280;
    static constexpr int logicalHeight = 880;

private:
    class Content;
    void timerCallback() override;

    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroEditor)
};
