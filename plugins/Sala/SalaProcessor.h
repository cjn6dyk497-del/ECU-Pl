#pragma once

// Sala: reverb e delay numa sala simulada. A geometria que gera o som é a mesma do desenho.

#include <juce_audio_utils/juce_audio_utils.h>

#include "../../common/dsp/BypassMixer.h"
#include "../../common/plugin/MonoOutput.h"
#include "../../common/plugin/Presets.h"
#include "RoomEngine.h"
#include "SalaPresets.h"

class SalaProcessor final : public juce::AudioProcessor, private juce::ValueTree::Listener
{
public:
    SalaProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "SALA", makeLayout (SalaDef::specs()))
    {
        jassert (SalaDef::specs().size() == SalaDef::numParams);
        for (std::size_t i = 0; i < SalaDef::numParams; ++i)
            raw[i] = state.getRawParameterValue (SalaDef::specs()[i].id);
        bypass = state.getRawParameterValue ("bypass");
        source.store (sala::currentSource (state));
        state.state.addListener (this);
    }
    ~SalaProcessor() override { state.state.removeListener (this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        maxBlock = juce::jmax (1, samplesPerBlock);
        monoOutput.prepare (maxBlock);
        bypassMixer.prepare (sampleRate, maxBlock, 0);
        engine.setParams (params());
        engine.prepare (sampleRate, maxBlock);
        engine.setParams (params());
        setLatencySamples (0);
    }

    void releaseResources() override {}

    void reset() override
    {
        engine.reset();
        bypassMixer.reset();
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
        hostBpm.store (readHostInfo (*this).bpm);
        if (monoTrack)
        {
            raise (inputPeak, buffer.getMagnitude (0, 0, buffer.getNumSamples()));
            monoOutput.process (buffer, [this] (juce::AudioBuffer<float>& part) { processStereo (part); });
            raise (outputPeak, buffer.getMagnitude (0, 0, buffer.getNumSamples()));
            return;
        }
        // No app avulso o microfone chega em só uma das entradas da interface: soma as duas.
        const bool sumInputs = wrapperType == wrapperType_Standalone && numIn == 2;
        if (sumInputs)
            buffer.addFrom (0, 0, buffer, 1, 0, buffer.getNumSamples());
        if (sumInputs || numIn == 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
        raise (inputPeak, buffer.getMagnitude (0, buffer.getNumSamples()));
        processStereo (buffer);
        raise (outputPeak, buffer.getMagnitude (0, buffer.getNumSamples()));
    }
    using AudioProcessor::processBlock;

    // Valores atuais; pode ser chamado de qualquer thread.
    sala::Params params() const
    {
        std::array<float, SalaDef::numParams> values {};
        for (std::size_t i = 0; i < values.size(); ++i)
            values[i] = raw[i]->load();
        auto p = SalaDef::toParams (values, hostBpm.load());
        p.source = source.load();
        return p;
    }

    const sala::Telemetry& telemetry() const { return engine.telemetry(); }
    float takeInputPeak() { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }

    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override; // SalaEditor.cpp
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }

    // Quanto a cauda dura depois que o som para: reverb mais repetições até -60 dB.
    double getTailLengthSeconds() const override
    {
        const auto p = params();
        if (p.freeze)
            return 3600.0;
        double tail = 0.0;
        for (double t : sala::computeRt60 (p))
            tail = juce::jmax (tail, t);
        tail += p.preDelay * 0.001;
        if (p.delayOn)
        {
            const double fb = juce::jlimit (0.0, 0.95, p.feedback * 0.01);
            const double repeats = fb < 0.001 ? 1.0 : 1.0 + 60.0 / (-20.0 * std::log10 (fb));
            tail += SalaDef::delaySeconds (p) * repeats;
        }
        return juce::jlimit (15.0, 600.0, tail);
    }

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
    // Quem soa não é parâmetro: é uma propriedade do projeto, e o som lê daqui.
    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& what) override
    {
        if (tree == state.state && (what == sala::sourceProperty || what == sala::arenaProperty || what == presets::nameProperty))
            source.store (sala::currentSource (state));
    }
    void valueTreeRedirected (juce::ValueTree&) override { source.store (sala::currentSource (state)); }

    void processStereo (juce::AudioBuffer<float>& buffer)
    {
        engine.setParams (params());
        const bool bypassed = bypass->load() >= 0.5f;
        for (int start = 0; start < buffer.getNumSamples(); start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, buffer.getNumSamples() - start);
            float* data[] { buffer.getWritePointer (0, start), buffer.getWritePointer (1, start) };
            bypassMixer.capture (data, 2, len);
            engine.process (data[0], data[1], len);
            bypassMixer.mix (data, 2, len, bypassed);
        }
    }

    static void raise (std::atomic<float>& peak, float value)
    {
        if (value > peak.load())
            peak.store (value);
    }

    std::array<std::atomic<float>*, SalaDef::numParams> raw {};
    std::atomic<float>* bypass = nullptr;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> source { 0 };
    sala::RoomEngine engine;
    dsp::BypassMixer bypassMixer;
    MonoOutput monoOutput;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SalaProcessor)
};
