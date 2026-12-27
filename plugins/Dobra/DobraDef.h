#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "DoublerEngine.h"

// O Dobra é estéreo (uma entrada vira duas vozes), então não usa ChannelFxProcessor.
struct DobraDef
{
    using Engine = dobra::DoublerEngine;
    using Params = dobra::Params;
    static constexpr const char* key = "dobra";
    static constexpr const char* displayName = "Shadow";
    static constexpr const char* subtitle = "stereo doubler";
    static constexpr int index = 3; // posição em rig::Pedal
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",    "Voicing", "Voicing", 0, 2, 1, 0, 0, "", false, "Natural|Wide|Chorus" },
            { "detune",  "Detune", "Detune", 0.0f, 25.0f, 0.1f, 7.0f, 1, " cents" },
            { "delay",   "Delay",            "Delay",       0.0f,    40.0f,    0.1f, 15.0f,   1, " ms" },
            { "motion",  "Motion",           "Motion",    0.0f,    100.0f,   1.0f, 30.0f,   0, " %" },
            { "width",   "Width",            "Width",      0.0f,    100.0f,   1.0f, 100.0f,  0, " %" },
            { "lowcut",  "Low cut",          "Low cut", 20.0f,   600.0f,   1.0f, 150.0f,  0, " Hz", true },
            { "highcut", "High cut",         "High cut", 2000.0f, 20000.0f, 1.0f, 9000.0f, 0, " Hz", true },
            { "mix",     "Mix",              "Mix",          0.0f,    100.0f,   1.0f, 50.0f,   0, " %" },
            { "output",  "Output",  "Output", -12.0f, 12.0f,  0.1f, 0.0f,    1, " dB" },
        };
        return s;
    }

    static Params toParams (const std::vector<float>& v, const HostInfo&)
    {
        Params p;
        p.mode        = juce::roundToInt (v[0]);
        p.detuneCents = v[1];
        p.delayMs     = v[2];
        p.motion      = v[3] / 100.0f;
        p.width       = v[4] / 100.0f;
        p.lowCutHz    = v[5];
        p.highCutHz   = v[6];
        p.mix         = v[7] / 100.0f;
        p.outputDb    = v[8];
        return p;
    }
};
