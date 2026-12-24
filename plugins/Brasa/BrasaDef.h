#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "OverdriveEngine.h"

// Definição do pedal Brasa: parâmetros, aparência e conversão para o motor.
// Usada pelo plugin individual e pelo Rig.
struct BrasaDef
{
    using Engine = brasa::OverdriveEngine;
    using Params = brasa::Params;
    static constexpr bool oversample = true;
    static constexpr const char* key = "brasa";
    static constexpr const char* displayName = "Brasa";
    static constexpr const char* subtitle = "overdrive";
    static constexpr int index = 1; // posição em rig::Pedal
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",   "Voicing", "Voicing", 0, 2, 1, 1, 0, "", false, "Smooth|Classic|Hot" },
            { "drive",  "Drive",   "Drive",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "tight",  "Tight",   "Tight", 40.0f,  400.0f, 1.0f, 120.0f, 0, " Hz", true },
            { "tone",   "Tone",    "Tone",     0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "level",  "Level",   "Level",  -24.0f, 12.0f,  0.1f, 0.0f,   1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.mode    = juce::roundToInt (v[0]);
        p.drive   = v[1] / 10.0f;
        p.tightHz = v[2];
        p.tone    = v[3] / 10.0f;
        p.levelDb = v[4];
        return p;
    }
};
