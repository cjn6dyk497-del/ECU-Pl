#pragma once

#include "Rig2Def.h"

#include "../../common/plugin/Presets.h"

// Presets de fábrica do Rig 2: só o que difere do padrão. O primeiro é o próprio padrão.
// "output" iguala o volume entre eles (medido pela ferramenta rig2_snapshot).
namespace rig2
{
struct RigPreset
{
    FactoryPreset values;
    const char* order = nullptr; // ordem da cadeia, quando não é a normal
};

inline const std::vector<RigPreset>& factoryPresets()
{
    using V = std::vector<std::pair<const char*, float>>;
    [[maybe_unused]] constexpr float ORI = 0, AME = 1, BRI = 2, MOD = 3, BOU = 4;     // cabeçotes
    [[maybe_unused]] constexpr float CLEAN = 0, CRUNCH = 1, LEAD = 2;                 // canais
    [[maybe_unused]] constexpr float C412 = 0, M412 = 1, O212 = 2, T112 = 3, B410 = 4; // caixas
    [[maybe_unused]] constexpr float DYN = 0, RIB = 1, CON = 2, TUB = 3;              // microfones
    [[maybe_unused]] constexpr float STUDIO = 0, CLUB = 1, LIVING = 2, WAREHOUSE = 3; // lugares

    static const auto list = [&] {
        std::vector<RigPreset> out;
        const auto add = [&out] (const char* category, const char* name, float output, V values, const char* order = nullptr) {
            if (output < 0.0f || output > 0.0f)
                values.emplace_back ("output", output);
            out.push_back ({ { category, name, std::move (values) }, order });
        };
        // Monta o amplificador numa linha: cabeçote, canal, ganho, grave, médio, agudo, presença, master, caixa, microfone, posição, distância.
        const auto amp = [] (float head, float channel, float gain, float bass, float mid, float treble, float presence, float master, float cab, float mic, float position, float distance, V more) {
            V v { { "amp_head", head }, { "amp_channel", channel }, { "amp_gain", gain }, { "amp_bass", bass }, { "amp_mid", mid }, { "amp_treble", treble }, { "amp_presence", presence },
                  { "amp_master", master }, { "amp_cab", cab }, { "amp_mic", mic }, { "amp_micpos", position }, { "amp_micdist", distance } };
            v.insert (v.end(), more.begin(), more.end());
            return v;
        };

        const char* c = "Start here";
        add (c, "Plug and Play", 0, {});
        add (c, "Studio Clean", 1.5f, amp (AME, CLEAN, 4, 4.5f, 5, 6, 5, 4.5f, O212, CON, 35, 8, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_sustain", 4 }, { "mola_on", 1 }, { "mola_mix", 16 }, { "room_mix", 16 } }));
        add (c, "Studio Crunch", -1.5f, amp (BRI, CRUNCH, 4.5f, 4.5f, 6, 6, 5, 5, C412, DYN, 28, 4, { { "brasa_on", 0 }, { "room_mix", 16 } }));
        add (c, "Studio Lead", 1.5f, amp (BRI, LEAD, 5.5f, 5, 6.5f, 5.5f, 5, 5, C412, DYN, 35, 4, { { "brasa_on", 1 }, { "brasa_drive", 2.5f }, { "eco_on", 1 }, { "eco_mix", 18 }, { "eco_time", 420 }, { "room_mix", 18 } }));

        c = "Clean";
        add (c, "Glass Clean", 2.5f, amp (AME, CLEAN, 3, 4, 4.5f, 7, 6.5f, 4, B410, CON, 22, 10, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_mode", 2 }, { "punho_sustain", 5 }, { "dobra_on", 1 }, { "dobra_mix", 35 }, { "room_mix", 18 } }));
        add (c, "Late Night Jazz", 1, amp (ORI, CLEAN, 3.5f, 6, 5.5f, 3, 2.5f, 4, O212, RIB, 55, 12, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_sustain", 4.5f }, { "room_place", CLUB }, { "room_mix", 20 }, { "room_tone", 4 } }));
        add (c, "Funk Snap", -0.5f, amp (AME, CLEAN, 3.5f, 3.5f, 4, 6.5f, 6, 4, B410, DYN, 25, 3, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_mode", 1 }, { "punho_sustain", 6 }, { "punho_attack", 6 }, { "punho_release", 7 }, { "room_mix", 10 } }));
        add (c, "Surf Bungalow", 0.5f, amp (AME, CLEAN, 4, 5, 5, 6.5f, 6, 5, O212, DYN, 30, 6, { { "brasa_on", 0 }, { "mola_on", 1 }, { "mola_mode", 0 }, { "mola_mix", 42 }, { "mola_drip", 7.5f }, { "room_place", LIVING }, { "room_mix", 14 } }));
        add (c, "Porch Tweed", -2.5f, amp (ORI, CLEAN, 6, 5, 6, 5, 4, 5.5f, T112, RIB, 40, 10, { { "brasa_on", 0 }, { "room_place", LIVING }, { "room_mix", 22 } }));

        c = "Edge and crunch";
        add (c, "Living Room Blues", 1, amp (ORI, CRUNCH, 4, 5, 6, 5.5f, 4.5f, 5, T112, RIB, 38, 8, { { "brasa_drive", 2 }, { "brasa_mode", 0 }, { "mola_on", 1 }, { "mola_mix", 18 }, { "room_place", LIVING }, { "room_mix", 20 } }));
        add (c, "Boutique Edge", -3.5f, amp (BOU, CLEAN, 6, 5, 5.5f, 5.5f, 5, 5, O212, TUB, 34, 8, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_sustain", 3 }, { "room_mix", 18 } }));
        add (c, "Jangle Morning", -2.5f, amp (BRI, CLEAN, 6.5f, 3.5f, 5, 7, 6, 5, B410, CON, 26, 8, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_mode", 2 }, { "punho_sustain", 6 }, { "eco_on", 1 }, { "eco_time", 120 }, { "eco_feedback", 10 }, { "eco_mix", 16 }, { "room_mix", 16 } }));
        add (c, "Club Rock", -3, amp (BRI, CRUNCH, 6, 5, 6.5f, 6, 5.5f, 6, C412, DYN, 25, 3, { { "brasa_on", 0 }, { "room_place", CLUB }, { "room_mix", 22 } }));
        add (c, "Southern Slide", -3.5f, amp (BOU, CRUNCH, 5.5f, 5, 6.5f, 5, 5, 5, O212, DYN, 32, 5, { { "brasa_drive", 3 }, { "brasa_mode", 0 }, { "punho_on", 1 }, { "punho_sustain", 6 }, { "mola_on", 1 }, { "mola_mix", 15 }, { "room_place", CLUB }, { "room_mix", 16 } }));

        c = "High gain";
        add (c, "Tight Rhythm", 2, amp (MOD, LEAD, 4.5f, 4.5f, 4.5f, 5.5f, 5, 4.5f, M412, DYN, 30, 2.5f, { { "brasa_drive", 1 }, { "brasa_level", 5 }, { "brasa_tight", 180 }, { "gate", 5 }, { "room_mix", 8 } }));
        add (c, "Warehouse Riff", -3, amp (MOD, CRUNCH, 6.5f, 5.5f, 5, 5.5f, 5, 5, M412, DYN, 28, 4, { { "brasa_drive", 2 }, { "gate", 3.5f }, { "room_place", WAREHOUSE }, { "room_mix", 18 }, { "room_distance", 25 } }));
        add (c, "British Stack", 1, amp (BRI, LEAD, 6, 5, 6, 6, 5.5f, 6, C412, DYN, 26, 3, { { "brasa_on", 0 }, { "gate", 2.5f }, { "room_mix", 14 } }));
        add (c, "Low Tuned Wall", 4, amp (MOD, LEAD, 5.5f, 6, 3.5f, 5.5f, 5.5f, 5, M412, CON, 40, 4, { { "brasa_drive", 1.5f }, { "brasa_level", 4 }, { "brasa_tight", 150 }, { "gate", 5.5f }, { "dobra_on", 1 }, { "dobra_mode", 1 }, { "dobra_mix", 40 }, { "room_mix", 8 } }));

        c = "Lead";
        add (c, "Singing Lead", 1.5f, amp (BOU, LEAD, 6, 5, 6.5f, 5, 4.5f, 5, O212, DYN, 38, 5, { { "brasa_drive", 3 }, { "punho_on", 1 }, { "punho_sustain", 5 }, { "eco_on", 1 }, { "eco_time", 460 }, { "eco_feedback", 30 }, { "eco_mix", 22 }, { "room_mix", 20 } }));
        add (c, "Arena Solo", 2, amp (BRI, LEAD, 6.5f, 5, 7, 5.5f, 5, 5.5f, C412, CON, 36, 10, { { "brasa_drive", 3.5f }, { "gate", 2.5f }, { "dobra_on", 1 }, { "dobra_mix", 35 }, { "eco_on", 1 }, { "eco_sync", 3 }, { "eco_feedback", 32 }, { "eco_mix", 24 }, { "room_place", WAREHOUSE }, { "room_mix", 18 } }));
        add (c, "Fuzz Hero", -2.5f, amp (BRI, CRUNCH, 4, 4.5f, 6, 5.5f, 5, 5, C412, DYN, 34, 4, { { "faisca_on", 1 }, { "faisca_fuzz", 7 }, { "faisca_level", -4 }, { "brasa_on", 0 }, { "gate", 3 }, { "eco_on", 1 }, { "eco_mix", 18 }, { "room_place", CLUB }, { "room_mix", 18 } }));

        c = "Textures";
        add (c, "Slow Clouds", 3.5f, amp (AME, CLEAN, 3.5f, 4.5f, 5, 5.5f, 4.5f, 4.5f, O212, CON, 40, 20, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_sustain", 7 }, { "dobra_on", 1 }, { "dobra_mode", 2 }, { "eco_on", 1 }, { "eco_time", 620 }, { "eco_feedback", 55 }, { "eco_mix", 40 }, { "eco_mod", 5 }, { "mola_on", 1 }, { "mola_mode", 2 }, { "mola_mix", 35 }, { "room_place", WAREHOUSE }, { "room_mix", 40 }, { "room_distance", 80 }, { "room_decay", 170 } }));
        add (c, "Torn Speaker", -1.5f, amp (ORI, CRUNCH, 7, 4, 6.5f, 5, 4, 7, T112, DYN, 15, 2, { { "faisca_on", 1 }, { "faisca_mode", 2 }, { "faisca_starve", 6 }, { "faisca_level", -4 }, { "brasa_on", 0 }, { "gate", 3 }, { "room_place", WAREHOUSE }, { "room_mix", 22 } }));
        add (c, "Echo Before Drive", -3, amp (BRI, CRUNCH, 6, 4.5f, 6, 5.5f, 5, 5, C412, TUB, 34, 8, { { "eco_on", 1 }, { "eco_time", 500 }, { "eco_feedback", 45 }, { "eco_mix", 32 }, { "brasa_drive", 4 }, { "room_mix", 24 } }), "punho,faisca,eco,brasa,amp,dobra,mola");

        c = "Bass and direct";
        add (c, "Bass Through Tubes", -1, amp (ORI, CLEAN, 5, 6.5f, 5, 4, 3.5f, 5, M412, DYN, 45, 5, { { "brasa_on", 0 }, { "punho_on", 1 }, { "punho_mode", 1 }, { "punho_sustain", 6 }, { "room_mix", 6 } }));
        add (c, "Head Only (for your IR)", 0, amp (BRI, CRUNCH, 5, 5, 6, 5.5f, 5, 5, C412, DYN, 30, 4, { { "amp_cabon", 0 }, { "brasa_on", 0 }, { "room_on", 0 } }));
        return out;
    }();
    return list;
}

// Aplica valores e ordem. "setOrder" recebe o texto da ordem (vazio = normal). Na thread da janela.
template <typename SetOrder>
void applyPreset (juce::AudioProcessorValueTreeState& state, const RigPreset& preset, SetOrder&& setOrder)
{
    presets::apply (state, preset.values, { "output_mode" });
    setOrder (juce::String (preset.order != nullptr ? preset.order : ""));
}
} // namespace rig2
