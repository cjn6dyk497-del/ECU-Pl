#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "SpringEngine.h"

struct MolaDef
{
    using Engine = mola::SpringEngine;
    using Params = mola::Params;
    static constexpr bool oversample = false;
    static constexpr const char* key = "mola";
    static constexpr const char* displayName = "Mola";
    static constexpr const char* subtitle = "spring reverb";
    static constexpr int index = 5; // posição em rig::Pedal
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",   "Voicing", "Voicing", 0, 2, 1, 1, 0, "", false, "2 springs|3 springs|Long" },
            { "mix",    "Mix",        "Mix",    0.0f, 100.0f, 1.0f, 30.0f, 0, " %" },
            { "decay",  "Decay",      "Decay", 0.5f, 6.0f,   0.1f, 2.4f,  1, " s" },
            { "tone",   "Tone",       "Tone",        0.0f, 10.0f,  0.1f, 5.5f,  1, "" },
            { "drip",   "Drip",       "Drip",     0.0f, 10.0f,  0.1f, 4.0f,  1, "" },
            { "output", "Output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.mode     = juce::roundToInt (v[0]);
        p.mix      = v[1] / 100.0f;
        p.decayS   = v[2];
        p.tone     = v[3] / 10.0f;
        p.drip     = v[4] / 10.0f;
        p.outputDb = v[5];
        return p;
    }
};
