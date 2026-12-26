#pragma once

#include "../../common/plugin/ParamSpec.h"
#include "CoroParams.h"

#include <array>
#include <vector>

// Os dez efeitos do Coro e seus controles, na ordem do sinal. O ID de cada
// parâmetro é "<efeito>_<campo>" e não pode mudar (projetos salvos dependem dele).
struct CoroControl
{
    ParamSpec spec;
    const char* tip;                          // ajuda curta, em inglês
    void (*set) (coro::Settings&, float);     // para onde o valor vai no motor
};

struct CoroModule
{
    const char* key;
    const char* name;
    const char* subtitle;
    const char* tip;
    void (*setOn) (coro::Settings&, bool);
    std::vector<CoroControl> controls;
};

namespace corodef
{
using S = coro::Settings;

constexpr const char* intervals = "Off|Octave Down|6th Down|5th Down|4th Down|3rd Down|Unison|3rd Up|4th Up|5th Up|6th Up|Octave Up";

inline ParamSpec percent (const char* id, const char* name, float def)
{
    return { id, name, name, 0.0f, 100.0f, 1.0f, def, 0, " %" };
}

inline ParamSpec choice (const char* id, const char* name, const char* options, int count, int def)
{
    return { id, name, name, 0.0f, static_cast<float> (count - 1), 1.0f, static_cast<float> (def), 0, "", false, options };
}

inline ParamSpec knob (const char* id, const char* name, float lo, float hi, float step, float def, int decimals, const char* suffix)
{
    return { id, name, name, lo, hi, step, def, decimals, suffix };
}

inline ParamSpec seconds (const char* id, const char* name, float lo, float hi, float def)
{
    return { id, name, name, lo, hi, 0.1f, def, 1, " s", true };
}

inline int asIndex (float v) { return static_cast<int> (v + 0.5f); }

// Na ordem de coro::Effect.
inline const std::array<CoroModule, coro::numEffects>& modules()
{
    static const std::array<CoroModule, coro::numEffects> list { {
        { "tune", "Tune", "Pitch correction", "Pulls every note into the song key. Set Key and Scale first.",
          [] (S& s, bool v) { s.tune.on = v; },
          { { percent ("speed", "Speed", 60), "How fast notes snap into place. Low is natural, 100 is the robotic hard-tune sound.", [] (S& s, float v) { s.tune.speed = v; } },
            { percent ("amount", "Amount", 100), "How close to the perfect note. Lower keeps more of the original singing.", [] (S& s, float v) { s.tune.amount = v; } },
            { percent ("humanize", "Humanize", 20), "Relaxes long notes so vibrato stays alive.", [] (S& s, float v) { s.tune.humanize = v; } } } },

        { "pitch", "Pitch", "Key & character", "Makes the voice higher or lower, and changes its character.",
          [] (S& s, bool v) { s.pitch.on = v; },
          { { knob ("semitones", "Semitones", -12, 12, 1, 0, 0, " st"), "Moves the voice up or down. 12 is one octave.", [] (S& s, float v) { s.pitch.semitones = v; } },
            { knob ("cents", "Fine", -50, 50, 1, 0, 0, " ct"), "Fine tuning, in hundredths of a semitone.", [] (S& s, float v) { s.pitch.cents = v; } },
            { knob ("formant", "Formant", -12, 12, 0.1f, 0, 1, " st"), "Size of the singer: left is bigger and deeper, right is smaller and brighter.", [] (S& s, float v) { s.pitch.formant = v; } },
            { percent ("mix", "Mix", 100), "Blend with the original voice.", [] (S& s, float v) { s.pitch.mix = v; } } } },

        { "harmony", "Harmony", "Four backing voices", "Sings up to four extra voices that follow the song key.",
          [] (S& s, bool v) { s.harmony.on = v; },
          { { choice ("voice1", "Voice 1", intervals, coro::numIntervals, coro::thirdUp), "Interval sung by backing voice 1.", [] (S& s, float v) { s.harmony.voice[0] = asIndex (v); } },
            { choice ("voice2", "Voice 2", intervals, coro::numIntervals, coro::fifthUp), "Interval sung by backing voice 2.", [] (S& s, float v) { s.harmony.voice[1] = asIndex (v); } },
            { choice ("voice3", "Voice 3", intervals, coro::numIntervals, coro::voiceOff), "Interval sung by backing voice 3.", [] (S& s, float v) { s.harmony.voice[2] = asIndex (v); } },
            { choice ("voice4", "Voice 4", intervals, coro::numIntervals, coro::voiceOff), "Interval sung by backing voice 4.", [] (S& s, float v) { s.harmony.voice[3] = asIndex (v); } },
            { knob ("level", "Level", -36, 6, 0.1f, -6, 1, " dB"), "Volume of the backing voices.", [] (S& s, float v) { s.harmony.level = v; } },
            { percent ("spread", "Spread", 70), "Opens the voices to the left and right.", [] (S& s, float v) { s.harmony.spread = v; } },
            { percent ("humanize", "Humanize", 30), "Small timing and pitch differences, like real singers.", [] (S& s, float v) { s.harmony.humanize = v; } },
            { knob ("formant", "Formant", -6, 6, 0.1f, 0, 1, " st"), "Character of the backing voices: deeper or brighter.", [] (S& s, float v) { s.harmony.formant = v; } } } },

        { "doubler", "Doubler", "Thicker & wider", "Copies of the voice, slightly apart, for a thick and wide sound.",
          [] (S& s, bool v) { s.doubler.on = v; },
          { { choice ("voices", "Voices", "2|4|8", 3, 0), "How many copies.", [] (S& s, float v) { s.doubler.voices = asIndex (v); } },
            { knob ("detune", "Detune", 0, 40, 0.1f, 12, 1, " ct"), "Pitch difference between the copies.", [] (S& s, float v) { s.doubler.detune = v; } },
            { knob ("timing", "Timing", 0, 50, 0.1f, 18, 1, " ms"), "Time difference between the copies.", [] (S& s, float v) { s.doubler.timing = v; } },
            { percent ("width", "Width", 100), "Opens the copies to the left and right.", [] (S& s, float v) { s.doubler.width = v; } },
            { knob ("level", "Level", -36, 6, 0.1f, -6, 1, " dB"), "Volume of the copies.", [] (S& s, float v) { s.doubler.level = v; } } } },

        { "vocoder", "Vocoder", "Talking synth", "The voice speaks through a synthesizer. Set Key and Scale first.",
          [] (S& s, bool v) { s.vocoder.on = v; },
          { { choice ("mode", "Mode", "Chord|Follow|Drone|Whisper", 4, 0), "Chord: chord of the key. Follow: sings your melody. Drone: one low note. Whisper: only breath.", [] (S& s, float v) { s.vocoder.mode = asIndex (v); } },
            { knob ("tone", "Tone", 0, 10, 0.1f, 5, 1, ""), "Dark to bright.", [] (S& s, float v) { s.vocoder.tone = v; } },
            { knob ("formant", "Formant", -12, 12, 0.1f, 0, 1, " st"), "Deeper or brighter character.", [] (S& s, float v) { s.vocoder.formant = v; } },
            { percent ("detail", "Detail", 50), "More consonants, clearer words.", [] (S& s, float v) { s.vocoder.detail = v; } },
            { percent ("mix", "Mix", 100), "Blend with the voice that comes in.", [] (S& s, float v) { s.vocoder.mix = v; } } } },

        { "grit", "Grit", "Saturation & crush", "Adds warmth, edge or full destruction.",
          [] (S& s, bool v) { s.grit.on = v; },
          { { choice ("mode", "Mode", "Tube|Tape|Fuzz|Crush", 4, 0), "Tube: warm. Tape: soft and round. Fuzz: aggressive. Crush: old digital.", [] (S& s, float v) { s.grit.mode = asIndex (v); } },
            { knob ("drive", "Drive", 0, 10, 0.1f, 4, 1, ""), "How much distortion.", [] (S& s, float v) { s.grit.drive = v; } },
            { knob ("tone", "Tone", 0, 10, 0.1f, 5, 1, ""), "Dark to bright.", [] (S& s, float v) { s.grit.tone = v; } },
            { percent ("mix", "Mix", 50), "Blend with the clean voice.", [] (S& s, float v) { s.grit.mix = v; } } } },

        { "radio", "Radio", "Phones & old speakers", "Makes the voice come out of a small or old device.",
          [] (S& s, bool v) { s.radio.on = v; },
          { { choice ("mode", "Mode", "Phone|AM Radio|Megaphone|Vinyl", 4, 0), "Which device the voice comes out of.", [] (S& s, float v) { s.radio.mode = asIndex (v); } },
            { percent ("amount", "Amount", 70), "How small and dirty the device sounds.", [] (S& s, float v) { s.radio.amount = v; } },
            { percent ("noise", "Noise", 10), "Hiss, static or crackle.", [] (S& s, float v) { s.radio.noise = v; } },
            { percent ("mix", "Mix", 100), "Blend with the clean voice.", [] (S& s, float v) { s.radio.mix = v; } } } },

        { "chop", "Chop", "Rhythmic gate", "Cuts the voice in time with the song.",
          [] (S& s, bool v) { s.chop.on = v; },
          { { choice ("pattern", "Pattern", "Straight|Trance|Triplet|Stutter|Gallop", 5, 0), "The rhythm of the cuts.", [] (S& s, float v) { s.chop.pattern = asIndex (v); } },
            { choice ("division", "Rate", "1/4|1/8|1/8 T|1/16|1/16 T|1/32", 6, coro::div1_8), "Length of each step. T means triplet.", [] (S& s, float v) { s.chop.division = asIndex (v); } },
            { percent ("depth", "Depth", 100), "How much is cut. 100 goes to silence.", [] (S& s, float v) { s.chop.depth = v; } },
            { percent ("smooth", "Smooth", 20), "Hard cuts or soft pulses.", [] (S& s, float v) { s.chop.smooth = v; } },
            { percent ("pan", "Pan", 0), "Throws the steps from side to side.", [] (S& s, float v) { s.chop.pan = v; } } } },

        { "reverse", "Reverse", "Backwards echoes", "Repeats what you sang, backwards, in time with the song.",
          [] (S& s, bool v) { s.reverse.on = v; },
          { { choice ("size", "Length", "1/8|1/4|1/2|1 Bar", 4, coro::rev1_4), "Length of each backwards piece.", [] (S& s, float v) { s.reverse.size = asIndex (v); } },
            { knob ("feedback", "Feedback", 0, 90, 1, 20, 0, " %"), "How many times it repeats.", [] (S& s, float v) { s.reverse.feedback = v; } },
            { percent ("mix", "Mix", 50), "Blend with the voice.", [] (S& s, float v) { s.reverse.mix = v; } } } },

        { "halo", "Halo", "Shimmer reverb", "A huge space with a glow above the voice.",
          [] (S& s, bool v) { s.halo.on = v; },
          { { choice ("mode", "Mode", "Octave|Fifth|Dark", 3, 0), "Octave: glow one octave up. Fifth: fifth and octave. Dark: no glow.", [] (S& s, float v) { s.halo.mode = asIndex (v); } },
            { choice ("freeze", "Freeze", "Off|On", 2, 0), "Holds the current sound forever, like a pad.", [] (S& s, float v) { s.halo.freeze = v >= 0.5f; } },
            { percent ("size", "Size", 60), "Size of the space.", [] (S& s, float v) { s.halo.size = v; } },
            { seconds ("decay", "Decay", 0.5f, 15.0f, 4), "How long the sound lasts.", [] (S& s, float v) { s.halo.decay = v; } },
            { percent ("shimmer", "Shimmer", 40), "Amount of high glow.", [] (S& s, float v) { s.halo.shimmer = v; } },
            { knob ("tone", "Tone", 0, 10, 0.1f, 6, 1, ""), "Dark to bright.", [] (S& s, float v) { s.halo.tone = v; } },
            { percent ("mix", "Mix", 30), "Amount of reverb.", [] (S& s, float v) { s.halo.mix = v; } } } },
    } };
    return list;
}

// Controles gerais, sem prefixo.
inline const std::vector<CoroControl>& globals()
{
    static const std::vector<CoroControl> list {
        { choice ("key", "Key", "C|C#|D|D#|E|F|F#|G|G#|A|A#|B", 12, 0), "The key of your song. Used by Tune, Harmony and Vocoder.", [] (S& s, float v) { s.context.key = asIndex (v); } },
        { choice ("scale", "Scale", "Major|Minor|Harmonic Minor|Major Pentatonic|Minor Pentatonic|Chromatic", coro::numScales, 0), "The scale of your song. Not sure? Try Major for happy songs and Minor for sad ones.", [] (S& s, float v) { s.context.scale = asIndex (v); } },
        { percent ("mix", "Mix", 100), "Blend of all effects with the original voice.", [] (S& s, float v) { s.mix = v; } },
        { knob ("output", "Output", -24, 12, 0.1f, 0, 1, " dB"), "Final volume.", [] (S& s, float v) { s.output = v; } },
    };
    return list;
}
} // namespace corodef
