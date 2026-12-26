#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "../../common/dsp/BypassMixer.h"
#include "../../common/plugin/MonoOutput.h"
#include "CoroDef.h"
#include "CoroEngine.h"

class CoroProcessor final : public juce::AudioProcessor
{
public:
    CoroProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "CORO", createLayout())
    {
        const auto& modules = corodef::modules();
        for (std::size_t m = 0; m < modules.size(); ++m)
        {
            onRaw[m] = state.getRawParameterValue (onParamId (static_cast<int> (m)));
            for (const auto& c : modules[m].controls)
                bindings.push_back ({ state.getRawParameterValue (paramId (static_cast<int> (m), c)), c.set });
        }
        for (const auto& c : corodef::globals())
            bindings.push_back ({ state.getRawParameterValue (c.spec.id), c.set });
        bypass = state.getRawParameterValue ("bypass");
        haloDecay = state.getRawParameterValue ("halo_decay");
        haloFreeze = state.getRawParameterValue ("halo_freeze");
    }

    static juce::String onParamId (int module)
    {
        return juce::String (corodef::modules()[static_cast<std::size_t> (module)].key) + "_on";
    }
    static juce::String paramId (int module, const CoroControl& c)
    {
        return juce::String (corodef::modules()[static_cast<std::size_t> (module)].key) + "_" + c.spec.id;
    }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        maxBlock = juce::jmax (1, samplesPerBlock);
        monoOutput.prepare (maxBlock);
        engine.prepare (sampleRate, maxBlock);
        engine.setSettings (readSettings ({}));
        setLatencySamples (engine.latencySamples());
        bypassMixer.prepare (sampleRate, maxBlock, engine.latencySamples());
        prepared = true;
    }

    void releaseResources() override {}

    void reset() override
    {
        engine.reset();
        bypassMixer.reset();
        detected.store (0.0f);
        target.store (0.0f);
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
        const bool monoTrack = getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() == 1;
        if (! prepared || getTotalNumInputChannels() == 0 || buffer.getNumChannels() < (monoTrack ? 1 : 2))
        {
            buffer.clear();
            return;
        }

        // O motor avança a posição da música sozinho entre as fatias.
        engine.setSettings (readSettings (readHostInfo (*this)));

        if (monoTrack)
        {
            monoOutput.process (buffer, [this] (juce::AudioBuffer<float>& part) { processStereo (part); });
        }
        else
        {
            // No app avulso o microfone chega em só uma das entradas da interface: soma as duas.
            const bool sumInputs = wrapperType == wrapperType_Standalone && getTotalNumInputChannels() == 2;
            if (sumInputs)
                buffer.addFrom (0, 0, buffer, 1, 0, buffer.getNumSamples());
            if (sumInputs || getTotalNumInputChannels() == 1)
                buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
            processStereo (buffer);
        }
        detected.store (static_cast<float> (engine.detectedHz()));
        target.store (static_cast<float> (engine.targetHz()));
    }
    using AudioProcessor::processBlock;

    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override; // em CoroEditor.cpp
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }

    double getTailLengthSeconds() const override
    {
        double seconds = 1.0;
        if (onRaw[coro::reverse]->load() >= 0.5f)
            seconds += 8.0;
        if (onRaw[coro::halo]->load() >= 0.5f)
            seconds += haloFreeze->load() >= 0.5f ? 30.0 : 1.5 * static_cast<double> (haloDecay->load());
        return seconds;
    }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    // Parâmetros, nome do preset e layout da janela, tudo no mesmo estado.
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

    // Para a janela: picos desde a última leitura e altura da voz (0 = sem nota).
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    float getDetectedHz() const { return detected.load(); }
    float getTargetHz() const { return target.load(); }
    coro::KeyFinder& getKeyFinder() { return engine.getKeyFinder(); }

    coro::Settings readSettings (const HostInfo& host) const
    {
        coro::Settings s;
        for (const auto& b : bindings)
            b.set (s, b.value->load());
        for (std::size_t m = 0; m < onRaw.size(); ++m)
            corodef::modules()[m].setOn (s, onRaw[m]->load() >= 0.5f);
        s.context.bpm = host.bpm;
        s.context.ppq = host.ppq;
        s.context.playing = host.playing;
        return s;
    }

    juce::AudioProcessorValueTreeState state;

private:
    struct Binding
    {
        std::atomic<float>* value;
        void (*set) (coro::Settings&, float);
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        const auto specsOf = [] (const std::vector<CoroControl>& controls) {
            std::vector<ParamSpec> specs;
            for (const auto& c : controls)
                specs.push_back (c.spec);
            return specs;
        };
        addParams (layout, specsOf (corodef::globals()));
        for (const auto& m : corodef::modules())
        {
            const juce::String key (m.key), name (m.name);
            layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { key + "_on", 1 }, name + ": On", false));
            addParams (layout, specsOf (m.controls), key + "_", name + ": ");
        }
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
        return layout;
    }

    static void keepMax (std::atomic<float>& a, float v)
    {
        float old = a.load();
        while (v > old && ! a.compare_exchange_weak (old, v)) {}
    }

    void processStereo (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const bool bypassed = bypass->load() >= 0.5f;
        keepMax (inputPeak, juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)));
        for (int start = 0; start < n; start += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - start);
            float* data[] { buffer.getWritePointer (0, start), buffer.getWritePointer (1, start) };
            bypassMixer.capture (data, 2, len);
            engine.process (data[0], data[1], len);
            bypassMixer.mix (data, 2, len, bypassed);
        }
        keepMax (outputPeak, juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)));
    }

    coro::CoroEngine engine;
    dsp::BypassMixer bypassMixer;
    MonoOutput monoOutput;
    int maxBlock = 512;
    bool prepared = false;

    std::vector<Binding> bindings;
    std::array<std::atomic<float>*, coro::numEffects> onRaw {};
    std::atomic<float>*bypass = nullptr, *haloDecay = nullptr, *haloFreeze = nullptr;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, detected { 0.0f }, target { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CoroProcessor)
};
