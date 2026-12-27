#pragma once

// Gerado por tools/cenarios/objetos.py; não editar à mão.
// Cada atlas (assets/objetos/<key>.jpg) tem 3 linhas de luz (ambiente, esquerda, direita) e um quadro por coluna.
// A máscara (<key>-m.png) tem 1 linha: R = cobertura do objeto, G = sombra no chão.
// Câmera a 1,6 m de altura, olhar horizontal. Giro 0 = de frente; positivo = frente para a direita.
namespace sala
{
struct SpriteInfo
{
    const char* key;
    int frames, width, height;   // quadros e tamanho de cada um, em px
    float perMetre;              // px por metro no plano do centro do objeto
    float anchorX, anchorY;      // px, ponto do chão no centro do objeto
    float firstAngle, stepAngle; // graus
    float sourceHeight;          // m, de onde sai o som, ou onde fica a cápsula do microfone
    float tubeTop, tubeBottom;   // px, trecho reto do tubo que pode ser esticado (0, 0 = não esticar)
    float distance;              // m, da câmera ao centro
};

inline constexpr SpriteInfo spriteInfos[] {
    { "speaker", 11, 374, 560, 380.5f, 187.0f, 494.04f, -75.0f, 15.0f, 1.1f, 189.6f, 463.6f, 4.0f },
    { "guitar", 7, 558, 560, 375.75f, 279.0f, 455.85f, -60.0f, 20.0f, 0.75f, 0.0f, 0.0f, 4.0f },
    { "amp", 7, 510, 440, 366.75f, 255.0f, 340.72f, -60.0f, 20.0f, 0.45f, 0.0f, 0.0f, 4.0f },
    { "drums", 7, 852, 460, 223.8f, 426.0f, 315.12f, -60.0f, 20.0f, 0.75f, 0.0f, 0.0f, 6.0f },
    { "piano", 7, 702, 480, 187.5f, 351.0f, 378.21f, -60.0f, 20.0f, 0.95f, 0.0f, 0.0f, 6.0f },
    { "cello", 7, 622, 560, 323.59f, 311.0f, 456.61f, -60.0f, 20.0f, 0.6f, 0.0f, 0.0f, 4.0f },
    { "singer", 11, 396, 640, 331.88f, 198.0f, 580.68f, -75.0f, 15.0f, 1.5f, 0.0f, 0.0f, 4.0f },
    { "disc", 12, 252, 572, 303.18f, 126.0f, 503.77f, 0.0f, 30.0f, 1.5f, 155.1f, 473.5f, 4.0f },
    { "pair", 12, 272, 572, 324.86f, 136.0f, 498.9f, 0.0f, 30.0f, 1.5f, 125.3f, 466.4f, 4.0f },
    { "condenser", 12, 218, 572, 314.22f, 109.0f, 511.13f, 0.0f, 30.0f, 1.5f, 149.8f, 479.7f, 4.0f },
    { "tube", 12, 208, 572, 327.88f, 104.0f, 512.56f, 0.0f, 30.0f, 1.5f, 135.5f, 479.8f, 4.0f },
    { "dynamic", 12, 204, 572, 329.87f, 102.0f, 513.69f, 0.0f, 30.0f, 1.5f, 134.3f, 480.7f, 4.0f },
    { "broadcast", 12, 184, 572, 330.61f, 92.0f, 518.01f, 0.0f, 30.0f, 1.5f, 137.8f, 484.9f, 4.0f },
    { "ribbon", 12, 158, 572, 323.23f, 79.0f, 524.28f, 0.0f, 30.0f, 1.5f, 152.6f, 491.9f, 4.0f },
    { "omni", 12, 274, 572, 315.07f, 137.0f, 498.84f, 0.0f, 30.0f, 1.5f, 136.5f, 467.3f, 4.0f },
};
} // namespace sala
