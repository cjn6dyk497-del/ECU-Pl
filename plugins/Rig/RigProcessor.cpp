#include "RigProcessor.h"
#include "RigEditor.h"

namespace
{
const juce::Identifier orderProperty { "order" };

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
        makePedalInfo<FaiscaDef>(),
        makePedalInfo<BrasaDef>(),
        makePedalInfo<ValvulaDef>(),
        makePedalInfo<DobraDef>(),
        makePedalInfo<EcoDef>(),
        makePedalInfo<MolaDef>(),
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
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { outputModeId, 1 }, "Output Mode",
                                                              juce::StringArray { "Stereo", "Mono" }, 0));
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
    outputMode = state.getRawParameterValue (outputModeId);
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
    monoOutput.prepare (maxBlock);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing (static_cast<std::size_t> (maxBlock));
    const auto factor = static_cast<int> (oversampling->getOversamplingFactor());
    engine.prepare (sampleRate * factor, maxBlock * factor);
    engine.reset();
    engine.setSettings (readSettings());
    width.reset (sampleRate, 0.02);
    width.setCurrentAndTargetValue (outputMode->load() >= 0.5f ? 0.0f : 1.0f);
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
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && out == mono) || (out == stereo && (in == mono || in == stereo));
}

void RigProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const bool monoTrack = getTotalNumInputChannels() == 1 && getTotalNumOutputChannels() == 1;
    if (getTotalNumInputChannels() == 0 || buffer.getNumChannels() < (monoTrack ? 1 : 2) || oversampling == nullptr)
    {
        buffer.clear();
        return;
    }
    if (monoTrack)
    {
        monoOutput.process (buffer, [this] (juce::AudioBuffer<float>& part) { processStereo (part); });
        return;
    }
    // No app avulso a guitarra chega em só uma das entradas da interface: soma as
    // duas para que funcione em qualquer uma e saia dos dois lados.
    const bool sumInputs = wrapperType == wrapperType_Standalone && getTotalNumInputChannels() == 2;
    if (sumInputs)
        buffer.addFrom (0, 0, buffer, 1, 0, buffer.getNumSamples());
    if (sumInputs || getTotalNumInputChannels() == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    processStereo (buffer);
}

void RigProcessor::processStereo (juce::AudioBuffer<float>& buffer)
{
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

    // Mono: a mesma soma dos dois lados em cada canal, com transição sem clique.
    width.setTargetValue (outputMode->load() >= 0.5f ? 0.0f : 1.0f);
    if (width.isSmoothing() || width.getTargetValue() < 0.5f)
    {
        auto* l = buffer.getWritePointer (0);
        auto* r = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * width.getNextValue();
            l[i] = mid + side;
            r[i] = mid - side;
        }
    }
    keepMax (outputPeak, juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)));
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
