#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "../Brasa/BrasaDef.h"
#include "../Dobra/DobraDef.h"
#include "../Eco/EcoDef.h"
#include "../Faisca/FaiscaDef.h"
#include "../Mola/MolaDef.h"
#include "../Valvula/ValvulaDef.h"
#include "RigEngine.h"

// Informações de cada pedal para o Rig: chave dos parâmetros, nome e cor.
struct PedalInfo
{
    const char* key;
    const char* name;
    const char* subtitle;
    const std::vector<ParamSpec>* specs;
    juce::uint32 colour;
    int columns;
};

const std::array<PedalInfo, rig::numPedals>& pedalInfo();

class RigProcessor final : public juce::AudioProcessor
{
public:
    RigProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Ordem da cadeia (thread da interface). Salva junto com o preset.
    rig::Order getOrder() const;
    void setOrder (const rig::Order&);
    void movePedal (int pedal, int direction);

    // Layout da janela (Oficina, Estúdio, Tweed), salvo junto com o projeto.
    int getSkin() const;
    void setSkin (int);

    // Picos de entrada e saída desde a última leitura (medidores da janela).
    float takeInputPeak()  { return inputPeak.exchange (0.0f); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f); }

    static juce::String onParamId (int pedal);

    juce::AudioProcessorValueTreeState state;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    rig::Settings readSettings();
    void storeOrder (const rig::Order&);

    template <typename Def>
    typename Def::Params readPedal (int pedal, const HostInfo&);

    rig::RigEngine engine;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    int maxBlock = 512;

    std::array<std::vector<std::atomic<float>*>, rig::numPedals> raw;
    std::array<std::atomic<float>*, rig::numPedals> onRaw {};
    std::vector<float> scratch;
    std::atomic<juce::uint32> packedOrder { 0 };
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RigProcessor)
};
