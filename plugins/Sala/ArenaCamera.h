#pragma once

// Câmera dentro do lugar: atrás do ouvinte e um pouco ao lado, olhando para a frente (y = 0).
// A mesma câmera serve à cena, às miniaturas e ao som desenhado sobre as superfícies.

#include "Arena.h"

namespace sala
{
class ArenaCamera
{
public:
    static constexpr double nearPlane = 0.25; // metros; nada mais perto que isso é projetado

    // yaw e pitch em radianos: desvio do olhar em relação à frente da sala.
    // hidden: pixels cobertos à direita (gaveta); a cena fica centrada no que sobra.
    void set (const Params& p, juce::Rectangle<float> screen, double yawAngle = 0.0, double pitchAngle = 0.0, double hidden = 0.0)
    {
        const double W = p.width, L = p.length, H = p.height;
        const auto ear = listenerPosition (p);
        // Perto o bastante para o ouvinte ter tamanho; em salas curtas a câmera passa da parede do fundo.
        const double back = juce::jlimit (1.7, 5.0, 0.3 * L + 0.7);
        const double shift = juce::jmin (1.3, 0.16 * W) * (ear.x <= W * 0.5 + 0.01 ? 1.0 : -1.0);
        const double tall = juce::jlimit (0.0, 1.0, (H - 3.0) / 12.0); // teto alto: olhar mais de baixo
        const double margin = juce::jmin (0.5, 0.15 * W); // sem encostar na parede
        eye = { juce::jlimit (margin, W - margin, ear.x + shift), ear.y + back, juce::jlimit (1.35, 2.25, H * 0.72) - 0.45 * tall };

        focal = 0.62 * screen.getWidth();
        cx = screen.getCentreX() - 0.5 * hidden;
        // Horizonte mais baixo para caber a altura. As verticais continuam retas.
        cy = screen.getY() + screen.getHeight() * (0.43 + 0.13 * tall);
        turn (yawAngle, pitchAngle);
    }

    // Câmera de um fundo fotográfico: fixa num ponto da sala (ver ArenaPhoto.h).
    void setPhoto (Vec3 eyeAt, double focalPixels, double centreX, double horizonY, double yawAngle, double pitchAngle)
    {
        eye = eyeAt;
        focal = focalPixels;
        cx = centreX;
        cy = horizonY;
        turn (yawAngle, pitchAngle);
    }

    // Direções dos pixels de uma linha, nos eixos da sala: valor no primeiro e quanto anda por pixel.
    struct Ray
    {
        float side, up, deep, sideStep, upStep, deepStep; // para a direita, para cima e para a frente (y = 0)
    };
    Ray rayRow (double x, double step, double y) const
    {
        const double a = (x - cx) / focal, da = step / focal, b = (cy - y) / focal;
        const double up = b * cosPitch + sinPitch, deep = cosPitch - b * sinPitch;
        const auto f = [] (double v) { return static_cast<float> (v); };
        return { f (a * cosYaw + deep * sinYaw), f (up), f (deep * cosYaw - a * sinYaw), f (da * cosYaw), 0.0f, f (-da * sinYaw) };
    }

    // x = direita, y = para cima, z = profundidade.
    Vec3 toCamera (Vec3 w) const
    {
        const auto d = w - eye;
        const double x = d.x * cosYaw + d.y * sinYaw, deep = d.x * sinYaw - d.y * cosYaw;
        return { x, d.z * cosPitch - deep * sinPitch, deep * cosPitch + d.z * sinPitch };
    }

    double depth (Vec3 w) const { return toCamera (w).z; }
    bool inFront (Vec3 w) const { return depth (w) > nearPlane; }
    double pixelsPerMetre (Vec3 w) const { return focal / juce::jmax (nearPlane, depth (w)); }

    juce::Point<float> project (Vec3 w) const { return fromCamera (toCamera (w)); }

    juce::Path polygon (const std::vector<Vec3>& corners) const
    {
        juce::Path path;
        const std::size_t n = corners.size();
        bool started = false;
        const auto add = [&] (Vec3 c) {
            if (started)
                path.lineTo (fromCamera (c));
            else
                path.startNewSubPath (fromCamera (c));
            started = true;
        };
        for (std::size_t i = 0; i < n; ++i)
        {
            const auto a = toCamera (corners[i]), b = toCamera (corners[(i + 1) % n]);
            const bool inA = a.z >= nearPlane, inB = b.z >= nearPlane;
            if (inA)
                add (a);
            if (inA != inB)
                add (a + (b - a) * ((nearPlane - a.z) / (b.z - a.z)));
        }
        if (started)
            path.closeSubPath();
        return path;
    }

    // Trecho da reta à frente da câmera; falso se não sobra nada.
    bool line (Vec3 from, Vec3 to, juce::Line<float>& out) const
    {
        auto a = toCamera (from), b = toCamera (to);
        if (a.z < nearPlane && b.z < nearPlane)
            return false;
        if (a.z < nearPlane)
            a = a + (b - a) * ((nearPlane - a.z) / (b.z - a.z));
        else if (b.z < nearPlane)
            b = b + (a - b) * ((nearPlane - b.z) / (a.z - b.z));
        out = { fromCamera (a), fromCamera (b) };
        return true;
    }

    // Ponto do plano horizontal de altura z que cai sob o pixel (nunca além do horizonte).
    Vec3 unproject (juce::Point<float> s, double z) const
    {
        const double a = (s.x - cx) / focal, b = (cy - s.y) / focal;
        // Direção do raio, de volta aos eixos da sala.
        const double up = b * cosPitch + sinPitch, deep = cosPitch - b * sinPitch;
        const double t = (z - eye.z) / juce::jmin (-0.004, up);
        return { eye.x + t * (a * cosYaw + deep * sinYaw), eye.y + t * (a * sinYaw - deep * cosYaw), z };
    }

    ArenaView view (const Params& p, juce::Rectangle<float> bounds, double time = 0.0, float tail = 0.0f, float hit = 0.0f) const
    {
        const auto camera = *this;
        ArenaView v;
        v.p = p;
        v.bounds = bounds;
        v.project = [camera] (Vec3 w) { return camera.project (w); };
        v.polygon = [camera] (const std::vector<Vec3>& c) { return camera.polygon (c); };
        v.pixelsPerMetre = [camera] (Vec3 w) { return static_cast<float> (camera.pixelsPerMetre (w)); };
        v.inFront = [camera] (Vec3 w) { return camera.inFront (w); };
        v.time = time;
        v.tail = tail;
        v.hit = hit;
        return v;
    }

    Vec3 eye;
    double focal = 800.0, yaw = 0.0, pitch = 0.0;

private:
    void turn (double yawAngle, double pitchAngle)
    {
        yaw = yawAngle;
        pitch = pitchAngle;
        cosYaw = std::cos (yaw);
        sinYaw = std::sin (yaw);
        cosPitch = std::cos (pitch);
        sinPitch = std::sin (pitch);
    }

    juce::Point<float> fromCamera (Vec3 c) const
    {
        const double k = focal / juce::jmax (nearPlane, c.z);
        return { static_cast<float> (cx + k * c.x), static_cast<float> (cy - k * c.y) };
    }

    double cx = 0.0, cy = 0.0, cosYaw = 1.0, sinYaw = 0.0, cosPitch = 1.0, sinPitch = 0.0;
};
} // namespace sala
