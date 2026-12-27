#pragma once

// Parâmetros dos seis pedais que só existem no Rig 2, e as versões extras dos outros cinco.

#include "../../common/plugin/ParamSpec.h"
#include "../Brasa/BrasaDef.h"
#include "../Dobra/DobraDef.h"
#include "../Eco/EcoDef.h"
#include "../Faisca/FaiscaDef.h"
#include "../Mola/MolaDef.h"
#include "DrivePedals.h"
#include "MotionPedals.h"
#include "SpacePedals.h"

namespace rig2
{
// Os cinco pedais antigos têm três versões; aqui, seis. Os plugins separados não mudam.
inline std::vector<ParamSpec> withVoicings (std::vector<ParamSpec> specs, const char* choices)
{
    specs[0].choices = choices;
    specs[0].max = static_cast<float> (specs[0].choiceList().size() - 1);
    return specs;
}

#define RIG2_VOICINGS(name, Base, list) \
    struct name : Base \
    { \
        static const std::vector<ParamSpec>& specs() \
        { \
            static const auto s = withVoicings (Base::specs(), list); \
            return s; \
        } \
    };
RIG2_VOICINGS (FuzzDef, FaiscaDef, "Silicon|Germanium|Torn|Wall|Gated|Buzz")
RIG2_VOICINGS (DriveDef, BrasaDef, "Smooth|Classic|Hot|Clear|Tweed|Boost")
RIG2_VOICINGS (DoublerDef, DobraDef, "Natural|Wide|Chorus|Tight|Loose|Slap")
RIG2_VOICINGS (EchoDef, EcoDef, "Tape|Analog|Digital|Ping-Pong|Multi-Head|Reverse")
RIG2_VOICINGS (SpringDef, MolaDef, "2 springs|3 springs|Long|Surf|Dark|Broken")
#undef RIG2_VOICINGS

struct DistortionDef
{
    static constexpr const char* key = "coice";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 0, 0, "", false, "Hard|Bite|Fat|Scooped|Stack|Folded" },
            { "drive", "Drive", "Drive", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "body", "Body", "Body", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "tone", "Tone", "Tone", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "level", "Level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static coice::Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        return { juce::roundToInt (v[0]), v[1] * 0.1f, v[2] * 0.1f, v[3] * 0.1f, v[4] };
    }
};

struct ModulationDef
{
    static constexpr const char* key = "onda";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 0, 0, "", false, "Chorus|Ensemble|Flanger|Phaser|Vibrato|Rotary" },
            { "rate", "Rate", "Rate", 0.05f, 10.0f, 0.01f, 0.8f, 2, " Hz", true },
            { "depth", "Depth", "Depth", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "feedback", "Feedback", "Feedback", 0.0f, 100.0f, 1.0f, 30.0f, 0, " %" },
            { "tone", "Tone", "Tone", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "mix", "Mix", "Mix", 0.0f, 100.0f, 1.0f, 50.0f, 0, " %" },
            { "output", "Output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static onda::Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        return { juce::roundToInt (v[0]), v[1], v[2] * 0.1f, v[3] * 0.01f, v[4] * 0.1f, v[5] * 0.01f, v[6] };
    }
};

struct TremoloDef
{
    static constexpr const char* key = "pulso";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 0, 0, "", false, "Optical|Bias|Harmonic|Chopper|Auto-Pan|Ramp" },
            { "sync", "Sync", "Sync", 0, 7, 1, 0, 0, "", false, "Free|1/2|1/4|1/4 dot|1/8|1/8 dot|1/8 triplet|1/16" },
            { "rate", "Rate", "Rate", 0.5f, 16.0f, 0.1f, 5.0f, 1, " Hz", true },
            { "depth", "Depth", "Depth", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "shape", "Shape", "Shape", 0.0f, 10.0f, 0.1f, 3.0f, 1, "" },
            { "level", "Level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static pulso::Params toParams (const std::vector<float>& v, const HostInfo& host)
    {
        pulso::Params p;
        p.mode = juce::roundToInt (v[0]);
        const double beats = EcoDef::syncBeats (juce::roundToInt (v[1]));
        p.rateHz = beats > 0.0 ? host.bpm / 60.0 / beats : static_cast<double> (v[2]);
        if (beats > 0.0 && host.playing) // junto com a batida da música
            p.lock = host.ppq / beats - std::floor (host.ppq / beats);
        p.depth = v[3] * 0.1f;
        p.shape = v[4] * 0.1f;
        p.levelDb = v[5];
        return p;
    }
};

struct WahDef
{
    static constexpr const char* key = "goela";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 0, 0, "", false, "Touch|Down|Auto|Fixed|Talk|Synth" },
            { "sens", "Sens", "Sens", 0.0f, 10.0f, 0.1f, 5.5f, 1, "" },
            { "range", "Range", "Range", 0.0f, 10.0f, 0.1f, 4.5f, 1, "" },
            { "peak", "Peak", "Peak", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "mix", "Mix", "Mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, " %" },
            { "level", "Level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static goela::Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        return { juce::roundToInt (v[0]), v[1] * 0.1f, v[2] * 0.1f, v[3] * 0.1f, v[4] * 0.01f, v[5] };
    }
};

struct OctaveDef
{
    static constexpr const char* key = "oitava";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 0, 0, "", false, "Sub|Deep|Up|Organ|Fifth|Twelve" },
            { "voice", "Voice", "Voice", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "dry", "Dry", "Dry", 0.0f, 10.0f, 0.1f, 8.0f, 1, "" },
            { "tone", "Tone", "Tone", 0.0f, 10.0f, 0.1f, 4.0f, 1, "" },
            { "level", "Level", "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static oitava::Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        return { juce::roundToInt (v[0]), v[1] * 0.1f, v[2] * 0.1f, v[3] * 0.1f, v[4] };
    }
};

struct AmbienceDef
{
    static constexpr const char* key = "nuvem";
    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode", "Voicing", "Voicing", 0, 5, 1, 1, 0, "", false, "Plate|Hall|Shimmer|Swell|Gated|Endless" },
            { "mix", "Mix", "Mix", 0.0f, 100.0f, 1.0f, 35.0f, 0, " %" },
            { "decay", "Decay", "Decay", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "tone", "Tone", "Tone", 0.0f, 10.0f, 0.1f, 5.5f, 1, "" },
            { "mod", "Modulation", "Mod", 0.0f, 10.0f, 0.1f, 3.0f, 1, "" },
            { "pre", "Pre-Delay", "Pre", 0.0f, 250.0f, 1.0f, 20.0f, 0, " ms" },
            { "output", "Output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }
    static nuvem::Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        return { juce::roundToInt (v[0]), v[1] * 0.01f, v[2] * 0.1f, v[3] * 0.1f, v[4] * 0.1f, v[5], v[6] };
    }
};
} // namespace rig2
