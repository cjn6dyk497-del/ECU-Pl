#pragma once

// Processador genérico para efeitos de guitarra que tratam cada canal
// separadamente (overdrive, fuzz, amp). Cuida de:
//   - parâmetros e salvamento/restauração do estado;
//   - entrada mono ou estéreo (mono -> estéreo duplica o canal);
//   - sobreamostragem 4x para a distorção não gerar aliasing.
//
// Cada plugin fornece uma classe Traits com:
//   using Engine = ...;                         // prepare/reset/setParams/process(float)
//   using Params = ...;                         // o que Engine::setParams recebe
//   static const std::vector<ParamSpec>& specs();
//   static EditorStyle style();
//   static Params toParams (const std::vector<float>& values); // na ordem de specs()

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "../ui/KnobEditor.h"
#include "ParamSpec.h"

template <typename Traits>
class ChannelFxProcessor final : public juce::AudioProcessor
{
public:
    using Engine = typename Traits::Engine;
    static constexpr int oversamplingStages = 2; // 2^2 = 4x

    ChannelFxProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Saida", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "STATE", makeLayout (Traits::specs()))
    {
        for (const auto& s : Traits::specs())
            raw.push_back (state.getRawParameterValue (s.id));
        values.resize (raw.size());
    }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override
    {
        maxBlock = juce::jmax (1, samplesPerBlock);
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            2, oversamplingStages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        oversampling->initProcessing (static_cast<std::size_t> (maxBlock));

        const double osRate = sampleRate * static_cast<double> (oversampling->getOversamplingFactor());
        for (auto& e : engines)
        {
            e.prepare (osRate);
            e.setParams (currentParams());
        }
        setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));
    }

    void releaseResources() override {}

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& e : engines)
            e.reset();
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
        const int channels = juce::jmin (numIn, 2, buffer.getNumChannels());
        if (channels == 0 || oversampling == nullptr)
        {
            buffer.clear();
            return;
        }

        const auto params = currentParams();
        for (auto& e : engines)
            e.setParams (params);

        juce::dsp::AudioBlock<float> whole (buffer);
        auto block = whole.getSubsetChannelBlock (0, static_cast<std::size_t> (channels));

        // Em pedaços de no máximo maxBlock amostras (alguns hosts mandam blocos maiores).
        for (std::size_t start = 0; start < block.getNumSamples(); start += static_cast<std::size_t> (maxBlock))
        {
            const auto len = juce::jmin (static_cast<std::size_t> (maxBlock), block.getNumSamples() - start);
            auto chunk = block.getSubBlock (start, len);
            auto up = oversampling->processSamplesUp (chunk);

            for (std::size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* data = up.getChannelPointer (ch);
                auto& engine = engines[ch];
                for (std::size_t i = 0; i < up.getNumSamples(); ++i)
                    data[i] = engine.process (data[i]);
            }

            oversampling->processSamplesDown (chunk);
        }

        // Guitarra mono numa trilha estéreo: copia para o outro lado.
        if (channels == 1 && numOut > 1 && buffer.getNumChannels() > 1)
            buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    }
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override
    {
        return new KnobEditor (*this, state, Traits::specs(), Traits::style());
    }
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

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
    typename Traits::Params currentParams()
    {
        for (std::size_t i = 0; i < raw.size(); ++i)
            values[i] = raw[i]->load();
        return Traits::toParams (values);
    }

    std::vector<std::atomic<float>*> raw;
    std::vector<float> values;
    std::array<Engine, 2> engines;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    int maxBlock = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelFxProcessor)
};
