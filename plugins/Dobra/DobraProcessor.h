#pragma once

// Dobra: doubler estéreo para guitarra. Numa trilha mono, sai a soma dos dois lados.
// Não usa ChannelFxProcessor porque cria um sinal estéreo a partir de um só.

#include "../../common/plugin/MonoOutput.h"
#include "../../common/dsp/BypassMixer.h"
#include "../../common/ui/PedalEditor.h"
#include "DobraDef.h"

class DobraProcessor final : public juce::AudioProcessor
{
public:
    DobraProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "DOBRA", makeLayout (DobraDef::specs()))
    {
        for (const auto& s : DobraDef::specs())
            raw.push_back (state.getRawParameterValue (s.id));
        values.resize (raw.size());
        bypass = state.getRawParameterValue ("bypass");
    }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        maxBlock = juce::jmax (1, samplesPerBlock);
        monoOutput.prepare (maxBlock);
        bypassMixer.prepare (sampleRate, maxBlock, 0);
        engine.prepare (sampleRate);
        engine.setParams (readParams());
    }

    void releaseResources() override {}

    void reset() override
    {
        engine.reset();
        bypassMixer.reset();
        engine.setParams (readParams());
    }

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto in = layouts.getMainInputChannelSet();
        const auto out = layouts.getMainOutputChannelSet();
        const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
        return (in == mono && out == mono) || (out == stereo && (in == mono || in == stereo));
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int numIn = getTotalNumInputChannels();
        const bool monoTrack = numIn == 1 && getTotalNumOutputChannels() == 1;
        if (numIn == 0 || buffer.getNumChannels() < (monoTrack ? 1 : 2))
        {
            buffer.clear();
            return;
        }
        if (monoTrack)
        {
            monoOutput.process (buffer, [this] (juce::AudioBuffer<float>& part) { processStereo (part); });
            return;
        }
        if (numIn == 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
        processStereo (buffer);
    }
    using AudioProcessor::processBlock;

    void processStereo (juce::AudioBuffer<float>& buffer)
    {
        engine.setParams (readParams());
        const bool bypassed = bypass->load() >= 0.5f;
        for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, buffer.getNumSamples() - start);
            float* data[] { buffer.getWritePointer (0, start), buffer.getWritePointer (1, start) };
            bypassMixer.capture (data, 2, len);
            engine.process (data[0], data[1], data[0], data[1], len);
            bypassMixer.mix (data, 2, len, bypassed);
        }
    }

    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new PedalEditor (*this, state, makePedalInfo<DobraDef>());
    }
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.12; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override
    {
        if (auto xml = state.copyState().createXml())
            copyXmlToBinary (*xml, destData);
    }

    void setStateInformation (const void* data, int sizeInBytes) override
    {
        if (auto xml = getXmlFromBinary (data, sizeInBytes))
            if (xml->hasTagName (state.state.getType()))
                state.replaceState (juce::ValueTree::fromXml (*xml));
    }

    juce::AudioProcessorValueTreeState state;

private:
    dobra::Params readParams()
    {
        for (std::size_t i = 0; i < raw.size(); ++i)
            values[i] = raw[i]->load();
        return DobraDef::toParams (values, readHostInfo (*this));
    }

    std::vector<std::atomic<float>*> raw;
    std::vector<float> values;
    dobra::DoublerEngine engine;
    dsp::BypassMixer bypassMixer;
    std::atomic<float>* bypass = nullptr;
    MonoOutput monoOutput;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DobraProcessor)
};
