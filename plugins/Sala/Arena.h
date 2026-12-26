#pragma once

// Cenários da Sala: cada um é um lugar com desenho próprio, visto de dentro, de trás do
// ouvinte para a frente (y = 0). O som continua vindo só de SalaParams; o cenário é o visual
// e o preset de entrada. O desenho se adapta a qualquer medida e aos materiais escolhidos.

#include <juce_gui_basics/juce_gui_basics.h>

#include "RoomModel.h"

#include <array>
#include <functional>
#include <vector>

namespace sala
{
struct Vec3
{
    double x = 0, y = 0, z = 0;
    Vec3 operator+ (Vec3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator- (Vec3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator* (double k) const { return { x * k, y * k, z * k }; }
    double dot (Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
    double length() const { return std::sqrt (dot (*this)); }
};

// O que a janela entrega ao cenário. Metros: x 0..width, y 0 (frente)..length, z 0 (chão)..height.
struct ArenaView
{
    Params p;
    juce::Rectangle<float> bounds;                                     // área visível, em pixels
    std::function<juce::Point<float> (Vec3)> project;                  // só para pontos à frente da câmera
    std::function<juce::Path (const std::vector<Vec3>&)> polygon;      // recorta no plano da câmera; pode vir vazio
    std::function<float (Vec3)> pixelsPerMetre;                        // tamanho aparente naquele ponto
    std::function<bool (Vec3)> inFront;                                // está à frente da câmera?
    double time = 0;                                                   // segundos, para o que se move
    float tail = 0;                                                    // 0..1, cauda do reverb soando agora
    float hit = 0;                                                     // 0..1, clarão do último ataque
};

struct Arena
{
    const char* key;      // salvo no projeto; não mudar
    const char* name;     // em inglês
    const char* tagline;  // frase curta em inglês
    const char* preset;   // preset de fábrica com que o cenário entra
    juce::uint32 accent;  // cor de destaque (0xffRRGGBB)
    const char* source;   // o que soa ali se ninguém escolher outra coisa (ver ObjectSprite.h)
};

struct Source // o que pode soar na sala, na ordem de SourceKind; a chave é salva no projeto
{
    const char* key;
    const char* name;
    const char* sprite; // desenho (SpriteInfo.h)
};
inline constexpr std::array<Source, numSources> sources { { { "speaker", "Speaker", "speaker" }, { "voice", "Voice", "singer" }, { "guitar", "Guitar", "guitar" }, { "amp", "Amp", "amp" },
                                                            { "drums", "Drums", "drums" }, { "piano", "Piano", "piano" }, { "cello", "Cello", "cello" } } };

inline int findSource (const juce::String& key)
{
    for (std::size_t i = 0; i < sources.size(); ++i)
        if (key == sources[i].key)
            return static_cast<int> (i);
    return -1;
}
} // namespace sala
