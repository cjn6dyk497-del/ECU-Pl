#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "CompEngine.h"

// Definição do compressor Punho. Só existe dentro do Rig 2.
struct PunhoDef
{
    using Engine = punho::CompEngine;
    using Params = punho::Params;
    static constexpr bool oversample = true;
    static constexpr const char* key = "punho";
    static constexpr const char* displayName = "Punho";
    static constexpr const char* subtitle = "compressor";
    static constexpr int index = 0; // posição em rig2::Unit
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",    "Voicing", "Voicing", 0, 4, 1, 0, 0, "", false, "Opto|FET|Pedal|Vari-Mu|Limiter" },
            { "sustain", "Sustain", "Sustain", 0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "attack",  "Attack",  "Attack",  0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "release", "Release", "Release", 0.0f,   10.0f,  0.1f, 4.0f,   1, "" },
            { "blend",   "Blend",   "Blend",   0.0f,   100.0f, 1.0f, 100.0f, 0, " %" },
            { "level",   "Level",   "Level",  -24.0f,  12.0f,  0.1f, 0.0f,   1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.mode    = juce::roundToInt (v[0]);
        p.sustain = v[1] / 10.0f;
        p.attack  = v[2] / 10.0f;
        p.release = v[3] / 10.0f;
        p.blend   = v[4] / 100.0f;
        p.levelDb = v[5];
        return p;
    }
};
