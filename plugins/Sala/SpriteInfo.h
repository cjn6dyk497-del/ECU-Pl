#pragma once

// Gerado por tools/cenarios/objetos.py; não editar à mão.
// Cada atlas (assets/objetos/<key>.jpg) tem 3 linhas de luz (ambiente, esquerda, direita) e um quadro por coluna.
// A máscara (<key>-m.png) tem 1 linha: R = cobertura do objeto, G = sombra no chão.
// Câmera a 1,6 m de altura, olhar horizontal. Giro 0 = de frente (head: de costas); positivo = frente para a direita.
namespace sala
{
struct SpriteInfo
{
    const char* key;
    int frames, width, height;   // quadros e tamanho de cada um, em px
    float perMetre;              // px por metro no plano do centro do objeto
    float anchorX, anchorY;      // px, ponto do chão no centro do objeto
    float firstAngle, stepAngle; // graus
    float sourceHeight;          // m, de onde sai o som (head: altura dos ouvidos)
    float tubeTop, tubeBottom;   // px, trecho reto do tubo que pode ser esticado (0, 0 = não esticar)
    float distance;              // m, da câmera ao centro
};

inline constexpr SpriteInfo spriteInfos[] {
    { "speaker", 11, 374, 560, 380.5f, 187.0f, 494.04f, -75.0f, 15.0f, 1.1f, 189.6f, 463.6f, 4.0f },
    { "head", 11, 330, 560, 372.51f, 165.0f, 509.03f, -75.0f, 15.0f, 1.2f, 211.0f, 479.2f, 4.0f },
    { "voice", 7, 320, 560, 319.77f, 160.0f, 520.15f, -60.0f, 20.0f, 1.54f, 168.4f, 494.6f, 4.0f },
    { "guitar", 7, 558, 560, 375.75f, 279.0f, 455.85f, -60.0f, 20.0f, 0.75f, 0.0f, 0.0f, 4.0f },
    { "amp", 7, 510, 440, 366.75f, 255.0f, 340.72f, -60.0f, 20.0f, 0.45f, 0.0f, 0.0f, 4.0f },
    { "drums", 7, 852, 460, 223.8f, 426.0f, 315.12f, -60.0f, 20.0f, 0.75f, 0.0f, 0.0f, 6.0f },
    { "piano", 7, 702, 480, 187.5f, 351.0f, 378.21f, -60.0f, 20.0f, 0.95f, 0.0f, 0.0f, 6.0f },
    { "cello", 7, 622, 560, 323.59f, 311.0f, 456.61f, -60.0f, 20.0f, 0.6f, 0.0f, 0.0f, 4.0f },
};
} // namespace sala
