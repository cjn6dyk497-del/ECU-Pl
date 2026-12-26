#pragma once

#include "Rig2Processor.h"

// Janela do Rig 2: o equipamento no lugar em cima, a corrente no meio e a peça escolhida, de perto, embaixo.
// Desenhada numa área lógica de 1280x880 e escalada para o tamanho real.
class Rig2Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Rig2Editor (Rig2Processor&);
    ~Rig2Editor() override;

    void resized() override;

    static constexpr int logicalWidth = 1280;
    static constexpr int logicalHeight = 880;

private:
    class Content;
    void timerCallback() override;

    std::unique_ptr<Content> content;
    double lastTick = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Rig2Editor)
};
