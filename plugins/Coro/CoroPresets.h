#pragma once

#include "../../common/plugin/Presets.h"
#include "CoroParams.h"

// Presets de fábrica do Coro. Guardam só o que muda em relação ao padrão (tudo
// desligado). Tom e escala ficam de fora: são da música, não do preset.
// "output" iguala o volume percebido (conferido em tools/coro_snapshot.cpp).
namespace coropresets
{
inline const juce::StringArray& keep()
{
    static const juce::StringArray ids { "key", "scale" };
    return ids;
}

inline const std::vector<FactoryPreset>& list()
{
    using namespace coro;
    static const std::vector<FactoryPreset> all {
        // O primeiro é o estado inicial do plugin.
        { "Basics", "Clean Start", {} },
        { "Basics", "Gentle Tune", { { "tune_on", 1 }, { "tune_speed", 45 }, { "tune_amount", 85 }, { "tune_humanize", 40 } } },
        { "Basics", "Simple Double", { { "doubler_on", 1 }, { "doubler_detune", 5 }, { "doubler_timing", 20 }, { "doubler_level", -9 } } },
        { "Basics", "Soft Space", { { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 40 }, { "halo_decay", 1.8f }, { "halo_shimmer", 0 }, { "halo_mix", 18 } } },

        { "Pop", "Radio Ready Lead", { { "tune_on", 1 }, { "tune_speed", 65 }, { "tune_humanize", 20 }, { "doubler_on", 1 }, { "doubler_detune", 6 }, { "doubler_timing", 18 }, { "doubler_level", -11 }, { "grit_on", 1 }, { "grit_mode", gritTape }, { "grit_drive", 2.5f }, { "grit_tone", 6 }, { "grit_mix", 35 } } },
        { "Pop", "Wide Chorus", { { "tune_on", 1 }, { "tune_speed", 65 }, { "doubler_on", 1 }, { "doubler_voices", 1 }, { "doubler_detune", 10 }, { "doubler_timing", 22 }, { "doubler_level", -7 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 45 }, { "halo_decay", 2 }, { "halo_shimmer", 0 }, { "halo_mix", 16 }, { "output", -1 } } },
        { "Pop", "Big Hook Stack", { { "tune_on", 1 }, { "tune_speed", 70 }, { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", fifthUp }, { "harmony_level", -9 }, { "harmony_spread", 90 }, { "harmony_formant", -1 }, { "doubler_on", 1 }, { "doubler_detune", 8 }, { "doubler_level", -10 }, { "output", -1.5f } } },
        { "Pop", "Whisper Layer", { { "vocoder_on", 1 }, { "vocoder_mode", vocoderWhisper }, { "vocoder_tone", 7 }, { "vocoder_detail", 70 }, { "vocoder_mix", 35 }, { "doubler_on", 1 }, { "doubler_detune", 5 }, { "doubler_timing", 24 }, { "doubler_level", -10 }, { "output", 2.5f } } },
        { "Pop", "Bright Air", { { "tune_on", 1 }, { "tune_speed", 60 }, { "pitch_on", 1 }, { "pitch_formant", 1 }, { "halo_on", 1 }, { "halo_mode", haloOctave }, { "halo_size", 50 }, { "halo_decay", 2.4f }, { "halo_shimmer", 25 }, { "halo_tone", 8 }, { "halo_mix", 18 } } },

        { "Trap & Hip-hop", "Melodic Trap", { { "tune_on", 1 }, { "tune_speed", 90 }, { "tune_humanize", 5 }, { "doubler_on", 1 }, { "doubler_detune", 7 }, { "doubler_timing", 16 }, { "doubler_level", -10 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 45 }, { "halo_decay", 2.2f }, { "halo_shimmer", 0 }, { "halo_mix", 15 } } },
        { "Trap & Hip-hop", "Hard Tune", { { "tune_on", 1 }, { "tune_speed", 100 }, { "tune_amount", 100 }, { "tune_humanize", 0 } } },
        { "Trap & Hip-hop", "Ad-lib Phone", { { "tune_on", 1 }, { "tune_speed", 85 }, { "tune_humanize", 5 }, { "radio_on", 1 }, { "radio_mode", radioPhone }, { "radio_amount", 85 }, { "radio_noise", 5 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 35 }, { "halo_decay", 1.5f }, { "halo_shimmer", 0 }, { "halo_mix", 14 } } },
        { "Trap & Hip-hop", "Low Shadow", { { "pitch_on", 1 }, { "pitch_semitones", -12 }, { "pitch_formant", -3 }, { "pitch_mix", 40 }, { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 3 }, { "grit_mix", 30 }, { "output", 2.5f } } },
        { "Trap & Hip-hop", "Slowed Down", { { "pitch_on", 1 }, { "pitch_semitones", -4 }, { "pitch_formant", -3 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 65 }, { "halo_decay", 3.5f }, { "halo_shimmer", 0 }, { "halo_tone", 4 }, { "halo_mix", 28 }, { "output", -1.5f } } },
        { "Trap & Hip-hop", "Stutter Drop", { { "tune_on", 1 }, { "tune_speed", 90 }, { "tune_humanize", 0 }, { "chop_on", 1 }, { "chop_pattern", chopStutter }, { "chop_division", div1_16 }, { "chop_depth", 90 }, { "chop_smooth", 15 }, { "chop_pan", 40 }, { "output", 1.5f } } },

        { "R&B & Soul", "Velvet Lead", { { "tune_on", 1 }, { "tune_speed", 45 }, { "tune_amount", 85 }, { "tune_humanize", 45 }, { "grit_on", 1 }, { "grit_mode", gritTape }, { "grit_drive", 3 }, { "grit_tone", 4.5f }, { "grit_mix", 40 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 45 }, { "halo_decay", 2.2f }, { "halo_shimmer", 0 }, { "halo_mix", 17 } } },
        { "R&B & Soul", "Silk Backgrounds", { { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", fifthUp }, { "harmony_voice3", thirdDown }, { "harmony_level", -8 }, { "harmony_spread", 90 }, { "harmony_humanize", 45 }, { "harmony_formant", -1 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 50 }, { "halo_decay", 2.5f }, { "halo_shimmer", 0 }, { "halo_mix", 20 }, { "output", -2.5f } } },
        { "R&B & Soul", "Late Night Double", { { "tune_on", 1 }, { "tune_speed", 55 }, { "tune_humanize", 35 }, { "doubler_on", 1 }, { "doubler_detune", 6 }, { "doubler_timing", 26 }, { "doubler_level", -8 }, { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 2.5f }, { "grit_tone", 4 }, { "grit_mix", 30 } } },
        { "R&B & Soul", "Old Record", { { "radio_on", 1 }, { "radio_mode", radioVinyl }, { "radio_amount", 45 }, { "radio_noise", 18 }, { "grit_on", 1 }, { "grit_mode", gritTape }, { "grit_drive", 3.5f }, { "grit_tone", 4 }, { "grit_mix", 50 } } },

        { "Rock", "Warm Edge", { { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 4 }, { "grit_mix", 35 }, { "doubler_on", 1 }, { "doubler_detune", 6 }, { "doubler_timing", 20 }, { "doubler_level", -12 } } },
        { "Rock", "Scream Fuzz", { { "grit_on", 1 }, { "grit_mode", gritFuzz }, { "grit_drive", 6 }, { "grit_tone", 5.5f }, { "grit_mix", 50 }, { "doubler_on", 1 }, { "doubler_detune", 9 }, { "doubler_level", -9 } } },
        { "Rock", "Garage Megaphone", { { "radio_on", 1 }, { "radio_mode", radioMegaphone }, { "radio_amount", 75 }, { "radio_noise", 8 }, { "radio_mix", 90 }, { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 5 }, { "grit_mix", 50 } } },
        { "Rock", "Arena Gang", { { "doubler_on", 1 }, { "doubler_voices", 2 }, { "doubler_detune", 16 }, { "doubler_timing", 32 }, { "doubler_level", -4 }, { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 3.5f }, { "grit_mix", 35 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 70 }, { "halo_decay", 2.5f }, { "halo_shimmer", 0 }, { "halo_mix", 20 }, { "output", -2 } } },
        { "Rock", "Slap Verse", { { "doubler_on", 1 }, { "doubler_detune", 3 }, { "doubler_timing", 50 }, { "doubler_width", 40 }, { "doubler_level", -7 }, { "grit_on", 1 }, { "grit_mode", gritTape }, { "grit_drive", 4.5f }, { "grit_mix", 50 }, { "output", -1 } } },

        { "Electronic", "Festival Robot", { { "vocoder_on", 1 }, { "vocoder_mode", vocoderChord }, { "vocoder_tone", 6.5f }, { "vocoder_detail", 60 }, { "vocoder_mix", 90 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 55 }, { "halo_decay", 2.5f }, { "halo_shimmer", 0 }, { "halo_mix", 18 } } },
        { "Electronic", "Trance Gate", { { "tune_on", 1 }, { "tune_speed", 80 }, { "chop_on", 1 }, { "chop_pattern", chopTrance }, { "chop_division", div1_16 }, { "chop_smooth", 25 }, { "chop_pan", 25 }, { "halo_on", 1 }, { "halo_mode", haloOctave }, { "halo_size", 70 }, { "halo_decay", 4 }, { "halo_shimmer", 35 }, { "halo_mix", 30 }, { "output", 1.5f } } },
        { "Electronic", "Follow Me Synth", { { "tune_on", 1 }, { "tune_speed", 95 }, { "tune_humanize", 0 }, { "vocoder_on", 1 }, { "vocoder_mode", vocoderFollow }, { "vocoder_tone", 6 }, { "vocoder_detail", 60 }, { "vocoder_mix", 75 }, { "output", 2 } } },
        { "Electronic", "High Chop Lead", { { "tune_on", 1 }, { "tune_speed", 95 }, { "tune_humanize", 0 }, { "pitch_on", 1 }, { "pitch_semitones", 7 }, { "pitch_formant", 3 }, { "chop_on", 1 }, { "chop_pattern", chopGallop }, { "chop_division", div1_16 }, { "chop_depth", 85 }, { "chop_smooth", 20 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 50 }, { "halo_decay", 2 }, { "halo_shimmer", 0 }, { "halo_mix", 20 }, { "output", 1 } } },
        { "Electronic", "Digital Decay", { { "grit_on", 1 }, { "grit_mode", gritCrush }, { "grit_drive", 5.5f }, { "grit_tone", 6 }, { "grit_mix", 60 }, { "reverse_on", 1 }, { "reverse_size", rev1_8 }, { "reverse_feedback", 40 }, { "reverse_mix", 30 }, { "output", -1 } } },

        { "Funk & Latin", "Baile Stutter", { { "pitch_on", 1 }, { "pitch_semitones", -3 }, { "pitch_formant", -2 }, { "grit_on", 1 }, { "grit_mode", gritTube }, { "grit_drive", 5.5f }, { "grit_mix", 45 }, { "chop_on", 1 }, { "chop_pattern", chopStutter }, { "chop_division", div1_16 }, { "chop_smooth", 12 } } },
        { "Funk & Latin", "Dark Baile Whisper", { { "pitch_on", 1 }, { "pitch_semitones", -5 }, { "pitch_formant", -4 }, { "vocoder_on", 1 }, { "vocoder_mode", vocoderWhisper }, { "vocoder_tone", 5 }, { "vocoder_mix", 45 }, { "grit_on", 1 }, { "grit_mode", gritCrush }, { "grit_drive", 4 }, { "grit_mix", 35 }, { "output", 3 } } },
        { "Funk & Latin", "MC Megaphone", { { "radio_on", 1 }, { "radio_mode", radioMegaphone }, { "radio_amount", 60 }, { "radio_noise", 4 }, { "radio_mix", 80 }, { "doubler_on", 1 }, { "doubler_detune", 8 }, { "doubler_level", -9 } } },
        { "Funk & Latin", "Country Duet", { { "tune_on", 1 }, { "tune_speed", 50 }, { "tune_humanize", 35 }, { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", voiceOff }, { "harmony_level", -5 }, { "harmony_spread", 20 }, { "harmony_humanize", 35 }, { "harmony_formant", -1 }, { "output", -1.5f } } },
        { "Funk & Latin", "Reggaeton Lead", { { "tune_on", 1 }, { "tune_speed", 85 }, { "tune_humanize", 10 }, { "doubler_on", 1 }, { "doubler_detune", 7 }, { "doubler_timing", 18 }, { "doubler_level", -9 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 40 }, { "halo_decay", 1.6f }, { "halo_shimmer", 0 }, { "halo_mix", 15 } } },
        { "Funk & Latin", "Samba Backing", { { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", thirdDown }, { "harmony_voice3", unison }, { "harmony_level", -7 }, { "harmony_spread", 80 }, { "harmony_humanize", 60 }, { "output", -2 } } },

        { "Worship & Ambient", "Sunday Lead", { { "tune_on", 1 }, { "tune_speed", 42 }, { "tune_amount", 85 }, { "tune_humanize", 45 }, { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", fifthUp }, { "harmony_level", -11 }, { "harmony_spread", 80 }, { "halo_on", 1 }, { "halo_mode", haloOctave }, { "halo_size", 60 }, { "halo_decay", 3 }, { "halo_shimmer", 20 }, { "halo_mix", 18 }, { "output", -1 } } },
        { "Worship & Ambient", "Cathedral Glow", { { "halo_on", 1 }, { "halo_mode", haloOctave }, { "halo_size", 90 }, { "halo_decay", 7 }, { "halo_shimmer", 50 }, { "halo_mix", 38 }, { "output", -3 } } },
        { "Worship & Ambient", "Fifth Heaven", { { "halo_on", 1 }, { "halo_mode", haloFifth }, { "halo_size", 85 }, { "halo_decay", 8 }, { "halo_shimmer", 45 }, { "halo_tone", 5.5f }, { "halo_mix", 40 }, { "output", -3.5f } } },
        { "Worship & Ambient", "Backwards Dream", { { "reverse_on", 1 }, { "reverse_size", rev1_2 }, { "reverse_feedback", 35 }, { "reverse_mix", 40 }, { "halo_on", 1 }, { "halo_mode", haloOctave }, { "halo_size", 80 }, { "halo_decay", 6 }, { "halo_shimmer", 40 }, { "halo_mix", 35 }, { "output", -4.5f } } },
        { "Worship & Ambient", "Deep Fog", { { "pitch_on", 1 }, { "pitch_semitones", -12 }, { "pitch_mix", 25 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 95 }, { "halo_decay", 10 }, { "halo_shimmer", 0 }, { "halo_tone", 3 }, { "halo_mix", 45 } } },

        { "Harmonies", "Third Above", { { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", voiceOff }, { "harmony_level", -6 }, { "harmony_spread", 30 }, { "harmony_formant", -1 }, { "output", -1 } } },
        { "Harmonies", "Third Below", { { "harmony_on", 1 }, { "harmony_voice1", thirdDown }, { "harmony_voice2", voiceOff }, { "harmony_level", -6 }, { "harmony_spread", 30 }, { "harmony_formant", -0.5f }, { "output", -1 } } },
        { "Harmonies", "Full Triad", { { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", fifthUp }, { "harmony_level", -7 }, { "harmony_spread", 85 }, { "harmony_formant", -1 }, { "output", -1.5f } } },
        { "Harmonies", "Gospel Choir", { { "harmony_on", 1 }, { "harmony_voice1", thirdUp }, { "harmony_voice2", fifthUp }, { "harmony_voice3", octaveUp }, { "harmony_voice4", fourthDown }, { "harmony_level", -8 }, { "harmony_spread", 100 }, { "harmony_humanize", 60 }, { "doubler_on", 1 }, { "doubler_voices", 1 }, { "doubler_detune", 11 }, { "doubler_timing", 28 }, { "doubler_level", -9 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 70 }, { "halo_decay", 3 }, { "halo_shimmer", 0 }, { "halo_mix", 22 }, { "output", -3.5f } } },
        { "Harmonies", "Octave Stack", { { "harmony_on", 1 }, { "harmony_voice1", octaveUp }, { "harmony_voice2", octaveDown }, { "harmony_level", -9 }, { "harmony_spread", 50 }, { "harmony_humanize", 20 }, { "output", -1 } } },
        { "Harmonies", "Low Quartet", { { "harmony_on", 1 }, { "harmony_voice1", thirdDown }, { "harmony_voice2", fifthDown }, { "harmony_voice3", octaveDown }, { "harmony_level", -8 }, { "harmony_spread", 70 }, { "harmony_humanize", 40 }, { "harmony_formant", -1.5f }, { "output", -2 } } },

        { "Creative FX", "Rewind Echoes", { { "reverse_on", 1 }, { "reverse_size", rev1_4 }, { "reverse_feedback", 50 }, { "reverse_mix", 45 }, { "doubler_on", 1 }, { "doubler_detune", 10 }, { "doubler_level", -10 }, { "output", -3 } } },
        { "Creative FX", "Side to Side", { { "chop_on", 1 }, { "chop_pattern", chopStraight }, { "chop_division", div1_8 }, { "chop_depth", 45 }, { "chop_smooth", 50 }, { "chop_pan", 100 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 50 }, { "halo_decay", 2.5f }, { "halo_shimmer", 0 }, { "halo_mix", 20 }, { "output", 3 } } },
        { "Creative FX", "Broken Transmission", { { "radio_on", 1 }, { "radio_mode", radioAm }, { "radio_amount", 85 }, { "radio_noise", 25 }, { "chop_on", 1 }, { "chop_pattern", chopStutter }, { "chop_division", div1_32 }, { "chop_depth", 60 }, { "chop_smooth", 10 }, { "reverse_on", 1 }, { "reverse_size", rev1_8 }, { "reverse_mix", 20 }, { "output", 0.5f } } },
        { "Creative FX", "Triplet Ghost", { { "vocoder_on", 1 }, { "vocoder_mode", vocoderWhisper }, { "vocoder_mix", 55 }, { "chop_on", 1 }, { "chop_pattern", chopTriplet }, { "chop_division", div1_8T }, { "chop_depth", 80 }, { "chop_smooth", 30 }, { "halo_on", 1 }, { "halo_mode", haloFifth }, { "halo_size", 75 }, { "halo_decay", 5 }, { "halo_shimmer", 45 }, { "halo_mix", 35 }, { "output", 2 } } },
        { "Creative FX", "Drone Prayer", { { "vocoder_on", 1 }, { "vocoder_mode", vocoderDrone }, { "vocoder_tone", 4.5f }, { "vocoder_detail", 55 }, { "vocoder_mix", 60 }, { "halo_on", 1 }, { "halo_mode", haloFifth }, { "halo_size", 85 }, { "halo_decay", 7 }, { "halo_shimmer", 35 }, { "halo_mix", 35 } } },

        { "Characters", "Friendly Robot", { { "tune_on", 1 }, { "tune_speed", 100 }, { "tune_humanize", 0 }, { "vocoder_on", 1 }, { "vocoder_mode", vocoderDrone }, { "vocoder_tone", 6 }, { "vocoder_detail", 65 }, { "vocoder_mix", 85 }, { "output", 1.5f } } },
        { "Characters", "Helium", { { "pitch_on", 1 }, { "pitch_semitones", 7 }, { "pitch_formant", 6 } } },
        { "Characters", "Giant", { { "pitch_on", 1 }, { "pitch_semitones", -7 }, { "pitch_formant", -5 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 60 }, { "halo_decay", 2 }, { "halo_shimmer", 0 }, { "halo_tone", 4 }, { "halo_mix", 14 } } },
        { "Characters", "Night Demon", { { "pitch_on", 1 }, { "pitch_semitones", -9 }, { "pitch_formant", -6 }, { "pitch_mix", 85 }, { "grit_on", 1 }, { "grit_mode", gritFuzz }, { "grit_drive", 4 }, { "grit_tone", 4 }, { "grit_mix", 35 }, { "halo_on", 1 }, { "halo_mode", haloDark }, { "halo_size", 75 }, { "halo_decay", 4 }, { "halo_shimmer", 0 }, { "halo_tone", 3.5f }, { "halo_mix", 22 } } },
        { "Characters", "Tiny Alien", { { "pitch_on", 1 }, { "pitch_semitones", 5 }, { "pitch_formant", 9 }, { "doubler_on", 1 }, { "doubler_detune", 28 }, { "doubler_timing", 8 }, { "doubler_level", -5 }, { "grit_on", 1 }, { "grit_mode", gritCrush }, { "grit_drive", 3 }, { "grit_mix", 30 }, { "output", -1 } } },
        { "Characters", "Walkie-Talkie", { { "radio_on", 1 }, { "radio_mode", radioPhone }, { "radio_amount", 100 }, { "radio_noise", 22 }, { "grit_on", 1 }, { "grit_mode", gritCrush }, { "grit_drive", 3 }, { "grit_mix", 40 } } },
    };
    return all;
}

// Índice pelo nome guardado no estado; sem nome = estado inicial.
inline int current (const juce::AudioProcessorValueTreeState& state)
{
    const auto name = state.state.getProperty (presets::nameProperty).toString();
    for (std::size_t i = 0; i < list().size(); ++i)
        if (name == list()[i].name)
            return static_cast<int> (i);
    return 0;
}

inline void apply (juce::AudioProcessorValueTreeState& state, int index)
{
    presets::apply (state, list()[static_cast<std::size_t> (index)], keep());
}

// O usuário mexeu em algo depois de escolher o preset?
inline bool isModified (juce::AudioProcessorValueTreeState& state, int index)
{
    const auto& preset = list()[static_cast<std::size_t> (index)];
    for (auto* p : state.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            const auto& id = ranged->paramID;
            if (id == "bypass" || keep().contains (id))
                continue;
            float wanted = ranged->convertFrom0to1 (ranged->getDefaultValue());
            for (const auto& [key, value] : preset.values)
                if (id == key)
                    wanted = value;
            const float span = ranged->getNormalisableRange().getRange().getLength();
            if (std::abs (ranged->convertFrom0to1 (ranged->getValue()) - wanted) > 1.0e-3f * span)
                return true;
        }
    return false;
}
} // namespace coropresets
