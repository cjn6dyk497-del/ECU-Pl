#pragma once

// Processador genérico para efeitos de guitarra que tratam cada canal
// separadamente (overdrive, fuzz, amp, delay, mola). Cuida de:
//   - parâmetros e salvamento/restauração do estado;
//   - entrada mono ou estéreo (mono -> estéreo duplica o canal);
//   - sobreamostragem 4x, quando o pedal pede (distorção sem aliasing);
//   - bypass sem clique, ligado ao bypass do DAW e à chave do pedal.
//
// Cada pedal fornece uma definição (ver plugins/<Nome>/<Nome>Def.h) com:
//   using Engine, Params; static constexpr bool oversample;
//   key, displayName, subtitle, index, isAmp; static specs(); static toParams (valores, HostInfo).

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "../dsp/BypassMixer.h"
#include "../ui/PedalEditor.h"
#include "ParamSpec.h"

template <typename Def>
class ChannelFxProcessor final : public juce::AudioProcessor
{
public:
    using Engine = typename Def::Engine;
    static constexpr int oversamplingStages = 2; // 2^2 = 4x

    ChannelFxProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "STATE", makeLayout (Def::specs()))
    {
        for (const auto& s : Def::specs())
            raw.push_back (state.getRawParameterValue (s.id));
        values.resize (raw.size());
        bypass = state.getRawParameterValue ("bypass");
    }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        maxBlock = juce::jmax (1, samplesPerBlock);
        double engineRate = sampleRate;

        if constexpr (Def::oversample)
        {
            oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
                2, oversamplingStages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
            oversampling->initProcessing (static_cast<std::size_t> (maxBlock));
            engineRate *= static_cast<double> (oversampling->getOversamplingFactor());
            setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));
        }

        bypassMixer.prepare (sampleRate, maxBlock, getLatencySamples());

        for (int ch = 0; ch < 2; ++ch)
        {
            auto& e = engines[static_cast<std::size_t> (ch)];
            prepareEngine (e, engineRate, ch, 0);
            e.setParams (currentParams());
        }
    }

    void releaseResources() override {}

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& e : engines)
            e.reset();
        bypassMixer.reset();
    }

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto in = layouts.getMainInputChannelSet();
        const auto out = layouts.getMainOutputChannelSet();
        const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
        const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
        return inOk && outOk && in.size() <= out.size();
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;

        const int numIn = getTotalNumInputChannels();
        const int numOut = getTotalNumOutputChannels();
        int channels = juce::jmin (numIn, 2, buffer.getNumChannels());
        if (channels == 0)
        {
            buffer.clear();
            return;
        }

        // Guitarra mono numa trilha estéreo: copia para o outro lado antes, para
        // a mola (que soa diferente em cada lado) abrir o estéreo.
        if (channels == 1 && numOut > 1 && buffer.getNumChannels() > 1)
        {
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
            channels = 2;
        }

        const auto params = currentParams();
        const bool bypassed = bypass->load() >= 0.5f;
        for (auto& e : engines)
            e.setParams (params);

        juce::dsp::AudioBlock<float> whole (buffer);
        auto block = whole.getSubsetChannelBlock (0, static_cast<std::size_t> (channels));

        // Em pedaços de no máximo maxBlock amostras (alguns hosts mandam blocos maiores).
        for (std::size_t start = 0; start < block.getNumSamples(); start += static_cast<std::size_t> (maxBlock))
        {
            const auto len = juce::jmin (static_cast<std::size_t> (maxBlock), block.getNumSamples() - start);
            auto chunk = block.getSubBlock (start, len);
            float* data[] { chunk.getChannelPointer (0), chunk.getChannelPointer (channels > 1 ? 1 : 0) };
            bypassMixer.capture (data, channels, static_cast<int> (len));

            if constexpr (Def::oversample)
            {
                auto up = oversampling->processSamplesUp (chunk);
                processEngines (up);
                oversampling->processSamplesDown (chunk);
            }
            else
            {
                processEngines (chunk);
            }
            bypassMixer.mix (data, channels, static_cast<int> (len), bypassed);
        }
    }
    using AudioProcessor::processBlock;

    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override
    {
        return new PedalEditor (*this, state, makePedalInfo<Def>());
    }
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return Def::oversample ? 0.0 : 8.0; }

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
    void processEngines (juce::dsp::AudioBlock<float>& block)
    {
        for (std::size_t ch = 0; ch < block.getNumChannels(); ++ch)
        {
            auto* data = block.getChannelPointer (ch);
            auto& engine = engines[ch];
            for (std::size_t i = 0; i < block.getNumSamples(); ++i)
                data[i] = engine.process (data[i]);
        }
    }

    typename Def::Params currentParams()
    {
        for (std::size_t i = 0; i < raw.size(); ++i)
            values[i] = raw[i]->load();
        return Def::toParams (values, readHostInfo (*this));
    }

    std::vector<std::atomic<float>*> raw;
    std::vector<float> values;
    std::array<Engine, 2> engines;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    dsp::BypassMixer bypassMixer;
    std::atomic<float>* bypass = nullptr;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelFxProcessor)
};
