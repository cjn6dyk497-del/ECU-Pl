#pragma once

// Dobra: doubler estéreo para guitarra. Entrada mono ou estéreo, saída estéreo.
// Não usa ChannelFxProcessor porque cria um sinal estéreo a partir de um só.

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
        return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        const int numIn = getTotalNumInputChannels();
        if (numIn == 0 || buffer.getNumChannels() < 2)
        {
            buffer.clear();
            return;
        }

        engine.setParams (readParams());
        const bool bypassed = bypass->load() >= 0.5f;
        if (numIn == 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

        for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, buffer.getNumSamples() - start);
            float* data[] { buffer.getWritePointer (0, start), buffer.getWritePointer (1, start) };
            bypassMixer.capture (data, 2, len);
            engine.process (data[0], data[1], data[0], data[1], len);
            bypassMixer.mix (data, 2, len, bypassed);
        }
    }
    using AudioProcessor::processBlock;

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
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DobraProcessor)
};
