#pragma once

// Gerado por tools/cenarios/rig2_recursos.py. Não editar.
// Cena: pontos da janela (1280 de largura). Peças: metros, y para baixo, a partir do canto da imagem.

#include <array>

namespace rig2::art
{
struct Box { float x, y, w, h; };
struct Camera { float eye[3], target[3], lens; };
struct SceneInfo { const char* key; Camera camera; std::array<Box, 5> cabs, heads; std::array<Box, 4> mics; std::array<Box, 5> pedals; Box rack, pedalsOff, rackOff; };
struct KnobPlace { int style; float radius, x, y; };
struct Piece { const char* key; float width, height; int numKnobs; std::array<KnobPlace, 8> knobs; };
enum KnobStyle { saia = 0, creme, torneado, ponteiro, copo };

inline const std::array<SceneInfo, 0> scenes { {
} };

inline const std::array<Piece, 5> headPieces { {
    { "original", 0.72f, 0.30385f, 7, { { { 0, 0.015f, 0.19f, 0.21f }, { 0, 0.015f, 0.2475f, 0.21f }, { 0, 0.015f, 0.305f, 0.21f }, { 0, 0.015f, 0.3625f, 0.21f }, { 0, 0.015f, 0.42f, 0.21f }, { 0, 0.015f, 0.4775f, 0.21f }, { 0, 0.015f, 0.535f, 0.21f } } } },
    { "american", 0.72f, 0.30385f, 7, { { { 1, 0.015f, 0.19f, 0.091f }, { 1, 0.015f, 0.2475f, 0.091f }, { 1, 0.015f, 0.305f, 0.091f }, { 1, 0.015f, 0.3625f, 0.091f }, { 1, 0.015f, 0.42f, 0.091f }, { 1, 0.015f, 0.4775f, 0.091f }, { 1, 0.015f, 0.535f, 0.091f } } } },
    { "british", 0.72f, 0.30385f, 7, { { { 3, 0.015f, 0.19f, 0.21f }, { 3, 0.015f, 0.2475f, 0.21f }, { 3, 0.015f, 0.305f, 0.21f }, { 3, 0.015f, 0.3625f, 0.21f }, { 3, 0.015f, 0.42f, 0.21f }, { 3, 0.015f, 0.4775f, 0.21f }, { 3, 0.015f, 0.535f, 0.21f } } } },
    { "modern", 0.72f, 0.30385f, 7, { { { 2, 0.015f, 0.19f, 0.21f }, { 2, 0.015f, 0.2475f, 0.21f }, { 2, 0.015f, 0.305f, 0.21f }, { 2, 0.015f, 0.3625f, 0.21f }, { 2, 0.015f, 0.42f, 0.21f }, { 2, 0.015f, 0.4775f, 0.21f }, { 2, 0.015f, 0.535f, 0.21f } } } },
    { "boutique", 0.72f, 0.30385f, 7, { { { 4, 0.015f, 0.19f, 0.21f }, { 4, 0.015f, 0.2475f, 0.21f }, { 4, 0.015f, 0.305f, 0.21f }, { 4, 0.015f, 0.3625f, 0.21f }, { 4, 0.015f, 0.42f, 0.21f }, { 4, 0.015f, 0.4775f, 0.21f }, { 4, 0.015f, 0.535f, 0.21f } } } },
} };
inline const std::array<Piece, 5> pedalPieces { {
    { "faisca", 0.10602f, 0.14792f, 4, { { { 0, 0.0088f, 0.0345f, 0.0375f }, { 0, 0.0088f, 0.0715f, 0.0375f }, { 0, 0.0088f, 0.0345f, 0.0663f }, { 0, 0.0088f, 0.0715f, 0.0663f } } } },
    { "brasa", 0.10602f, 0.14792f, 4, { { { 1, 0.0086f, 0.0345f, 0.0375f }, { 1, 0.0086f, 0.0715f, 0.0375f }, { 1, 0.0086f, 0.0345f, 0.0663f }, { 1, 0.0086f, 0.0715f, 0.0663f } } } },
} };
inline const Piece compPiece ={ "punho", 0.49f, 0.093947f, 5, { { { 2, 0.0135f, 0.267f, 0.041f }, { 2, 0.0105f, 0.313f, 0.041f }, { 2, 0.0105f, 0.351f, 0.041f }, { 2, 0.0105f, 0.389f, 0.041f }, { 2, 0.0135f, 0.435f, 0.041f } } } };
} // namespace rig2::art
