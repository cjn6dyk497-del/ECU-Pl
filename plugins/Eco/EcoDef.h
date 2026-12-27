#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "DelayEngine.h"

struct EcoDef
{
    using Engine = eco::DelayEngine;
    using Params = eco::Params;
    static constexpr bool oversample = false;
    static constexpr const char* key = "eco";
    static constexpr const char* displayName = "Echo";
    static constexpr const char* subtitle = "delay";
    static constexpr int index = 4; // posição em rig::Pedal
    static constexpr bool isAmp = false;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "mode",     "Voicing", "Voicing", 0, 2, 1, 0, 0, "", false, "Tape|Analog|Digital" },
            { "sync",     "Sync", "Sync", 0, 7, 1, 0, 0, "", false, "Free|1/2|1/4|1/4 dot|1/8|1/8 dot|1/8 triplet|1/16" },
            { "time",     "Time",       "Time",     20.0f, 2000.0f, 1.0f, 380.0f, 0, " ms", true },
            { "feedback", "Feedback", "Feedback", 0.0f, 100.0f, 1.0f, 35.0f, 0, " %" },
            { "mix",      "Mix",        "Mix",       0.0f, 100.0f, 1.0f, 25.0f, 0, " %" },
            { "tone",     "Tone",       "Tone",       0.0f, 10.0f,  0.1f, 4.0f,  1, "" },
            { "mod",      "Modulation", "Mod", 0.0f, 10.0f, 0.1f, 2.0f, 1, "" },
            { "output",   "Output", "Output", -12.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }

    // Duração da figura em batidas (semínima = 1).
    static double syncBeats (int sync)
    {
        static constexpr double beats[] = { 0.0, 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
        return beats[juce::jlimit (0, 7, sync)];
    }

    static Params toParams (const std::vector<float>& v, const HostInfo& host)
    {
        Params p;
        p.mode       = juce::roundToInt (v[0]);
        const int sync = juce::roundToInt (v[1]);
        p.timeMs     = sync == 0 ? v[2]
                                 : static_cast<float> (juce::jlimit (20.0, 2000.0, 60000.0 / host.bpm * syncBeats (sync)));
        p.feedback   = v[3] / 100.0f;
        p.mix        = v[4] / 100.0f;
        p.tone       = v[5] / 10.0f;
        p.modulation = v[6] / 10.0f;
        p.outputDb   = v[7];
        return p;
    }
};
