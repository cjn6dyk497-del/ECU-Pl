#include "RigProcessor.h"
#include "RigEditor.h"

namespace
{
const juce::Identifier orderProperty { "order" };
const juce::Identifier skinProperty { "skin" };

juce::uint32 pack (const rig::Order& o)
{
    juce::uint32 v = 0;
    for (int i = 0; i < rig::numPedals; ++i)
        v |= static_cast<juce::uint32> (o[static_cast<std::size_t> (i)]) << (3 * i);
    return v;
}

rig::Order unpack (juce::uint32 v)
{
    rig::Order o {};
    for (int i = 0; i < rig::numPedals; ++i)
        o[static_cast<std::size_t> (i)] = static_cast<int> ((v >> (3 * i)) & 7u);
    return o;
}

juce::String orderToString (const rig::Order& o)
{
    juce::StringArray keys;
    for (int p : o)
        keys.add (pedalInfo()[static_cast<std::size_t> (p)].key);
    return keys.joinIntoString (",");
}

rig::Order orderFromString (const juce::String& s)
{
    const auto keys = juce::StringArray::fromTokens (s, ",", "");
    rig::Order o {};
    if (keys.size() != rig::numPedals)
        return rig::defaultOrder();
    for (int i = 0; i < rig::numPedals; ++i)
    {
        int found = -1;
        for (int p = 0; p < rig::numPedals; ++p)
            if (keys[i] == pedalInfo()[static_cast<std::size_t> (p)].key)
                found = p;
        o[static_cast<std::size_t> (i)] = found;
    }
    return rig::isValidOrder (o) ? o : rig::defaultOrder();
}
} // namespace

const std::array<PedalInfo, rig::numPedals>& pedalInfo()
{
    static const std::array<PedalInfo, rig::numPedals> info { {
        { FaiscaDef::key, FaiscaDef::displayName, FaiscaDef::style().subtitle, &FaiscaDef::specs(), 0xffc89b2c, 5 },
        { BrasaDef::key, BrasaDef::displayName, BrasaDef::style().subtitle, &BrasaDef::specs(), 0xffb5402f, 5 },
        { ValvulaDef::key, ValvulaDef::displayName, ValvulaDef::style().subtitle, &ValvulaDef::specs(), 0xffd9c9a3, 5 },
        { DobraDef::key, DobraDef::displayName, DobraDef::style().subtitle, &DobraDef::specs(), 0xff4f9a8f, 5 },
        { EcoDef::key, EcoDef::displayName, EcoDef::style().subtitle, &EcoDef::specs(), 0xffd8cdb4, 4 },
        { MolaDef::key, MolaDef::displayName, MolaDef::style().subtitle, &MolaDef::specs(), 0xffd07a45, 3 },
    } };
    return info;
}

juce::String RigProcessor::onParamId (int pedal)
{
    return juce::String (pedalInfo()[static_cast<std::size_t> (pedal)].key) + "_on";
}

juce::AudioProcessorValueTreeState::ParameterLayout RigProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const rig::Settings defaults;
    for (int p = 0; p < rig::numPedals; ++p)
    {
        const auto& info = pedalInfo()[static_cast<std::size_t> (p)];
        const auto name = utf8 (info.name);
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { onParamId (p), 1 },
                                                                name + ": On", defaults.on[static_cast<std::size_t> (p)]));
        addParams (layout, *info.specs, juce::String (info.key) + "_", name + ": ");
    }
    return layout;
}

RigProcessor::RigProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RIG", createLayout())
{
    for (int p = 0; p < rig::numPedals; ++p)
    {
        const auto& info = pedalInfo()[static_cast<std::size_t> (p)];
        onRaw[static_cast<std::size_t> (p)] = state.getRawParameterValue (onParamId (p));
        for (const auto& s : *info.specs)
            raw[static_cast<std::size_t> (p)].push_back (state.getRawParameterValue (juce::String (info.key) + "_" + s.id));
    }
    storeOrder (rig::defaultOrder());
}

template <typename Def>
typename Def::Params RigProcessor::readPedal (int pedal, const HostInfo& host)
{
    const auto& ptrs = raw[static_cast<std::size_t> (pedal)];
    scratch.resize (ptrs.size());
    for (std::size_t i = 0; i < ptrs.size(); ++i)
        scratch[i] = ptrs[i]->load();
    return Def::toParams (scratch, host);
}

rig::Settings RigProcessor::readSettings()
{
    const auto host = readHostInfo (*this);
    rig::Settings s;
    s.faisca  = readPedal<FaiscaDef> (rig::faisca, host);
    s.brasa   = readPedal<BrasaDef> (rig::brasa, host);
    s.valvula = readPedal<ValvulaDef> (rig::valvula, host);
    s.dobra   = readPedal<DobraDef> (rig::dobra, host);
    s.eco     = readPedal<EcoDef> (rig::eco, host);
    s.mola    = readPedal<MolaDef> (rig::mola, host);
    for (std::size_t p = 0; p < rig::numPedals; ++p)
        s.on[p] = onRaw[p]->load() >= 0.5f;
    s.order = unpack (packedOrder.load());
    return s;
}

void RigProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (1, samplesPerBlock);
    scratch.reserve (16);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing (static_cast<std::size_t> (maxBlock));
    const auto factor = static_cast<int> (oversampling->getOversamplingFactor());
    engine.prepare (sampleRate * factor, maxBlock * factor);
    engine.reset();
    engine.setSettings (readSettings());
    setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));
}

void RigProcessor::reset()
{
    if (oversampling != nullptr)
        oversampling->reset();
    engine.reset();
}

bool RigProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void RigProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (getTotalNumInputChannels() == 0 || buffer.getNumChannels() < 2 || oversampling == nullptr)
    {
        buffer.clear();
        return;
    }
    if (getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());

    engine.setSettings (readSettings());

    const auto n = buffer.getNumSamples();
    auto keepMax = [] (std::atomic<float>& a, float v) {
        float old = a.load();
        while (v > old && ! a.compare_exchange_weak (old, v)) {}
    };
    keepMax (inputPeak, juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)));

    juce::dsp::AudioBlock<float> whole (buffer);
    auto block = whole.getSubsetChannelBlock (0, 2);
    for (std::size_t start = 0; start < block.getNumSamples(); start += static_cast<std::size_t> (maxBlock))
    {
        const auto len = juce::jmin (static_cast<std::size_t> (maxBlock), block.getNumSamples() - start);
        auto chunk = block.getSubBlock (start, len);
        auto up = oversampling->processSamplesUp (chunk);
        engine.process (up.getChannelPointer (0), up.getChannelPointer (1), static_cast<int> (up.getNumSamples()));
        oversampling->processSamplesDown (chunk);
    }
    keepMax (outputPeak, juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)));
}

int RigProcessor::getSkin() const
{
    return juce::jlimit (0, 2, static_cast<int> (state.state.getProperty (skinProperty, 0)));
}

void RigProcessor::setSkin (int s)
{
    state.state.setProperty (skinProperty, juce::jlimit (0, 2, s), nullptr);
}

rig::Order RigProcessor::getOrder() const
{
    return unpack (packedOrder.load());
}

void RigProcessor::storeOrder (const rig::Order& o)
{
    packedOrder.store (pack (o));
    state.state.setProperty (orderProperty, orderToString (o), nullptr);
}

void RigProcessor::setOrder (const rig::Order& o)
{
    if (rig::isValidOrder (o))
        storeOrder (o);
}

void RigProcessor::movePedal (int pedal, int direction)
{
    auto o = getOrder();
    for (int i = 0; i < rig::numPedals; ++i)
    {
        if (o[static_cast<std::size_t> (i)] != pedal)
            continue;
        const int j = i + direction;
        if (j >= 0 && j < rig::numPedals)
            std::swap (o[static_cast<std::size_t> (i)], o[static_cast<std::size_t> (j)]);
        break;
    }
    setOrder (o);
}

void RigProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    state.state.setProperty (orderProperty, orderToString (getOrder()), nullptr);
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void RigProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (state.state.getType()))
        {
            state.replaceState (juce::ValueTree::fromXml (*xml));
            storeOrder (orderFromString (state.state.getProperty (orderProperty).toString()));
        }
    }
}

juce::AudioProcessorEditor* RigProcessor::createEditor()
{
    return new RigEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RigProcessor();
}
