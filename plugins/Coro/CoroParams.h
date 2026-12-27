#pragma once

// Coro: dez efeitos de voz num plugin só. Aqui ficam só os dados que ligam a
// interface aos motores (sem JUCE). Unidades e faixas estão ao lado de cada campo.

namespace coro
{
// Também é a ordem do sinal. Os quatro primeiros formam um bloco só (PitchBlock),
// que analisa a voz uma vez e tem uma única latência.
enum Effect { tune = 0, pitch, harmony, doubler, vocoder, grit, radio, chop, reverse, halo, numEffects };

enum Scale { majorScale = 0, minorScale, harmonicMinor, majorPenta, minorPenta, chromatic, numScales };

// Intervalos das vozes de harmonia, em graus da escala (na cromática, em semitons equivalentes).
enum Interval { voiceOff = 0, octaveDown, sixthDown, fifthDown, fourthDown, thirdDown, unison,
                thirdUp, fourthUp, fifthUp, sixthUp, octaveUp, numIntervals };

// Tom e andamento valem para todos os efeitos.
struct Context
{
    int key = 0;             // 0 = C ... 11 = B
    int scale = majorScale;
    double bpm = 120.0;
    double ppq = 0.0;        // posição do DAW no início do bloco, em semínimas
    bool playing = false;    // parado: Chop e Reverse contam o próprio tempo
    double detectedHz = 0.0; // altura da voz; 0 = sem altura definida (preenchido pelo PitchBlock)
};

// Afinação automática. speed 0 = lenta e natural, 100 = instantânea, robótica.
struct TuneParams { bool on = false; float speed = 60, amount = 100, humanize = 20; };          // %
// Mudança de tom com formantes independentes. mix < 100 mistura com a voz original.
struct PitchParams { bool on = false; float semitones = 0, cents = 0, formant = 0, mix = 100; }; // -12..12, -50..50, -12..12 st, %
// Até quatro vozes de harmonia dentro do tom.
struct HarmonyParams
{
    bool on = false;
    int voice[4] = { thirdUp, fifthUp, voiceOff, voiceOff };
    float level = -6;        // dB, -36..6, vozes em relação à voz principal
    float spread = 70;       // %, abertura no estéreo
    float humanize = 30;     // %, pequenas diferenças de tempo e afinação
    float formant = 0;       // semitons, -6..6
};
struct DoublerParams { bool on = false; int voices = 0 /* 0 = 2 vozes, 1 = 4, 2 = 8 */; float detune = 12 /* cents 0..40 */, timing = 18 /* ms 0..50 */, width = 100 /* % */, level = -6 /* dB -36..6 */; };

enum VocoderMode { vocoderChord = 0, vocoderFollow, vocoderDrone, vocoderWhisper }; // acorde do tom, segue a voz, tônica grave, ruído
struct VocoderParams { bool on = false; int mode = vocoderChord; float tone = 5 /* 0..10 */, formant = 0 /* st -12..12 */, detail = 50 /* % consoantes */, mix = 100 /* % */; };
enum GritMode { gritTube = 0, gritTape, gritFuzz, gritCrush };
struct GritParams { bool on = false; int mode = gritTube; float drive = 4 /* 0..10 */, tone = 5 /* 0..10 */, mix = 50 /* % */; };
enum RadioMode { radioPhone = 0, radioAm, radioMegaphone, radioVinyl };
struct RadioParams { bool on = false; int mode = radioPhone; float amount = 70 /* % estreitamento e sujeira */, noise = 10 /* % */, mix = 100 /* % */; };
enum ChopPattern { chopStraight = 0, chopTrance, chopTriplet, chopStutter, chopGallop };
enum Division { div1_4 = 0, div1_8, div1_8T, div1_16, div1_16T, div1_32 };
struct ChopParams { bool on = false; int pattern = chopStraight; int division = div1_8; float depth = 100 /* % */, smooth = 20 /* % */, pan = 0 /* % alterna os lados */; };
enum ReverseSize { rev1_8 = 0, rev1_4, rev1_2, rev1_1 };
struct ReverseParams { bool on = false; int size = rev1_4; float feedback = 20 /* % 0..90 */, mix = 50 /* % */; };
enum HaloMode { haloOctave = 0, haloFifth, haloDark };                     // brilho uma oitava acima, quinta + oitava, sem brilho
struct HaloParams { bool on = false; int mode = haloOctave; float size = 60 /* % */, decay = 4 /* s 0.5..15 */, shimmer = 40 /* % */, tone = 6 /* 0..10 */, mix = 30 /* % */; bool freeze = false; };

struct Settings
{
    Context context;
    TuneParams tune;
    PitchParams pitch;
    HarmonyParams harmony;
    DoublerParams doubler;
    VocoderParams vocoder;
    GritParams grit;
    RadioParams radio;
    ChopParams chop;
    ReverseParams reverse;
    HaloParams halo;
    float mix = 100;    // % geral
    float output = 0;   // dB -24..12
};
} // namespace coro
