#pragma once

#include "../../common/plugin/Presets.h"
#include "Arenas.h"
#include "SalaDef.h"

// Presets de fábrica da Sala. O primeiro é o próprio padrão do plugin.
namespace sala
{
inline const std::vector<FactoryPreset>& factoryPresets()
{
    using Values = std::vector<std::pair<const char*, float>>;
    static const auto list = [] {
        std::vector<FactoryPreset> out;
        // Dimensões em metros, depois paredes, piso e teto; "more" traz o resto.
        const auto add = [&out] (const char* category, const char* name, float w, float l, float h,
                                 int walls, int floor, int ceiling, Values more) {
            Values v { { "width", w }, { "length", l }, { "height", h }, { "walls", static_cast<float> (walls) },
                       { "floor", static_cast<float> (floor) }, { "ceiling", static_cast<float> (ceiling) } };
            v.insert (v.end(), more.begin(), more.end());
            out.push_back ({ category, name, std::move (v) });
        };

        const char* c = "Small rooms";
        add (c, "Empty Room", 8, 12, 4, plaster, wood, plaster, {});
        add (c, "Living Room", 4.6f, 6.2f, 2.7f, plaster, carpet, plaster, { { "decay", 45 }, { "sourcex", 0.54f }, { "sourcey", 0.2f }, { "listenerx", 0.37f }, { "listenery", 0.6f }, { "mix", 28 } });
        add (c, "Tiled Bathroom", 2.2f, 3.1f, 2.5f, tile, tile, plaster, { { "decay", 25 }, { "sourcex", 0.35f }, { "listenerx", 0.62f }, { "lowcut", 150 }, { "mix", 26 } });
        add (c, "Garage", 5.8f, 6.4f, 2.6f, concrete, concrete, wood, { { "decay", 55 }, { "sourcex", 0.3f }, { "mix", 26 } });
        add (c, "Hallway", 2, 16, 2.8f, plaster, tile, plaster, { { "sourcey", 0.08f }, { "listenery", 0.85f }, { "diffusion", 45 }, { "mix", 32 } });

        c = "Studios";
        add (c, "Dry Vocal Booth", 2.4f, 2.8f, 2.4f, foam, carpet, foam, { { "sourcex", 0.42f }, { "sourcey", 0.35f }, { "listenerx", 0.66f }, { "late", -6 }, { "mix", 22 } });
        add (c, "Tracking Room", 7.5f, 10, 4.2f, wood, wood, curtain, { { "sourcex", 0.38f }, { "listenerx", 0.6f }, { "mix", 26 } });
        add (c, "Control Room", 5.2f, 6.8f, 2.9f, curtain, carpet, foam, { { "sourcey", 0.15f }, { "listenery", 0.6f }, { "mix", 30 } });
        add (c, "Bright Stone Room", 6.2f, 8.4f, 4.5f, brick, concrete, wood, { { "decay", 36 }, { "damping", 32 }, { "lowcut", 120 }, { "mix", 24 } });

        c = "Halls";
        add (c, "Chamber Hall", 14, 22, 9, wood, wood, plaster, { { "decay", 45 }, { "predelay", 8 }, { "sourcey", 0.15f }, { "listenery", 0.6f }, { "mix", 28 } });
        add (c, "Concert Hall", 24, 45, 17, brick, wood, wood, { { "output", 1.5f }, { "decay", 25 }, { "predelay", 18 }, { "sourcey", 0.12f }, { "listenery", 0.45f }, { "diffusion", 85 }, { "mix", 28 } });
        add (c, "Velvet Theatre", 18, 26, 11, curtain, carpet, plaster, { { "output", -3 }, { "predelay", 12 }, { "sourcey", 0.12f }, { "listenery", 0.55f }, { "decay", 150 }, { "mix", 32 } });
        add (c, "School Gym", 18, 30, 8, brick, wood, concrete, { { "decay", 42 }, { "damping", 40 }, { "diffusion", 50 }, { "sourcey", 0.2f }, { "mix", 26 } });

        c = "Churches";
        add (c, "Village Chapel", 8, 16, 7, brick, tile, wood, { { "predelay", 6 }, { "sourcey", 0.15f }, { "listenery", 0.6f }, { "decay", 40 }, { "mix", 28 } });
        add (c, "Stone Cathedral", 28, 60, 20, concrete, tile, plaster, { { "predelay", 28 }, { "decay", 32 }, { "damping", 58 }, { "sourcey", 0.1f }, { "listenery", 0.45f }, { "diffusion", 90 }, { "mix", 26 } });
        add (c, "Crypt", 7, 13, 2.8f, brick, concrete, brick, { { "decay", 60 }, { "damping", 70 }, { "sourcex", 0.3f }, { "highcut", 8000 }, { "mix", 28 } });

        c = "Unusual spaces";
        add (c, "Empty Swimming Pool", 12, 25, 3.2f, tile, tile, glass, { { "decay", 80 }, { "diffusion", 40 }, { "sourcey", 0.15f }, { "listenery", 0.65f }, { "mix", 30 } });
        add (c, "Greenhouse", 6, 14, 4, glass, brick, glass, { { "damping", 30 }, { "sourcex", 0.4f }, { "listenerx", 0.62f }, { "mix", 28 } });
        add (c, "Water Tank", 5, 5, 9, concrete, concrete, concrete, { { "decay", 110 }, { "diffusion", 25 }, { "motion", 45 }, { "lowcut", 140 }, { "mix", 30 } });
        add (c, "Road Tunnel", 9, 60, 5.5f, concrete, concrete, concrete, { { "sourcey", 0.05f }, { "listenery", 0.6f }, { "diffusion", 30 }, { "decay", 85 }, { "damping", 65 }, { "mix", 30 } });
        add (c, "Wooden Wardrobe", 2, 2, 2.2f, wood, wood, wood, { { "decay", 45 }, { "sourcex", 0.4f }, { "listenerx", 0.6f }, { "diffusion", 90 }, { "mix", 35 } });

        c = "Vocals";
        add (c, "Lead Vocal Plate", 9, 13, 6, plaster, concrete, plaster, { { "predelay", 32 }, { "early", -10 }, { "decay", 50 }, { "damping", 38 }, { "diffusion", 100 }, { "lowcut", 220 }, { "highcut", 12000 }, { "mix", 22 } });
        add (c, "Intimate Ballad", 11, 17, 7, wood, carpet, plaster, { { "predelay", 45 }, { "early", -4 }, { "decay", 125 }, { "damping", 60 }, { "lowcut", 180 }, { "highcut", 9000 }, { "mix", 26 } });
        add (c, "Vocal Slap", 5, 7, 3, wood, carpet, curtain, { { "delayon", 1 }, { "delaytime", 105 }, { "feedback", 8 }, { "delaytone", 5 }, { "pingpong", 0 }, { "delaylevel", -5 }, { "delaytoroom", 25 }, { "mix", 25 } });
        add (c, "Backing Choir Hall", 20, 30, 12, plaster, wood, wood, { { "predelay", 20 }, { "decay", 45 }, { "stereo", 130 }, { "late", 2 }, { "lowcut", 200 }, { "mix", 38 } });

        c = "Guitar";
        add (c, "Clean Guitar Club", 9, 14, 3.6f, brick, wood, curtain, { { "sourcex", 0.32f }, { "sourcey", 0.12f }, { "listenerx", 0.58f }, { "highcut", 9000 }, { "mix", 26 } });
        add (c, "Solo Stage", 16, 24, 9, curtain, wood, plaster, { { "decay", 160 }, { "predelay", 15 }, { "delayon", 1 }, { "delaysync", 3 }, { "feedback", 32 }, { "delaytone", 4.5f }, { "delaylevel", -9 }, { "mix", 28 } });
        add (c, "Acoustic Parlour", 5.4f, 7.2f, 3.4f, wood, wood, plaster, { { "decay", 80 }, { "sourcex", 0.42f }, { "listenerx", 0.6f }, { "listenery", 0.6f }, { "mix", 24 } });

        c = "Drums";
        add (c, "Big Drum Room", 9, 12, 5.5f, brick, wood, wood, { { "decay", 50 }, { "early", 3 }, { "sourcey", 0.3f }, { "listenery", 0.85f }, { "damping", 42 }, { "mix", 30 } });
        add (c, "Snare Ambience", 6, 7.5f, 3.5f, wood, concrete, wood, { { "decay", 65 }, { "late", -5 }, { "early", 2 }, { "lowcut", 200 }, { "mix", 28 } });
        add (c, "Warehouse Kit", 22, 34, 9, concrete, concrete, brick, { { "decay", 28 }, { "damping", 45 }, { "sourcey", 0.3f }, { "listenery", 0.7f }, { "lowcut", 110 }, { "mix", 26 } });

        c = "Delays";
        add (c, "Quarter Ping-pong", 8, 12, 4, plaster, carpet, curtain, { { "delayon", 1 }, { "delaysync", 2 }, { "feedback", 42 }, { "delaylevel", -5 }, { "delaytoroom", 30 }, { "mix", 30 } });
        add (c, "Dotted Eighth Echoes", 14, 20, 7, wood, wood, plaster, { { "decay", 50 }, { "delayon", 1 }, { "delaysync", 5 }, { "feedback", 48 }, { "delaytone", 5.5f }, { "delaylevel", -4 }, { "delaytoroom", 50 }, { "late", -4 }, { "mix", 32 } });
        add (c, "Echoes Down The Hall", 2.6f, 40, 3.2f, plaster, tile, plaster, { { "sourcey", 0.03f }, { "listenery", 0.4f }, { "delayon", 1 }, { "delaytime", 420 }, { "feedback", 55 }, { "delaytone", 3.5f }, { "delaylevel", -5 }, { "delaytoroom", 80 }, { "decay", 80 }, { "mix", 32 } });
        add (c, "Doubling Eighths", 6, 8, 3, curtain, carpet, foam, { { "delayon", 1 }, { "delaysync", 4 }, { "feedback", 25 }, { "delaytone", 7 }, { "pingpong", 0 }, { "delaylevel", -4 }, { "delaytoroom", 10 }, { "late", -8 }, { "mix", 30 } });

        c = "Open air";
        add (c, "Still Lake Night", 40, 60, 20, glass, tile, glass, { { "openair", 1 }, { "decay", 45 }, { "damping", 60 }, { "early", -4 }, { "late", -3 }, { "lowcut", 120 }, { "mix", 38 } });
        add (c, "Mountain Echoes", 34, 60, 20, glass, tile, glass, { { "openair", 1 }, { "decay", 260 }, { "damping", 30 }, { "diffusion", 45 }, { "early", -12 }, { "late", 4 }, { "lowcut", 180 }, { "stereo", 140 }, { "mix", 48 } });
        add (c, "Short Slap Outside", 14, 18, 8, glass, tile, glass, { { "openair", 1 }, { "decay", 60 }, { "damping", 45 }, { "early", -6 }, { "late", 2 }, { "lowcut", 150 }, { "mix", 40 } });

        c = "Creative";
        add (c, "Frozen Lake", 38, 58, 20, glass, tile, glass, { { "openair", 1 }, { "damping", 40 }, { "early", -4 }, { "late", 2 }, { "lowcut", 150 }, { "stereo", 120 }, { "mix", 45 } });
        add (c, "Endless Pad", 30, 50, 20, plaster, wood, plaster, { { "decay", 400 }, { "damping", 62 }, { "diffusion", 100 }, { "motion", 80 }, { "early", -18 }, { "late", 3 }, { "lowcut", 180 }, { "highcut", 8500 }, { "mix", 55 } });
        add (c, "Dub Cave", 16, 32, 7, concrete, brick, concrete, { { "output", -3 }, { "decay", 55 }, { "damping", 80 }, { "delayon", 1 }, { "delaysync", 5 }, { "feedback", 72 }, { "delaytone", 2.5f }, { "delaylevel", -3 }, { "delaytoroom", 100 }, { "highcut", 5500 }, { "mix", 38 } });
        add (c, "Pocket Radio Closet", 2, 2.4f, 2.1f, foam, carpet, curtain, { { "lowcut", 700 }, { "highcut", 3200 }, { "early", 6 }, { "stereo", 20 }, { "mix", 60 } });
        return out;
    }();
    return list;
}

inline const FactoryPreset* findPreset (const juce::String& name)
{
    for (const auto& p : factoryPresets())
        if (name == utf8 (p.name))
            return &p;
    return nullptr;
}
//==============================================================================
inline const juce::Identifier arenaProperty { "arena" };

// Onde o teto não é o que se vê: ao ar livre não há nenhum; no lago com OPEN AIR desligado, só se ouve.
inline constexpr const char* openAirHint = "Open air: nothing comes back from above";
inline const char* skyHint (const Arena& arena, const Params& p)
{
    return p.openAir ? openAirHint : (juce::String (arena.key) == "ice" ? "Open sky: heard, not seen" : nullptr);
}

inline int findArena (const juce::String& key)
{
    const auto& list = allArenas();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (key == list[i].key)
            return static_cast<int> (i);
    return -1;
}

// O cenário mais parecido com cada preset.
inline const char* arenaKeyFor (const juce::String& preset)
{
    static const std::vector<std::pair<const char*, const char*>> table {
        { "Empty Room", "studio" },
        { "Living Room", "livingroom" },
        { "Tiled Bathroom", "bathroom" },
        { "Garage", "warehouse" },
        { "Hallway", "tunnel" },
        { "Dry Vocal Booth", "booth" },
        { "Tracking Room", "studio" },
        { "Control Room", "studio" },
        { "Bright Stone Room", "chapel" },
        { "Chamber Hall", "concerthall" },
        { "Concert Hall", "concerthall" },
        { "Velvet Theatre", "concerthall" },
        { "School Gym", "warehouse" },
        { "Village Chapel", "chapel" },
        { "Stone Cathedral", "cathedral" },
        { "Crypt", "cave" },
        { "Empty Swimming Pool", "pool" },
        { "Greenhouse", "greenhouse" },
        { "Water Tank", "pool" },
        { "Road Tunnel", "tunnel" },
        { "Wooden Wardrobe", "booth" },
        { "Lead Vocal Plate", "studio" },
        { "Intimate Ballad", "club" },
        { "Vocal Slap", "studio" },
        { "Backing Choir Hall", "cathedral" },
        { "Clean Guitar Club", "club" },
        { "Solo Stage", "concerthall" },
        { "Acoustic Parlour", "livingroom" },
        { "Big Drum Room", "warehouse" },
        { "Snare Ambience", "studio" },
        { "Warehouse Kit", "warehouse" },
        { "Quarter Ping-pong", "club" },
        { "Dotted Eighth Echoes", "concerthall" },
        { "Echoes Down The Hall", "tunnel" },
        { "Doubling Eighths", "booth" },
        { "Frozen Lake", "ice" },
        { "Endless Pad", "cathedral" },
        { "Still Lake Night", "ice" },
        { "Mountain Echoes", "ice" },
        { "Short Slap Outside", "ice" },
        { "Dub Cave", "cave" },
        { "Pocket Radio Closet", "booth" },
    };
    for (const auto& row : table)
        if (preset == utf8 (row.first))
            return row.second;
    return table.front().second;
}

// Cenário guardado no projeto; sem ele, o do preset salvo.
inline int currentArena (const juce::AudioProcessorValueTreeState& state)
{
    const int saved = findArena (state.state.getProperty (arenaProperty).toString());
    return saved >= 0 ? saved : juce::jmax (0, findArena (arenaKeyFor (state.state.getProperty (presets::nameProperty).toString())));
}

// O que soa na sala: a escolha salva no projeto ou, sem ela, o que o cenário pede.
inline const juce::Identifier sourceProperty { "source" };
inline int chosenSource (const juce::AudioProcessorValueTreeState& state) { return findSource (state.state.getProperty (sourceProperty).toString()); }
inline int arenaSource (const juce::AudioProcessorValueTreeState& state) { return juce::jmax (0, findSource (allArenas()[static_cast<std::size_t> (currentArena (state))].source)); }
inline int currentSource (const juce::AudioProcessorValueTreeState& state)
{
    const int chosen = chosenSource (state);
    return chosen >= 0 ? chosen : arenaSource (state);
}

// Valores com que um preset deixa a sala, sem mexer em nada.
inline Params paramsOf (const FactoryPreset& preset)
{
    std::vector<float> values;
    for (const auto& s : SalaDef::specs())
    {
        float v = s.defaultValue;
        for (const auto& [key, value] : preset.values)
            if (juce::String (key) == s.id)
                v = value;
        values.push_back (v);
    }
    return SalaDef::toParams (values, 120.0);
}
} // namespace sala
