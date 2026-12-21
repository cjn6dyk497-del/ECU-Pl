// Dobra: doubler estéreo para guitarra. Entrada mono ou estéreo, saída estéreo.
// Não usa ChannelFxProcessor porque cria um sinal estéreo a partir de um só.

#include "../../common/ui/KnobEditor.h"
#include "DobraDef.h"

namespace
{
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
        return new KnobEditor (*this, state, DobraDef::specs(), DobraDef::style());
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
    dobra::Params readParams()
    {
        for (std::size_t i = 0; i < raw.size(); ++i)
            values[i] = raw[i]->load();
        return DobraDef::toParams (values, readHostInfo (*this));
    }

    juce::AudioProcessorValueTreeState state;
    std::vector<std::atomic<float>*> raw;
    std::vector<float> values;
    dobra::DoublerEngine engine;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DobraProcessor)
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DobraProcessor();
}
