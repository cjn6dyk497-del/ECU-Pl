#include "Rig2Processor.h"

namespace
{
const juce::Identifier orderProperty { "order" };
enum Global { gInput, gGate, gRoomOn, gPlace, gMix, gDistance, gDecay, gTone, gOutput, gOutputMode };

// A ordem completa e o que está montado, num número só: a thread do som nunca lê metade de uma troca.
// Quatro bits para cada um dos doze primeiros (o último é o que sobra) e um bit de presença para cada bloco.
struct Mounted
{
    rig2::Order order = rig2::defaultOrder();
    std::array<bool, rig2::numUnits> present {};
};
constexpr int written = rig2::numUnits - 1;
static_assert (rig2::numUnits <= 16 && 4 * written + rig2::numUnits <= 64);

juce::uint64 pack (const Mounted& m)
{
    juce::uint64 v = 0;
    for (int i = 0; i < written; ++i)
        v |= static_cast<juce::uint64> (m.order[static_cast<std::size_t> (i)]) << (4 * i);
    for (int u = 0; u < rig2::numUnits; ++u)
        v |= static_cast<juce::uint64> (m.present[static_cast<std::size_t> (u)] ? 1 : 0) << (4 * written + u);
    return v;
}

Mounted unpack (juce::uint64 v)
{
    Mounted m;
    int rest = rig2::numUnits * (rig2::numUnits - 1) / 2;
    for (int i = 0; i < written; ++i)
        rest -= m.order[static_cast<std::size_t> (i)] = static_cast<int> ((v >> (4 * i)) & 15u);
    m.order.back() = rest;
    for (int u = 0; u < rig2::numUnits; ++u)
        m.present[static_cast<std::size_t> (u)] = ((v >> (4 * written + u)) & 1u) != 0;
    return m;
}

void keepMax (std::atomic<float>& peak, float value)
{
    float old = peak.load();
    while (value > old && ! peak.compare_exchange_weak (old, value)) {}
}
} // namespace

juce::String Rig2Processor::chainToString (const rig2::Chain& c)
{
    juce::StringArray keys;
    for (int u : c)
        keys.add (rig2::unitInfo()[static_cast<std::size_t> (u)].key);
    return keys.joinIntoString (",");
}

rig2::Chain Rig2Processor::chainFromString (const juce::String& text)
{
    rig2::Chain c;
    for (const auto& key : juce::StringArray::fromTokens (text, ",", ""))
    {
        int found = -1;
        for (int u = 0; u < rig2::numUnits; ++u)
            if (key == rig2::unitInfo()[static_cast<std::size_t> (u)].key)
                found = u;
        c.push_back (found);
    }
    return rig2::isValidChain (c) ? c : rig2::defaultChain();
}

juce::AudioProcessorValueTreeState::ParameterLayout Rig2Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const rig2::Settings defaults;
    for (int u = 0; u < rig2::numUnits; ++u)
    {
        const auto& info = rig2::unitInfo()[static_cast<std::size_t> (u)];
        const auto name = utf8 (info.name);
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { rig2::onId (u), 1 }, name + ": On", defaults.on[static_cast<std::size_t> (u)]));
        addParams (layout, *info.specs, juce::String (info.key) + "_", name + ": ");
    }
    addParams (layout, rig2::GlobalDef::specs());
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

Rig2Processor::Rig2Processor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "RIG2", createLayout())
{
    for (int u = 0; u < rig2::numUnits; ++u)
    {
        onRaw[static_cast<std::size_t> (u)] = state.getRawParameterValue (rig2::onId (u));
        for (const auto& s : *rig2::unitInfo()[static_cast<std::size_t> (u)].specs)
            raw[static_cast<std::size_t> (u)].push_back (state.getRawParameterValue (rig2::paramId (u, s.id)));
    }
    for (const auto& s : rig2::GlobalDef::specs())
        globals.push_back (state.getRawParameterValue (s.id));
    bypass = state.getRawParameterValue ("bypass");
    scratch.reserve (32);
    packedChain.store (pack ({}));
    setChain (rig2::defaultChain());
}

rig2::Settings Rig2Processor::readSettings()
{
    const auto host = readHostInfo (*this);
    rig2::Settings s;
    s.inputDb = globals[gInput]->load();
    s.gate = globals[gGate]->load();
    s.comp = readUnit<PunhoDef> (rig2::comp, host);
    s.fuzz = readUnit<rig2::FuzzDef> (rig2::fuzz, host);
    s.drive = readUnit<rig2::DriveDef> (rig2::drive, host);
    s.amp = readUnit<rig2::AmpDef> (rig2::amp, host);
    s.doubler = readUnit<rig2::DoublerDef> (rig2::doubler, host);
    s.echo = readUnit<rig2::EchoDef> (rig2::echo, host);
    s.spring = readUnit<rig2::SpringDef> (rig2::spring, host);
    s.dist = readUnit<rig2::DistortionDef> (rig2::dist, host);
    s.mod = readUnit<rig2::ModulationDef> (rig2::mod, host);
    s.trem = readUnit<rig2::TremoloDef> (rig2::trem, host);
    s.wah = readUnit<rig2::WahDef> (rig2::wah, host);
    s.octave = readUnit<rig2::OctaveDef> (rig2::octave, host);
    s.ambience = readUnit<rig2::AmbienceDef> (rig2::ambience, host);
    const auto mounted = unpack (packedChain.load());
    for (std::size_t u = 0; u < rig2::numUnits; ++u)
        s.on[u] = onRaw[u]->load() >= 0.5f && mounted.present[u];
    s.order = mounted.order;
    return s;
}

rig2::RoomSettings Rig2Processor::readRoom() const
{
    return { globals[gRoomOn]->load() >= 0.5f, juce::roundToInt (globals[gPlace]->load()), globals[gMix]->load(),
             globals[gDistance]->load(), globals[gDecay]->load(), globals[gTone]->load() };
}

void Rig2Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (1, samplesPerBlock);
    monoOutput.prepare (maxBlock);
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing (static_cast<std::size_t> (maxBlock));
    const auto factor = static_cast<int> (oversampling->getOversamplingFactor());
    engine.prepare (sampleRate * factor, maxBlock * factor);
    engine.setSettings (readSettings());

    room.setParams (rig2::toRoom (readRoom()));
    room.prepare (sampleRate, maxBlock);
    room.setParams (rig2::toRoom (readRoom()));
    roomSleepAfter = juce::roundToInt (sampleRate * 0.5);
    roomWarmUpTime = juce::roundToInt (sampleRate * 0.2);
    roomSilence = 0;
    roomWarmUp = 0;
    roomAsleep = false;

    const int latency = juce::roundToInt (oversampling->getLatencyInSamples());
    bypassMixer.prepare (sampleRate, maxBlock, latency);
    width.reset (sampleRate, 0.02);
    width.setCurrentAndTargetValue (globals[gOutputMode]->load() >= 0.5f ? 0.0f : 1.0f);
    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (globals[gOutput]->load()));
    setLatencySamples (latency);
}

void Rig2Processor::reset()
{
    if (oversampling != nullptr)
        oversampling->reset();
    engine.reset();
    room.reset();
    bypassMixer.reset();
}

bool Rig2Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (in == mono && out == mono) || (out == stereo && (in == mono || in == stereo));
}

void Rig2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const bool monoTrack = numIn == 1 && getTotalNumOutputChannels() == 1;
    if (numIn == 0 || buffer.getNumChannels() < (monoTrack ? 1 : 2) || oversampling == nullptr)
    {
        buffer.clear();
        return;
    }
    if (monoTrack)
    {
        monoOutput.process (buffer, [this] (juce::AudioBuffer<float>& part) { processStereo (part); });
        return;
    }
    // No app avulso a guitarra chega em só uma das entradas da interface: soma as duas.
    const bool sumInputs = wrapperType == wrapperType_Standalone && numIn == 2;
    if (sumInputs)
        buffer.addFrom (0, 0, buffer, 1, 0, buffer.getNumSamples());
    if (sumInputs || numIn == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    processStereo (buffer);
}

void Rig2Processor::processRoom (float* left, float* right, int n)
{
    auto settings = readRoom();
    if (settings.on && settings.mix > 0.0f)
    {
        if (roomAsleep) // acorda vazia e com a mistura em zero, para entrar sem clique
        {
            auto silent = settings;
            silent.on = false;
            room.setParams (rig2::toRoom (silent));
            room.reset();
            roomAsleep = false;
            roomWarmUp = roomWarmUpTime;
        }
        roomSilence = 0;
    }
    else if (! roomAsleep)
    {
        roomSilence += n;
        roomAsleep = roomSilence > roomSleepAfter;
    }
    if (roomAsleep)
        return; // desligada: não gasta CPU
    if (roomWarmUp > 0) // as primeiras reflexões começam a andar antes de serem ouvidas
    {
        roomWarmUp -= n;
        settings.on = false;
    }
    room.setParams (rig2::toRoom (settings));
    room.process (left, right, n);
}

void Rig2Processor::processStereo (juce::AudioBuffer<float>& buffer)
{
    engine.setSettings (readSettings());
    const int n = buffer.getNumSamples();
    const auto magnitude = [&buffer, n] { return juce::jmax (buffer.getMagnitude (0, 0, n), buffer.getMagnitude (1, 0, n)); };
    keepMax (inputPeak, magnitude() * juce::Decibels::decibelsToGain (globals[gInput]->load()));
    const bool bypassed = bypass->load() >= 0.5f;
    width.setTargetValue (globals[gOutputMode]->load() >= 0.5f ? 0.0f : 1.0f);
    outputGain.setTargetValue (juce::Decibels::decibelsToGain (globals[gOutput]->load()));

    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - start);
        float* data[] { buffer.getWritePointer (0, start), buffer.getWritePointer (1, start) };
        bypassMixer.capture (data, 2, len);

        juce::dsp::AudioBlock<float> block (data, 2, static_cast<std::size_t> (len));
        auto up = oversampling->processSamplesUp (block);
        engine.process (up.getChannelPointer (0), up.getChannelPointer (1), static_cast<int> (up.getNumSamples()));
        oversampling->processSamplesDown (block);
        processRoom (data[0], data[1], len);

        for (int i = 0; i < len; ++i)
        {
            const float g = outputGain.getNextValue(), w = width.getNextValue();
            const float mid = 0.5f * (data[0][i] + data[1][i]), side = 0.5f * (data[0][i] - data[1][i]) * w;
            data[0][i] = g * (mid + side);
            data[1][i] = g * (mid - side);
        }
        bypassMixer.mix (data, 2, len, bypassed);
    }
    reduction.store (static_cast<float> (engine.takeReductionDb()));
    gateLevel.store (static_cast<float> (engine.gateGain()));
    keepMax (outputPeak, magnitude());
}

rig2::Chain Rig2Processor::getChain() const
{
    const auto m = unpack (packedChain.load());
    rig2::Chain c;
    for (int u : m.order)
        if (m.present[static_cast<std::size_t> (u)])
            c.push_back (u);
    return c;
}

void Rig2Processor::setChain (const rig2::Chain& c)
{
    if (! rig2::isValidChain (c))
        return;
    // Quem está fora da pedaleira guarda o seu lugar: ao sair, o pedal ainda some aos poucos no ponto em que tocava.
    auto m = unpack (packedChain.load());
    std::size_t next = 0;
    for (int& u : m.order)
        if (rig2::contains (c, u))
            u = c[next++];
    for (int u = 0; u < rig2::numUnits; ++u)
        m.present[static_cast<std::size_t> (u)] = rig2::contains (c, u);
    packedChain.store (pack (m));
    state.state.setProperty (orderProperty, chainToString (c), nullptr);
}

void Rig2Processor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = state.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void Rig2Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
        {
            state.replaceState (juce::ValueTree::fromXml (*xml));
            setChain (chainFromString (state.state.getProperty (orderProperty).toString()));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Rig2Processor(); }
