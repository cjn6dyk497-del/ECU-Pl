#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "RoomEngine.h"

// Parâmetros da Sala para o host. A ordem de specs() precisa bater com toParams().
struct SalaDef
{
    static constexpr const char* materials = "Concrete|Brick|Wood|Glass|Tile|Plaster|Carpet|Curtain|Foam";
    static constexpr const char* syncs = "Free|1/2|1/4|1/4 dot|1/8|1/8 dot|1/8 triplet|1/16";

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> list {
            // id, nome, rótulo, mín, máx, passo, padrão, casas, sufixo, log, opções
            { "width", "Room Width", "Width", 2.0f, 40.0f, 0.01f, 8.0f, 2, " m", true },
            { "length", "Room Length", "Length", 2.0f, 60.0f, 0.01f, 12.0f, 2, " m", true },
            { "height", "Room Height", "Height", 2.0f, 20.0f, 0.01f, 4.0f, 2, " m", true },
            { "walls", "Wall Material", "Walls", 0, sala::numMaterials - 1, 1, sala::plaster, 0, "", false, materials },
            { "floor", "Floor Material", "Floor", 0, sala::numMaterials - 1, 1, sala::wood, 0, "", false, materials },
            { "ceiling", "Ceiling Material", "Ceiling", 0, sala::numMaterials - 1, 1, sala::plaster, 0, "", false, materials },
            { "sourcex", "Source X", "Source X", 0.0f, 1.0f, 0.001f, 0.5f, 3, "" },
            { "sourcey", "Source Y", "Source Y", 0.0f, 1.0f, 0.001f, 0.25f, 3, "" },
            // Um pouco para o lado: na cena, o ouvinte não tapa a caixa.
            { "listenerx", "Listener X", "Listener X", 0.0f, 1.0f, 0.001f, 0.42f, 3, "" },
            { "listenery", "Listener Y", "Listener Y", 0.0f, 1.0f, 0.001f, 0.7f, 3, "" },
            { "decay", "Decay", "Decay", 25.0f, 400.0f, 1.0f, 100.0f, 0, " %", true },
            { "damping", "Damping", "Damping", 0.0f, 100.0f, 1.0f, 50.0f, 0, " %" },
            { "diffusion", "Diffusion", "Diffusion", 0.0f, 100.0f, 1.0f, 70.0f, 0, " %" },
            { "predelay", "Pre-delay", "Pre-delay", 0.0f, 200.0f, 0.1f, 0.0f, 1, " ms" },
            { "early", "Early Level", "Early", -36.0f, 6.0f, 0.1f, 0.0f, 1, " dB" },
            { "late", "Late Level", "Late", -36.0f, 6.0f, 0.1f, 0.0f, 1, " dB" },
            { "motion", "Motion", "Motion", 0.0f, 100.0f, 1.0f, 20.0f, 0, " %" },
            { "freeze", "Freeze", "Freeze", 0, 1, 1, 0, 0, "", false, "Off|On" },
            { "delayon", "Delay On", "Delay", 0, 1, 1, 0, 0, "", false, "Off|On" },
            { "delaysync", "Delay Sync", "Sync", 0, 7, 1, 0, 0, "", false, syncs },
            { "delaytime", "Delay Time", "Time", 20.0f, 2000.0f, 1.0f, 350.0f, 0, " ms", true },
            { "feedback", "Delay Feedback", "Feedback", 0.0f, 95.0f, 1.0f, 35.0f, 0, " %" },
            { "delaytone", "Delay Tone", "Tone", 0.0f, 10.0f, 0.1f, 6.0f, 1, "" },
            { "pingpong", "Ping-pong", "Ping-pong", 0, 1, 1, 1, 0, "", false, "Off|On" },
            { "delaylevel", "Delay Level", "Level", -36.0f, 6.0f, 0.1f, -8.0f, 1, " dB" },
            { "delaytoroom", "Delay To Room", "To room", 0.0f, 100.0f, 1.0f, 40.0f, 0, " %" },
            { "lowcut", "Low Cut", "Low cut", 20.0f, 1000.0f, 1.0f, 80.0f, 0, " Hz", true },
            { "highcut", "High Cut", "High cut", 1000.0f, 20000.0f, 10.0f, 14000.0f, 0, " Hz", true },
            { "stereo", "Stereo Width", "Stereo", 0.0f, 150.0f, 1.0f, 100.0f, 0, " %" },
            { "mix", "Mix", "Mix", 0.0f, 100.0f, 1.0f, 30.0f, 0, " %" },
            { "output", "Output", "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
            { "openair", "Open Air", "Open air", 0, 1, 1, 0, 0, "", false, "Off|On", 2 },
        };
        return list;
    }

    static constexpr std::size_t numParams = 32;

    template <typename Values>
    static sala::Params toParams (const Values& v, double bpm)
    {
        std::size_t i = 0;
        const auto next = [&] { return static_cast<float> (v[i++]); };
        const auto index = [&] { return juce::roundToInt (next()); };
        const auto flag = [&] { return next() >= 0.5f; };

        sala::Params p;
        p.width = next();
        p.length = next();
        p.height = next();
        p.walls = index();
        p.floor = index();
        p.ceiling = index();
        p.sourceX = next();
        p.sourceY = next();
        p.listenerX = next();
        p.listenerY = next();
        p.decay = next();
        p.damping = next();
        p.diffusion = next();
        p.preDelay = next();
        p.early = next();
        p.late = next();
        p.motion = next();
        p.freeze = flag();
        p.delayOn = flag();
        p.delaySync = index();
        p.delayTime = next();
        p.feedback = next();
        p.delayTone = next();
        p.pingPong = flag();
        p.delayLevel = next();
        p.delayToRoom = next();
        p.lowCut = next();
        p.highCut = next();
        p.stereo = next();
        p.mix = next();
        p.output = next();
        p.openAir = flag();
        p.bpm = bpm;
        return p;
    }

    // Tempo do delay já com a sincronia, em segundos.
    static double delaySeconds (const sala::Params& p)
    {
        static const double beats[] { 0.0, 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
        const int s = juce::jlimit (0, 7, p.delaySync);
        double seconds = s == 0 ? p.delayTime * 0.001 : beats[s] * 60.0 / juce::jlimit (10.0, 999.0, p.bpm);
        while (seconds > sala::RoomEngine::maxDelaySeconds) // o motor também cai para a metade
            seconds *= 0.5;
        return seconds;
    }
};
