// Dobra: doubler estéreo para guitarra. Entrada mono ou estéreo, saída estéreo.
// Não usa ChannelFxProcessor porque cria um sinal estéreo a partir de um só.

#include "../../common/plugin/ParamSpec.h"
#include "../../common/ui/KnobEditor.h"
#include "DoublerEngine.h"

namespace
{
const std::vector<ParamSpec>& specs()
{
    static const std::vector<ParamSpec> s {
        { "detune",  "Desafina\xc3\xa7\xc3\xa3o", "Desafina\xc3\xa7\xc3\xa3o", 0.0f, 25.0f, 0.1f, 7.0f, 1, " cents" },
        { "delay",   "Atraso",           "Atraso",       0.0f,    40.0f,    0.1f, 15.0f,   1, " ms" },
        { "motion",  "Movimento",        "Movimento",    0.0f,    100.0f,   1.0f, 30.0f,   0, " %" },
        { "width",   "Largura",          "Largura",      0.0f,    100.0f,   1.0f, 100.0f,  0, " %" },
        { "lowcut",  "Corte de graves",  "Corte graves", 20.0f,   600.0f,   1.0f, 150.0f,  0, " Hz", true },
        { "highcut", "Corte de agudos",  "Corte agudos", 2000.0f, 20000.0f, 1.0f, 9000.0f, 0, " Hz", true },
        { "mix",     "Mix",              "Mix",          0.0f,    100.0f,   1.0f, 50.0f,   0, " %" },
        { "output",  "Sa\xc3\xad" "da",  "Sa\xc3\xad" "da", -12.0f, 12.0f,  0.1f, 0.0f,    1, " dB" },
    };
    return s;
}

class DobraProcessor final : public juce::AudioProcessor
{
public:
    DobraProcessor()
        : AudioProcessor (BusesProperties()
                              .withInput ("Entrada", juce::AudioChannelSet::stereo(), true)
                              .withOutput ("Saida", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "DOBRA", makeLayout (specs()))
    {
        for (const auto& s : specs())
            raw.push_back (state.getRawParameterValue (s.id));
    }

    void prepareToPlay (double sampleRate, int) override
    {
        engine.prepare (sampleRate);
        engine.setParams (readParams());
    }

    void releaseResources() override {}

    void reset() override
    {
        engine.reset();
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
        const float* inR = numIn > 1 ? buffer.getReadPointer (1) : nullptr;
        engine.process (buffer.getReadPointer (0), inR, buffer.getWritePointer (0), buffer.getWritePointer (1),
                        buffer.getNumSamples());
    }
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override
    {
        return new KnobEditor (*this, state, specs(), { "DOBRA", "doubler est\xc3\xa9reo para guitarra", 0xffe0913a, 4 });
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

private:
    dobra::Params readParams() const
    {
        dobra::Params p;
        p.detuneCents = raw[0]->load();
        p.delayMs     = raw[1]->load();
        p.motion      = raw[2]->load() / 100.0f;
        p.width       = raw[3]->load() / 100.0f;
        p.lowCutHz    = raw[4]->load();
        p.highCutHz   = raw[5]->load();
        p.mix         = raw[6]->load() / 100.0f;
        p.outputDb    = raw[7]->load();
        return p;
    }

    juce::AudioProcessorValueTreeState state;
    std::vector<std::atomic<float>*> raw;
    dobra::DoublerEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DobraProcessor)
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DobraProcessor();
}
