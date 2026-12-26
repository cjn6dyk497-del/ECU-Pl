#pragma once
#include <array>

// Sala: reverb e delay numa sala simulada. Dados que ligam a interface ao motor (sem JUCE).
namespace sala
{
enum Material { concrete = 0, brick, wood, glass, tile, plaster, carpet, curtain, foam, numMaterials };
enum MicModel { discPair = 0, cardioidPair, condenserMic, tubeMic, dynamicMic, broadcastMic, ribbonMic, omniMic, numMicModels };
constexpr int maxMics = 3;

struct Mic
{
    bool on = false;
    int model = condenserMic;
    float x = 0.5f, y = 0.5f; // 0..1 da largura e do comprimento
    float level = 0;          // dB, -36..12 (-36 = mudo)
    float pan = 0;            // -100..100

    bool operator== (const Mic& o) const { return on == o.on && model == o.model && x == o.x && y == o.y && level == o.level && pan == o.pan; }
};

struct Params
{
    // Sala em metros. x = largura (esquerda para direita), y = comprimento (frente para o fundo), z = altura.
    float width = 8, length = 12, height = 4;       // 2..40, 2..60, 2..20
    int walls = plaster, floor = wood, ceiling = plaster; // Material
    float sourceX = 0.5f, sourceY = 0.25f;          // 0..1 da largura e do comprimento
    float listenerX = 0.5f, listenerY = 0.7f;       // 0..1; o microfone 1, que olha para y = 0 (para a frente)
    int source = 1;                                 // quem soa (SourceKind em RoomModel.h)
    int micModel = discPair;                        // o microfone 1 está sempre ligado
    float micLevel = 0, micPan = 0;
    std::array<Mic, maxMics - 1> more { { { false, condenserMic, 0.5f, 0.35f }, { false, omniMic, 0.3f, 0.9f } } };
    bool micAlign = false;                          // todos recebem o som direto ao mesmo tempo
    bool micSound = false;                          // timbre dos microfones; desligado, o áudio passa sem coloração

    float decay = 100;       // %, 25..400, multiplica o tempo natural da sala
    float damping = 50;      // %, 0..100, perda de agudos (50 = natural)
    float diffusion = 70;    // %
    float preDelay = 0;      // ms, 0..200, somado ao tempo natural
    float early = 0, late = 0; // dB, -36..6 (-36 = mudo)
    float motion = 20;       // %, modulação da cauda
    bool freeze = false;     // segura a cauda

    bool delayOn = false;
    int delaySync = 0;       // 0 = livre; 1.. = 1/2, 1/4, 1/4 pontuada, 1/8, 1/8 pontuada, 1/8 tercina, 1/16
    float delayTime = 350;   // ms, 20..2000
    float feedback = 35;     // %, 0..95
    float delayTone = 6;     // 0..10
    bool pingPong = true;
    float delayLevel = -8;   // dB, -36..6
    float delayToRoom = 40;  // %, quanto do delay entra na sala

    float lowCut = 80, highCut = 14000; // Hz, 20..1000 e 1000..20000, só no efeito
    float stereo = 100;      // %, 0..150
    float mix = 30;          // %
    float output = 0;        // dB, -24..12
    bool openAir = false;    // ao ar livre: sem paredes nem teto; o que volta é eco de longe
    double bpm = 120;
};
} // namespace sala
