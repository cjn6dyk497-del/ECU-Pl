#pragma once

// Parâmetros do Rig 2. IDs e ordem das opções nunca mudam: os projetos salvos dependem deles.

#include "../../common/plugin/ParamSpec.h"
#include "../Sala/RoomModel.h"
#include "MorePedalsDef.h"
#include "PunhoDef.h"
#include "Rig2Engine.h"

namespace rig2
{
inline constexpr std::array<const char*, numHeads> headNames { "Original", "American", "British", "Modern", "Boutique" };
inline constexpr std::array<const char*, numCabs> cabNames { "4x12 Classic", "4x12 Modern", "2x12 Open Back", "1x12 Tweed", "4x10 Bright" };
inline constexpr std::array<const char*, numCloseMics> micNames { "Dynamic", "Ribbon", "Condenser", "Tube" };

struct AmpDef
{
    static constexpr const char* key = "amp";
    static constexpr const char* displayName = "Amp";

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "head", "Head", "Head", 0, numHeads - 1, 1, 0, 0, "", false, "Original|American|British|Modern|Boutique" },
            { "channel", "Channel", "Channel", 0, 2, 1, 1, 0, "", false, "Clean|Crunch|Lead" },
            { "gain", "Gain", "Gain", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "bass", "Bass", "Bass", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "mid", "Middle", "Middle", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "treble", "Treble", "Treble", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "presence", "Presence", "Presence", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "master", "Master", "Master", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "level", "Level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
            { "cabon", "Cabinet On", "Cabinet", 0, 1, 1, 1, 0, "", false, "Off|On" },
            { "cab", "Cabinet", "Cabinet", 0, numCabs - 1, 1, 0, 0, "", false, "4x12 Classic|4x12 Modern|2x12 Open Back|1x12 Tweed|4x10 Bright" },
            { "mic", "Microphone", "Mic", 0, numCloseMics - 1, 1, 0, 0, "", false, "Dynamic|Ribbon|Condenser|Tube" },
            { "micpos", "Mic Position", "Position", 0.0f, 100.0f, 1.0f, 30.0f, 0, " %" },
            { "micdist", "Mic Distance", "Distance", 1.0f, 100.0f, 0.1f, 4.0f, 1, " cm", true },
        };
        return s;
    }

    static AmpSettings toParams (const std::vector<float>& v, const HostInfo&)
    {
        AmpSettings a;
        a.head = juce::roundToInt (v[0]);
        a.channel = juce::roundToInt (v[1]);
        a.knobs = { v[2], v[3], v[4], v[5], v[6], v[7] };
        a.levelDb = v[8];
        a.cabOn = v[9] >= 0.5f;
        a.cab.model = juce::roundToInt (v[10]);
        a.cab.mic = juce::roundToInt (v[11]);
        a.cab.position = v[12] * 0.01f;
        a.cab.distance = v[13];
        return a;
    }
};

// O que a interface sabe de cada bloco, na ordem de Unit.
struct UnitInfo
{
    const char* key;
    const char* name;
    const char* role; // em inglês, para quem não conhece o nome
    const std::vector<ParamSpec>* specs;
};

inline const std::array<UnitInfo, numUnits>& unitInfo()
{
    static const std::array<UnitInfo, numUnits> list { {
        { PunhoDef::key, "Grip", "Compressor", &PunhoDef::specs() },
        { FuzzDef::key, "Crackle", "Fuzz", &FuzzDef::specs() },
        { DriveDef::key, "Ember", "Overdrive", &DriveDef::specs() },
        { AmpDef::key, AmpDef::displayName, "Head + cabinet", &AmpDef::specs() },
        { DoublerDef::key, "Shadow", "Doubler", &DoublerDef::specs() },
        { EchoDef::key, "Echo", "Delay", &EchoDef::specs() },
        { SpringDef::key, "Coil", "Spring reverb", &SpringDef::specs() },
        { DistortionDef::key, "Recoil", "Distortion", &DistortionDef::specs() },
        { ModulationDef::key, "Ripple", "Modulation", &ModulationDef::specs() },
        { TremoloDef::key, "Pulse", "Tremolo", &TremoloDef::specs() },
        { WahDef::key, "Throat", "Wah and filter", &WahDef::specs() },
        { OctaveDef::key, "Octave", "Octaver", &OctaveDef::specs() },
        { AmbienceDef::key, "Cloud", "Ambient reverb", &AmbienceDef::specs() },
    } };
    return list;
}

//==============================================================================
// O que está montado: os blocos presentes, na ordem do sinal. O compressor e o amplificador estão sempre lá;
// a pedaleira tem oito lugares.
using Chain = std::vector<int>;
constexpr int maxPedals = 8;
inline bool isPedal (int unit) { return unit != comp && unit != amp; }
inline Chain defaultChain() { return { comp, fuzz, drive, amp, doubler, echo, spring }; }
inline bool contains (const Chain& c, int unit) { return std::find (c.begin(), c.end(), unit) != c.end(); }
inline int numPedals (const Chain& c) { return static_cast<int> (std::count_if (c.begin(), c.end(), isPedal)); }

inline bool isValidChain (const Chain& c)
{
    std::array<bool, numUnits> seen {};
    for (int u : c)
    {
        if (u < 0 || u >= numUnits || seen[static_cast<std::size_t> (u)])
            return false;
        seen[static_cast<std::size_t> (u)] = true;
    }
    return seen[comp] && seen[amp] && numPedals (c) <= maxPedals;
}

// Põe um pedal no lugar de costume: antes do primeiro que normalmente viria depois dele.
inline Chain withPedal (Chain c, int unit)
{
    const auto usual = defaultOrder();
    const auto rank = [&usual] (int u) { return std::find (usual.begin(), usual.end(), u) - usual.begin(); };
    auto at = c.end();
    while (at != c.begin() && rank (*std::prev (at)) > rank (unit))
        --at;
    c.insert (at, unit);
    return c;
}

inline juce::String onId (int unit) { return juce::String (unitInfo()[static_cast<std::size_t> (unit)].key) + "_on"; }
inline juce::String paramId (int unit, const char* id) { return juce::String (unitInfo()[static_cast<std::size_t> (unit)].key) + "_" + id; }

//==============================================================================
// Os lugares: a mesma sala da foto, calculada pelo motor da Sala.
struct Place
{
    const char* key; // imagem (assets/<key>.jpg)
    const char* name;
    const char* tagline;
    juce::uint32 accent;
    sala::Params room;
};

inline const std::vector<Place>& places()
{
    static const auto list = [] {
        const auto room = [] (float w, float l, float h, int walls, int floor, int ceiling, float decay) {
            sala::Params p;
            p.width = w; p.length = l; p.height = h;
            p.walls = walls; p.floor = floor; p.ceiling = ceiling;
            p.decay = decay;
            p.source = sala::ampSource;
            p.sourceX = 0.42f; p.sourceY = 0.18f;
            p.listenerX = 0.55f;
            p.micModel = sala::cardioidPair;
            p.lowCut = 90; p.highCut = 11000;
            return p;
        };
        // A ordem é a do parâmetro: não mudar.
        return std::vector<Place> {
            { "studio", "Tracking Room", "The red light is on", 0xffff6048, room (7.5f, 10, 4.2f, sala::wood, sala::wood, sala::curtain, 100) },
            { "club", "Night Club", "Sound check in five minutes", 0xffff3fa0, room (9, 14, 3.6f, sala::brick, sala::wood, sala::curtain, 100) },
            { "livingroom", "Living Room", "The neighbours are away", 0xffffc070, room (4.6f, 6.2f, 2.7f, sala::plaster, sala::carpet, sala::plaster, 45) },
            { "warehouse", "Warehouse", "Loud, and nobody minds", 0xffff8040, room (22, 34, 9, sala::concrete, sala::concrete, sala::brick, 28) },
        };
    }();
    return list;
}

struct GlobalDef
{
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "input", "Input", "Input", -24.0f, 24.0f, 0.1f, 0.0f, 1, " dB" },
            { "gate", "Gate", "Gate", 0.0f, 10.0f, 0.1f, 0.0f, 1, "" },
            { "room_on", "Room On", "Room", 0, 1, 1, 1, 0, "", false, "Off|On" },
            { "room_place", "Room Place", "Place", 0, 3, 1, 0, 0, "", false, "Tracking Room|Night Club|Living Room|Warehouse" },
            { "room_mix", "Room Mix", "Mix", 0.0f, 100.0f, 1.0f, 18.0f, 0, " %" },
            { "room_distance", "Room Distance", "Distance", 0.0f, 100.0f, 1.0f, 40.0f, 0, " %" },
            { "room_decay", "Room Decay", "Decay", 25.0f, 400.0f, 1.0f, 100.0f, 0, " %", true },
            { "room_tone", "Room Tone", "Tone", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "output", "Output", "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
            { "output_mode", "Output Mode", "Mode", 0, 1, 1, 0, 0, "", false, "Stereo|Mono" },
        };
        return s;
    }
};

struct RoomSettings
{
    bool on = true;
    int place = 0;
    float mix = 18, distance = 40, decay = 100, tone = 6;
};

inline sala::Params toRoom (const RoomSettings& r)
{
    auto p = places()[static_cast<std::size_t> (juce::jlimit (0, static_cast<int> (places().size()) - 1, r.place))].room;
    p.listenerY = p.sourceY + 0.10f + 0.60f * juce::jlimit (0.0f, 1.0f, r.distance * 0.01f);
    p.decay = juce::jlimit (25.0f, 400.0f, p.decay * r.decay * 0.01f);
    p.highCut = 2500.0f * std::pow (5.6f, juce::jlimit (0.0f, 1.0f, r.tone * 0.1f));
    p.mix = r.on ? r.mix : 0.0f;
    return p;
}
} // namespace rig2
