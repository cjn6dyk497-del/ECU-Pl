#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Trilha mono: processa em estéreo por dentro e entrega a média dos dois lados,
// para não perder a parte do efeito que só existe na direita.
class MonoOutput
{
public:
    void prepare (int maxBlock) { work.setSize (2, juce::jmax (1, maxBlock)); }

    template <typename ProcessStereo>
    void process (juce::AudioBuffer<float>& buffer, ProcessStereo&& processStereo)
    {
        const int maxBlock = work.getNumSamples();
        for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, buffer.getNumSamples() - start);
            work.copyFrom (0, 0, buffer, 0, start, len);
            work.copyFrom (1, 0, buffer, 0, start, len);
            juce::AudioBuffer<float> part (work.getArrayOfWritePointers(), 2, len);
            processStereo (part);
            buffer.copyFrom (0, start, part.getReadPointer (0), len, 0.5f);
            buffer.addFrom (0, start, part, 1, 0, len, 0.5f);
        }
    }

private:
    juce::AudioBuffer<float> work { 2, 512 };
};
