#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "FuzzEngine.h"

struct FaiscaDef
{
    using Engine = faisca::FuzzEngine;
    using Params = faisca::Params;
    static constexpr bool oversample = true;
    static constexpr const char* key = "faisca";
    static constexpr const char* displayName = "Fa\xc3\xadsca";
    static constexpr const char* subtitle = "fuzz";
    static constexpr int index = 0; // posição em rig::Pedal
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",   "Voicing", "Voicing", 0, 2, 1, 0, 0, "", false, "Silicon|Germanium|Torn" },
            { "fuzz",   "Fuzz",   "Fuzz",   0.0f,   10.0f, 0.1f, 7.0f, 1, "" },
            { "tone",   "Tone",   "Tone",    0.0f,   10.0f, 0.1f, 5.0f, 1, "" },
            { "starve", "Starve", "Starve",  0.0f,   10.0f, 0.1f, 0.0f, 1, "" },
            { "level",  "Level",  "Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.mode    = juce::roundToInt (v[0]);
        p.fuzz    = v[1] / 10.0f;
        p.tone    = v[2] / 10.0f;
        p.starve  = v[3] / 10.0f;
        p.levelDb = v[4];
        return p;
    }
};
