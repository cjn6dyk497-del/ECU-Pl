#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "AmpEngine.h"

struct ValvulaDef
{
    using Engine = valvula::AmpEngine;
    using Params = valvula::Params;
    static constexpr bool oversample = true;
    static constexpr const char* key = "valvula";
    static constexpr const char* displayName = "V\xc3\xa1lvula";
    static constexpr const char* subtitle = "amp + cabinet";
    static constexpr int index = 2; // posição em rig::Pedal
    static constexpr bool isAmp = true;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "channel",  "Channel",  "Channel",    0, 2, 1, 1, 0, "", false, "Clean|Crunch|Lead" },
            { "cabtype",  "Cabinet", "Cab", 0, 2, 1, 0, 0, "", false, "4x12|2x12|1x12" },
            { "gain",     "Gain",     "Gain",    0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "bass",     "Bass",     "Bass",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "mid",      "Middle", "Middle", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "treble",   "Treble",   "Treble",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "presence", "Presence", "Presence", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "master",   "Master",   "Master",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "cab",      "Cab mix", "Cab mix", 0.0f, 100.0f, 1.0f, 100.0f, 0, " %" },
            { "level",    "Level",    "Level",   -24.0f, 12.0f,  0.1f, 0.0f,   1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.channel  = juce::roundToInt (v[0]);
        p.cabType  = juce::roundToInt (v[1]);
        p.gain     = v[2];
        p.bass     = v[3];
        p.mid      = v[4];
        p.treble   = v[5];
        p.presence = v[6];
        p.master   = v[7];
        p.cab      = v[8] / 100.0f;
        p.levelDb  = v[9];
        return p;
    }
};
