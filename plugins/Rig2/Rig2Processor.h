#pragma once

// Rig 2: compressor, pedais, cinco cabeçotes, cinco caixas com microfone, e o lugar onde tudo está ligado.

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include "../../common/dsp/BypassMixer.h"
#include "../../common/plugin/MonoOutput.h"
#include "../../common/plugin/Presets.h"
#include "../Sala/RoomEngine.h"
#include "Rig2Def.h"

class Rig2Processor final : public juce::AudioProcessor
{
public:
    Rig2Processor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override; // Rig2Editor.cpp
    bool hasEditor() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Os blocos montados, na ordem do sinal (thread da janela). Salvo junto com o projeto.
    rig2::Chain getChain() const;
    void setChain (const rig2::Chain&);
    static juce::String chainToString (const rig2::Chain&);
    static rig2::Chain chainFromString (const juce::String&); // texto vazio ou inválido: a cadeia de fábrica

    // Medidores: o maior valor desde a última leitura.
    float takeInputPeak() { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }
    float reductionDb() const { return reduction.load(); } // compressor
    float gateGain() const { return gateLevel.load(); }

    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    rig2::Settings readSettings();
    rig2::RoomSettings readRoom() const;
    void processStereo (juce::AudioBuffer<float>&);
    void processRoom (float* left, float* right, int n);

    template <typename Def>
    auto readUnit (int unit, const HostInfo& host)
    {
        const auto& from = raw[static_cast<std::size_t> (unit)];
        scratch.resize (from.size());
        for (std::size_t i = 0; i < from.size(); ++i)
            scratch[i] = from[i]->load();
        return Def::toParams (scratch, host);
    }

    rig2::Rig2Engine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    sala::RoomEngine room;
    dsp::BypassMixer bypassMixer;
    MonoOutput monoOutput;
    int maxBlock = 512;
    int roomSilence = 0, roomSleepAfter = 48000, roomWarmUp = 0, roomWarmUpTime = 9600;
    bool roomAsleep = false;

    std::array<std::vector<std::atomic<float>*>, rig2::numUnits> raw;
    std::array<std::atomic<float>*, rig2::numUnits> onRaw {};
    std::vector<std::atomic<float>*> globals; // na ordem de GlobalDef
    std::atomic<float>* bypass = nullptr;
    juce::SmoothedValue<float> width { 1.0f }, outputGain { 1.0f };
    std::vector<float> scratch;
    std::atomic<juce::uint64> packedChain { 0 };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, reduction { 0.0f }, gateLevel { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Rig2Processor)
};
