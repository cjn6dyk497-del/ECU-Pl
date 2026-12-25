#pragma once

// A sala em perspectiva: frentes de onda, raios das primeiras reflexões e brilho da cauda.
// Tudo sai de computeReflections(), a mesma conta que alimenta o som.
// Arrastar: alto-falante, ouvinte, paredes ou etiquetas de medida. Fora disso, gira a câmera.

#include <juce_audio_processors/juce_audio_processors.h>

#include "../../common/ui/Skin.h"
#include "RoomEngine.h"
#include "SalaDef.h"

namespace sala
{
// O que os desenhos precisam; recalculado só quando um parâmetro muda.
struct Scene
{
    Params p;
    std::vector<Reflection> reflections;
    std::array<double, numBands> rt60 {};

    void update (const Params& params)
    {
        p = params;
        reflections = computeReflections (p, 3);
        rt60 = computeRt60 (p);
    }

    double midRt60() const { return 0.5 * (rt60[2] + rt60[3]); }
    double volume() const { return static_cast<double> (p.width) * p.length * p.height; }
    // Atraso da reflexão em relação ao som direto, em segundos.
    double gapOf (const Reflection& r) const { return reflections.empty() ? 0.0 : juce::jmax (0.0, r.delay - reflections.front().delay); }
    double firstReflection() const { return reflections.size() < 2 ? 0.0 : gapOf (reflections[1]); }
};

inline juce::Colour materialColour (int m)
{
    static const juce::uint32 colours[numMaterials] { 0xff8d9092, 0xffa8553f, 0xffb27a42, 0xff86c4d6, 0xffd3dcd8,
                                                      0xffcbbca3, 0xff80506a, 0xff9c2f3c, 0xff4b525c };
    return juce::Colour (colours[juce::jlimit (0, static_cast<int> (numMaterials) - 1, m)]);
}

struct Vec3
{
    double x = 0, y = 0, z = 0;
    Vec3 operator+ (Vec3 o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec3 operator- (Vec3 o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec3 operator* (double k) const { return { x * k, y * k, z * k }; }
    double dot (Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
    double length() const { return std::sqrt (dot (*this)); }
};

//==============================================================================
class RoomView final : public juce::Component
{
public:
    explicit RoomView (juce::AudioProcessorValueTreeState& state)
    {
        static const char* ids[] { "width", "length", "height", "sourcex", "sourcey", "listenerx", "listenery" };
        for (std::size_t i = 0; i < attachments.size(); ++i)
            attachments[i] = std::make_unique<juce::ParameterAttachment> (*state.getParameter (ids[i]), [] (float) {});
        setOpaque (true);
        setTitle ("Room");
    }

    void setSkin (int s)
    {
        skinIndex = s;
        invalidate();
    }

    void setScene (const Scene& s)
    {
        const bool sameRoom = juce::exactlyEqual (s.p.width, scene.p.width) && juce::exactlyEqual (s.p.length, scene.p.length)
                           && juce::exactlyEqual (s.p.height, scene.p.height) && s.p.walls == scene.p.walls
                           && s.p.floor == scene.p.floor && s.p.ceiling == scene.p.ceiling;
        scene = s;
        if (! sameRoom)
        {
            updateCamera();
            invalidate();
        }
        repaint();
    }

    void setBypassed (bool b)
    {
        if (b != bypassed)
        {
            bypassed = b;
            repaint();
        }
    }

    // Dispara uma frente de onda; level em 0..1.
    void ping (float level = 1.0f)
    {
        if (pulses.size() >= maxPulses)
            pulses.erase (pulses.begin());
        pulses.push_back ({ 0.0, juce::jlimit (0.25f, 1.0f, level) });
        repaint();
    }

    // Avança a animação; tailLevel é o RMS da cauda no motor. Só redesenha se algo se move.
    void tick (double seconds, float tailLevel)
    {
        bool moving = false;
        for (auto& pulse : pulses)
        {
            // Cada chegada ao ouvinte acende a cabeça e, aos poucos, a cauda.
            const double before = radiusOf (pulse);
            pulse.age += seconds;
            const double after = radiusOf (pulse);
            for (const auto& r : scene.reflections)
            {
                const double d = pathLength (r);
                if (d > before && d <= after)
                {
                    const auto hit = static_cast<float> (strength (r)) * pulse.level;
                    headFlash = juce::jmin (1.0f, headFlash + hit * (r.order == 0 ? 0.9f : 0.35f));
                    pingTail = juce::jmin (0.7f, pingTail + hit * 0.05f);
                }
            }
            moving = true;
        }
        pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [this] (const Pulse& q) { return radiusOf (q) > endRadius(); }), pulses.end());

        const auto dt = static_cast<float> (seconds);
        headFlash *= std::exp (-dt * 5.0f);
        pingTail *= std::exp (-dt / static_cast<float> (juce::jlimit (0.3, 3.0, scene.midRt60() * 0.6)));
        const float db = juce::Decibels::gainToDecibels (tailLevel, -100.0f);
        const float target = juce::jmax (pingTail, juce::jlimit (0.0f, 1.0f, (db + 62.0f) / 50.0f));
        glow += (target - glow) * (1.0f - std::exp (-dt * (target > glow ? 14.0f : 5.0f)));
        moteTime += seconds;
        if (glow > 0.004f || headFlash > 0.01f)
            moving = true;
        else
            glow = 0.0f;

        // Troca suave entre 3D e planta, e reenquadramento depois de arrastar.
        if (std::abs (pitchTarget - pitch) > 1.0e-6 || std::abs (yawTarget - yaw) > 1.0e-6)
        {
            const double k = 1.0 - std::exp (-seconds * 9.0);
            pitch += (pitchTarget - pitch) * k;
            yaw += (yawTarget - yaw) * k;
            if (std::abs (pitchTarget - pitch) <= 0.004 && std::abs (yawTarget - yaw) <= 0.004)
            {
                pitch = pitchTarget;
                yaw = yawTarget;
            }
            updateCamera();
            invalidate();
            moving = true;
        }
        if (settle < 1.0)
        {
            settle = juce::jmin (1.0, settle + seconds * 4.0);
            updateCamera();
            invalidate();
            moving = true;
        }
        if (moving || wasMoving)
            repaint();
        wasMoving = moving;
    }

    bool isAnimating() const { return wasMoving; }

    void setPlan (bool plan)
    {
        pitchTarget = plan ? planPitch : defaultPitch;
        yawTarget = plan ? 0.0 : defaultYaw;
    }
    bool isPlan() const { return pitchTarget > 1.3; }

    // Vezes mais lento que o real, para a onda levar cerca de 1,5 s para cruzar a sala.
    int slowMotion() const
    {
        const double wanted = 1.5 * speedOfSound / juce::jmax (1.0, diagonal());
        int best = 10;
        for (int f : { 5, 10, 20, 50, 100, 200 })
            if (std::abs (std::log (f / wanted)) < std::abs (std::log (best / wanted)))
                best = f;
        return best;
    }

    // Tempo real (segundos desde o som direto no ouvinte) de cada pulso, com a força restante.
    std::vector<std::pair<double, float>> playheads() const
    {
        std::vector<std::pair<double, float>> out;
        if (scene.reflections.empty())
            return out;
        const double direct = pathLength (scene.reflections.front());
        for (const auto& q : pulses)
            if (radiusOf (q) >= direct)
                out.push_back ({ (radiusOf (q) - direct) / speedOfSound, fadeOf (q) });
        return out;
    }

    juce::Point<float> sourcePoint() const { return project (source()); }
    juce::Point<float> listenerPoint() const { return project (listener()); }
    // Um ponto livre da parede lateral, perto do teto e da frente da sala.
    juce::Point<float> wallPoint (bool right) const { return project ({ right ? scene.p.width : 0.0, scene.p.length * 0.15, scene.p.height * 0.75 }); }

    //==============================================================================
    void resized() override
    {
        updateCamera();
        invalidate();
    }

    void paint (juce::Graphics& g) override
    {
        const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! background.isValid() || std::abs (scale - backgroundScale) > 0.001f)
            renderBackground (scale);
        g.drawImage (background, getLocalBounds().toFloat());

        paintGlow (g);
        if (! bypassed)
            paintWaves (g);
        paintRays (g);

        // Do mais longe para o mais perto da câmera.
        const bool sourceFirst = depthOf (source()) > depthOf (listener());
        if (sourceFirst)
            paintSpeaker (g);
        paintHead (g);
        if (! sourceFirst)
            paintSpeaker (g);
        paintLabels (g);

        if (bypassed)
        {
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillAll();
        }
    }

    //==============================================================================
    void mouseMove (const juce::MouseEvent& e) override { setHover (hitTarget (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (Target::none); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = e.mods.isRightButtonDown() ? Target::none : hitTarget (e.position);
        setHover (dragging);
        lastMouse = e.position;
        dragStart = scene.p;
        dragMetres = 0.0;
        yawAtDown = yaw;
        pitchAtDown = pitch;
        if (dragging == Target::source || dragging == Target::listener)
        {
            grabOffset = (dragging == Target::source ? sourcePoint() : listenerPoint()) - e.position;
            const std::size_t first = dragging == Target::source ? 3 : 5;
            attachments[first]->beginGesture();
            attachments[first + 1]->beginGesture();
        }
        else if (dimensionOf (dragging) >= 0)
        {
            attachments[static_cast<std::size_t> (dimensionOf (dragging))]->beginGesture();
        }
        else
        {
            orbiting = true;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto& p = scene.p;
        if (dragging == Target::source || dragging == Target::listener)
        {
            const bool src = dragging == Target::source;
            const auto w = unproject (e.position + grabOffset, src ? source().z : listener().z);
            const std::size_t first = src ? 3 : 5;
            attachments[first]->setValueAsPartOfGesture (static_cast<float> (juce::jlimit (0.2, p.width - 0.2, w.x) / p.width));
            attachments[first + 1]->setValueAsPartOfGesture (static_cast<float> (juce::jlimit (0.2, p.length - 0.2, w.y) / p.length));
            return;
        }
        const int dim = dimensionOf (dragging);
        if (dim >= 0)
        {
            // Metros por pixel no eixo da parede. A sala cresce para os dois lados, daí o 2.
            const auto [anchor, axis] = handleAxis (dragging);
            const auto v = project (anchor + axis * 0.5) - project (anchor - axis * 0.5);
            const double len2 = juce::jmax (16.0, static_cast<double> (v.x * v.x + v.y * v.y));
            const auto d = e.position - lastMouse;
            lastMouse = e.position;
            dragMetres += 2.0 * (d.x * v.x + d.y * v.y) / len2;
            const double start = dim == 0 ? dragStart.width : (dim == 1 ? dragStart.length : dragStart.height);
            const double top = dim == 0 ? 40.0 : (dim == 1 ? 60.0 : 20.0);
            attachments[static_cast<std::size_t> (dim)]->setValueAsPartOfGesture (static_cast<float> (juce::jlimit (2.0, top, start + dragMetres)));
            return;
        }
        if (orbiting)
        {
            yaw = yawTarget = juce::jlimit (-1.1, 1.1, yawAtDown - e.getDistanceFromDragStartX() * 0.006);
            pitch = pitchTarget = juce::jlimit (0.18, planPitch, pitchAtDown + e.getDistanceFromDragStartY() * 0.006);
            updateCamera();
            invalidate();
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragging == Target::source || dragging == Target::listener)
        {
            const std::size_t first = dragging == Target::source ? 3 : 5;
            attachments[first]->endGesture();
            attachments[first + 1]->endGesture();
        }
        else if (dimensionOf (dragging) >= 0)
        {
            attachments[static_cast<std::size_t> (dimensionOf (dragging))]->endGesture();
            settleFrom = view;
            settle = 0.0;
        }
        dragging = Target::none;
        orbiting = false;
        setHover (hitTarget (e.position));
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto t = hitTarget (e.position);
        if (t == Target::none)
            setPlan (isPlan());
        else if (t == Target::source || t == Target::listener)
        {
            const std::size_t first = t == Target::source ? 3 : 5;
            attachments[first]->setValueAsCompleteGesture (0.5f);
            attachments[first + 1]->setValueAsCompleteGesture (t == Target::source ? 0.25f : 0.7f);
        }
    }

private:
    enum class Target { none, source, listener, left, right, front, widthTag, lengthTag, heightTag };
    static constexpr double defaultPitch = 0.50, defaultYaw = 0.80, planPitch = 1.5;
    static constexpr std::size_t maxPulses = 4;

    struct Pulse
    {
        double age;
        float level;
    };

    // Uma superfície da sala: origem e dois eixos em metros.
    struct Face
    {
        Vec3 origin, u, v, inward;
        double lenU, lenV;
        int material;
        Target target;
        Vec3 at (double a, double b) const { return origin + u * a + v * b; }
    };

    struct View
    {
        double scale = 40, cx = 0, cy = 0;
    };

    //==============================================================================
    // Câmera
    double diagonal() const { return Vec3 { scene.p.width, scene.p.length, scene.p.height }.length(); }
    double cameraDistance() const { return 1.7 * diagonal(); }

    Vec3 toCamera (Vec3 w) const
    {
        const double qx = w.x - scene.p.width * 0.5, qy = w.y - scene.p.length * 0.5, qz = w.z - scene.p.height * 0.5;
        const double x = qx * std::cos (yaw) + qy * std::sin (yaw), y = -qx * std::sin (yaw) + qy * std::cos (yaw);
        return { x, -y * std::sin (pitch) + qz * std::cos (pitch),
                 -y * std::cos (pitch) - qz * std::sin (pitch) + cameraDistance() };
    }

    double depthOf (Vec3 w) const { return toCamera (w).z; }
    double pixelsPerMetre (Vec3 w) const { return view.scale * cameraDistance() / juce::jmax (0.1, depthOf (w)); }

    juce::Point<float> project (Vec3 w) const
    {
        const auto c = toCamera (w);
        const double k = view.scale * cameraDistance() / juce::jmax (0.1, c.z);
        return { static_cast<float> (view.cx + k * c.x), static_cast<float> (view.cy - k * c.y) };
    }

    // Ponto do plano horizontal de altura z que cai sob o pixel.
    Vec3 unproject (juce::Point<float> s, double z) const
    {
        const double D = cameraDistance(), sn = std::sin (pitch), cs = std::cos (pitch);
        const double a = (s.x - view.cx) / (view.scale * D), b = (view.cy - s.y) / (view.scale * D);
        const double qz = z - scene.p.height * 0.5;
        const double den = juce::jmin (-1.0e-3, b * cs - sn); // nunca acima do horizonte
        const double y = (b * D - b * qz * sn - qz * cs) / den;
        const double x = a * (-y * cs - qz * sn + D);
        return { x * std::cos (yaw) - y * std::sin (yaw) + scene.p.width * 0.5,
                 x * std::sin (yaw) + y * std::cos (yaw) + scene.p.length * 0.5, z };
    }

    Vec3 cameraPosition() const
    {
        const double D = cameraDistance(), y = D * std::cos (pitch);
        return { -y * std::sin (yaw) + scene.p.width * 0.5, y * std::cos (yaw) + scene.p.length * 0.5,
                 D * std::sin (pitch) + scene.p.height * 0.5 };
    }

    juce::Rectangle<double> viewport() const
    {
        return getLocalBounds().toDouble().withTrimmedLeft (150).withTrimmedRight (110).withTrimmedTop (40).withTrimmedBottom (58);
    }

    void updateCamera()
    {
        if (getWidth() < 10)
            return;
        const auto previous = view;
        const auto& p = scene.p;
        double x0 = 1.0e9, x1 = -1.0e9, y0 = 1.0e9, y1 = -1.0e9;
        for (int i = 0; i < 8; ++i)
        {
            const auto c = toCamera ({ (i & 1) != 0 ? p.width : 0.0, (i & 2) != 0 ? p.length : 0.0, (i & 4) != 0 ? p.height : 0.0 });
            const double k = cameraDistance() / juce::jmax (0.1, c.z);
            x0 = juce::jmin (x0, k * c.x);
            x1 = juce::jmax (x1, k * c.x);
            y0 = juce::jmin (y0, -k * c.y);
            y1 = juce::jmax (y1, -k * c.y);
        }
        const auto area = viewport();
        const double fit = juce::jmin (area.getWidth() / (x1 - x0), area.getHeight() / (y1 - y0));
        View wanted { fit, area.getCentreX() - fit * 0.5 * (x0 + x1), area.getCentreY() - fit * 0.5 * (y0 + y1) };

        if (dimensionOf (dragging) >= 0)
        {
            // Durante o arraste a escala fica parada para a parede seguir o mouse, até faltar espaço.
            const auto limit = getLocalBounds().toDouble().reduced (16.0);
            if (previous.cx + previous.scale * x0 > limit.getX() && previous.cx + previous.scale * x1 < limit.getRight()
                && previous.cy + previous.scale * y0 > limit.getY() && previous.cy + previous.scale * y1 < limit.getBottom())
                wanted = previous;
        }
        else if (settle < 1.0)
        {
            const double t = settle * settle * (3.0 - 2.0 * settle);
            wanted = { settleFrom.scale * std::pow (wanted.scale / settleFrom.scale, t), settleFrom.cx + (wanted.cx - settleFrom.cx) * t,
                       settleFrom.cy + (wanted.cy - settleFrom.cy) * t };
        }
        view = wanted;
    }

    //==============================================================================
    // Geometria do som
    Vec3 source() const
    {
        const auto q = sourcePosition (scene.p);
        return { q.x, q.y, q.z };
    }
    Vec3 listener() const
    {
        const auto q = listenerPosition (scene.p);
        return { q.x, q.y, q.z };
    }
    static Vec3 positionOf (const Reflection& r) { return { r.x, r.y, r.z }; }
    double pathLength (const Reflection& r) const { return (positionOf (r) - listener()).length(); }

    // Força da frente de onda depois das batidas, sem a perda por distância: 1 = parede perfeita.
    double strength (const Reflection& r) const
    {
        const auto& d = scene.reflections.front();
        return juce::jlimit (0.0, 1.0, r.gain * juce::jmax (0.3, pathLength (r)) / juce::jmax (1.0e-9, d.gain * juce::jmax (0.3, pathLength (d))));
    }

    double radiusOf (const Pulse& q) const { return q.age / slowMotion() * speedOfSound; }
    double endRadius() const { return 2.4 * diagonal(); }
    float fadeOf (const Pulse& q) const
    {
        const double t = radiusOf (q) / endRadius();
        return q.level * static_cast<float> (juce::jlimit (0.0, 1.0, 1.35 * std::exp (-1.6 * t) * (1.0 - t * t * t)));
    }

    static double fold (double v, double size)
    {
        double m = std::fmod (v, 2.0 * size);
        if (m < 0.0)
            m += 2.0 * size;
        return m > size ? 2.0 * size - m : m;
    }
    Vec3 foldIntoRoom (Vec3 w) const { return { fold (w.x, scene.p.width), fold (w.y, scene.p.length), fold (w.z, scene.p.height) }; }

    // Caminho da reflexão: a reta da fonte-imagem até o ouvinte, dobrada para dentro da sala.
    std::vector<Vec3> rayPoints (const Reflection& r, double fraction = 1.0) const
    {
        const auto a = positionOf (r), b = listener();
        std::vector<double> cuts { 0.0, fraction };
        const auto addCuts = [&] (double from, double to, double size) {
            if (std::abs (to - from) < 1.0e-9)
                return;
            const int lo = static_cast<int> (std::floor (juce::jmin (from, to) / size)), hi = static_cast<int> (std::ceil (juce::jmax (from, to) / size));
            for (int k = lo; k <= hi; ++k)
            {
                const double t = (k * size - from) / (to - from);
                if (t > 1.0e-6 && t < fraction)
                    cuts.push_back (t);
            }
        };
        addCuts (a.x, b.x, scene.p.width);
        addCuts (a.y, b.y, scene.p.length);
        addCuts (a.z, b.z, scene.p.height);
        std::sort (cuts.begin(), cuts.end());
        std::vector<Vec3> points;
        for (double t : cuts)
            points.push_back (foldIntoRoom (a + (b - a) * t));
        return points;
    }

    std::vector<Face> faces() const
    {
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        const int m = scene.p.walls;
        return { { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, W, L, scene.p.floor, Target::none },
                 { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, W, H, m, Target::front },
                 { { 0, L, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 }, W, H, m, Target::none },
                 { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, L, H, m, Target::left },
                 { { W, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, L, H, m, Target::right } };
    }

    // Só as superfícies cujo lado de dentro está voltado para a câmera.
    std::vector<Face> visibleFaces() const
    {
        const auto eye = cameraPosition();
        std::vector<Face> out;
        for (const auto& f : faces())
            if ((eye - f.origin).dot (f.inward) > 0.02 * diagonal())
                out.push_back (f);
        return out;
    }

    juce::Path quad (const Face& f, double u0, double v0, double u1, double v1) const
    {
        juce::Path p;
        p.startNewSubPath (project (f.at (u0, v0)));
        p.lineTo (project (f.at (u1, v0)));
        p.lineTo (project (f.at (u1, v1)));
        p.lineTo (project (f.at (u0, v1)));
        p.closeSubPath();
        return p;
    }
    juce::Path outline (const Face& f) const { return quad (f, 0.0, 0.0, f.lenU, f.lenV); }

    //==============================================================================
    // Fundo parado: superfícies com a textura de cada material. Guardado em imagem.
    void invalidate() { background = {}; }

    void renderBackground (float scale)
    {
        backgroundScale = scale;
        background = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt (static_cast<float> (getWidth()) * scale)),
                                  juce::jmax (1, juce::roundToInt (static_cast<float> (getHeight()) * scale)), true);
        juce::Graphics g (background);
        g.addTransform (juce::AffineTransform::scale (scale));

        const auto b = getLocalBounds().toFloat();
        const auto base = skinIndex == skin::estudio ? juce::Colour (0xff16191c) : (skinIndex == skin::tweed ? juce::Colour (0xff1c1210) : juce::Colour (0xff171310));
        g.setGradientFill (juce::ColourGradient (base.brighter (0.16f), b.getCentreX(), b.getCentreY(), base.darker (0.55f), b.getX(), b.getY(), true));
        g.fillAll();

        for (const auto& f : visibleFaces())
            paintSurface (g, f);

        // Teto recortado: só a moldura, na cor do material.
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        const Face ceiling { { 0, 0, H }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, W, L, scene.p.ceiling, Target::none };
        const auto tint = materialColour (scene.p.ceiling);
        const double rim = juce::jmin (W, L) * 0.045;
        juce::Path frame = outline (ceiling);
        frame.addPath (quad (ceiling, rim, rim, W - rim, L - rim));
        frame.setUsingNonZeroWinding (false);
        g.setColour (tint.withMultipliedBrightness (0.8f).withAlpha (0.42f));
        g.fillPath (frame);
        g.setColour (tint.withAlpha (0.75f));
        g.strokePath (outline (ceiling), juce::PathStrokeType (1.3f));

        // Arestas.
        g.setColour (juce::Colours::white.withAlpha (0.26f));
        for (double x : { 0.0, W })
            for (double y : { 0.0, L })
                g.drawLine ({ project ({ x, y, 0 }), project ({ x, y, H }) }, 1.1f);
        g.strokePath (quad (faces().front(), 0, 0, W, L), juce::PathStrokeType (1.2f));
    }

    void paintSurface (juce::Graphics& g, const Face& f) const
    {
        juce::Graphics::ScopedSaveState saved (g);
        const auto shape = outline (f);
        const bool isFloor = f.inward.z > 0.5;
        const float light = isFloor ? 0.76f : (std::abs (f.inward.y) > 0.5 ? 0.66f : 0.52f);
        const auto body = materialColour (f.material).withMultipliedBrightness (light);
        const auto p0 = project (f.at (f.lenU * 0.5, isFloor ? 0.0 : f.lenV)), p1 = project (f.at (f.lenU * 0.5, isFloor ? f.lenV : 0.0));
        g.setGradientFill (juce::ColourGradient (body.withMultipliedBrightness (0.75f), p0, body.withMultipliedBrightness (1.12f), p1, false));
        g.fillPath (shape);
        g.reduceClipRegion (shape);
        paintTexture (g, f, body, isFloor);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.28f), p0, juce::Colours::transparentBlack, p0 + (p1 - p0) * 0.6f, false));
        g.fillPath (shape);
    }

    void paintTexture (juce::Graphics& g, const Face& f, juce::Colour body, bool isFloor) const
    {
        juce::Random rnd (static_cast<int> (f.inward.x * 3 + f.inward.y * 5 + f.inward.z * 7) + f.material * 31);
        const auto light = [] (float a) { return juce::Colours::white.withAlpha (a); };
        const auto dark = [] (float a) { return juce::Colours::black.withAlpha (a); };
        const auto line = [&] (double u0, double v0, double u1, double v1, float w) { g.drawLine ({ project (f.at (u0, v0)), project (f.at (u1, v1)) }, w); };
        // Tamanho da peça: o real ou, em salas grandes, o que ainda se enxerga.
        const auto piece = [&] (double real, double perSide) { return juce::jmax (real, juce::jmax (f.lenU, f.lenV) / perSide); };

        switch (f.material)
        {
            case concrete:
            {
                const double s = piece (1.8, 9.0);
                for (int i = 0; i < 260; ++i)
                {
                    const auto c = project (f.at (rnd.nextDouble() * f.lenU, rnd.nextDouble() * f.lenV));
                    const float r = 1.0f + rnd.nextFloat() * 7.0f;
                    g.setColour (rnd.nextBool() ? light (0.035f) : dark (0.05f));
                    g.fillEllipse (c.x - r, c.y - r * 0.5f, 2 * r, r);
                }
                g.setColour (dark (0.35f));
                for (double u = s; u < f.lenU; u += s)
                    line (u, 0, u, f.lenV, 1.2f);
                for (double v = s; v < f.lenV; v += s)
                    line (0, v, f.lenU, v, 1.2f);
                break;
            }
            case brick:
            {
                const double h = juce::jmax (0.16, f.lenV / (isFloor ? 40.0 : 16.0), f.lenU / 70.0), w = h * 2.6;
                int row = 0;
                for (double v = 0; v < f.lenV; v += h, ++row)
                {
                    const double top = juce::jmin (f.lenV, v + h);
                    for (double u = row % 2 == 0 ? 0.0 : -w * 0.5; u < f.lenU; u += w)
                    {
                        const float r = rnd.nextFloat();
                        g.setColour (r < 0.4f ? dark (0.05f + 0.16f * rnd.nextFloat()) : body.brighter (0.4f).withAlpha (0.22f * rnd.nextFloat()));
                        g.fillPath (quad (f, juce::jmax (0.0, u), v, juce::jmin (f.lenU, u + w), top));
                        g.setColour (juce::Colour (0xffd9cbb8).withAlpha (0.17f));
                        if (u > 0)
                            line (u, v, u, top, 0.9f);
                    }
                    g.setColour (juce::Colour (0xffd9cbb8).withAlpha (0.2f));
                    line (0, v, f.lenU, v, 0.9f);
                }
                break;
            }
            case wood:
            {
                // Tábuas: no piso ao longo do comprimento, nas paredes de pé.
                const double w = piece (0.22, isFloor ? 34.0 : 40.0);
                for (double u = 0; u < f.lenU; u += w)
                {
                    const double end = juce::jmin (f.lenU, u + w);
                    g.setColour (rnd.nextBool() ? light (0.02f + 0.07f * rnd.nextFloat()) : dark (0.03f + 0.14f * rnd.nextFloat()));
                    g.fillPath (quad (f, u, 0, end, f.lenV));
                    g.setColour (dark (0.12f));
                    line (u + w * 0.35, 0, u + w * (0.3 + 0.1 * rnd.nextDouble()), f.lenV, 0.6f);
                    g.setColour (dark (0.42f));
                    line (u, 0, u, f.lenV, 1.0f);
                    if (isFloor)
                        for (double v = rnd.nextDouble() * w * 14; v < f.lenV; v += w * 14)
                            line (u, v, end, v, 1.0f);
                }
                break;
            }
            case glass:
            {
                const double s = piece (1.5, 10.0), k = juce::jmin (s, f.lenV) * 0.5;
                g.setColour (light (0.07f));
                for (double u = 0; u < f.lenU; u += s)
                {
                    juce::Path shine;
                    shine.startNewSubPath (project (f.at (u + s * 0.15, 0)));
                    shine.lineTo (project (f.at (u + s * 0.4, 0)));
                    shine.lineTo (project (f.at (u + s * 0.4 + k, f.lenV)));
                    shine.lineTo (project (f.at (u + s * 0.15 + k, f.lenV)));
                    shine.closeSubPath();
                    g.fillPath (shine);
                }
                g.setColour (juce::Colour (0xffd9f3fa).withAlpha (0.45f));
                for (double u = s; u < f.lenU; u += s)
                    line (u, 0, u, f.lenV, 1.6f);
                for (double v = s * 1.4; v < f.lenV; v += s * 1.4)
                    line (0, v, f.lenU, v, 1.6f);
                break;
            }
            case tile:
            {
                const double s = piece (0.4, 22.0);
                int row = 0;
                for (double v = 0; v < f.lenV; v += s, ++row)
                {
                    int col = 0;
                    for (double u = 0; u < f.lenU; u += s, ++col)
                    {
                        g.setColour (isFloor && (row + col) % 2 == 0 ? dark (0.34f) : light (0.10f * rnd.nextFloat()));
                        g.fillPath (quad (f, u, v, juce::jmin (f.lenU, u + s), juce::jmin (f.lenV, v + s)));
                    }
                }
                g.setColour (dark (0.32f));
                for (double u = s; u < f.lenU; u += s)
                    line (u, 0, u, f.lenV, 1.0f);
                for (double v = s; v < f.lenV; v += s)
                    line (0, v, f.lenU, v, 1.0f);
                break;
            }
            case plaster:
            {
                for (int i = 0; i < 180; ++i)
                {
                    const auto c = project (f.at (rnd.nextDouble() * f.lenU, rnd.nextDouble() * f.lenV));
                    const float r = 6.0f + rnd.nextFloat() * 22.0f;
                    g.setColour (rnd.nextBool() ? light (0.014f) : dark (0.018f));
                    g.fillEllipse (c.x - r, c.y - r * 0.4f, 2 * r, r * 0.8f);
                }
                if (! isFloor) // rodapé
                {
                    const double s = juce::jmax (0.12, f.lenV * 0.035);
                    g.setColour (light (0.12f));
                    g.fillPath (quad (f, 0, 0, f.lenU, s));
                    g.setColour (dark (0.3f));
                    line (0, s, f.lenU, s, 1.0f);
                }
                break;
            }
            case carpet:
            {
                for (int i = 0; i < 5200; ++i)
                {
                    const auto c = project (f.at (rnd.nextDouble() * f.lenU, rnd.nextDouble() * f.lenV));
                    g.setColour (rnd.nextBool() ? light (0.10f) : dark (0.20f));
                    g.fillRect (c.x, c.y, 1.4f, 1.4f);
                }
                if (isFloor)
                {
                    const double m = juce::jmin (f.lenU, f.lenV) * 0.07;
                    g.setColour (juce::Colour (0xffe6c98a).withAlpha (0.35f));
                    g.strokePath (quad (f, m, m, f.lenU - m, f.lenV - m), juce::PathStrokeType (1.6f));
                }
                break;
            }
            case curtain:
            {
                const double w = piece (0.4, 30.0);
                constexpr int steps = 6;
                for (double u = 0; u < f.lenU; u += w)
                {
                    const double wave = 0.75 + 0.5 * rnd.nextDouble();
                    for (int k = 0; k < steps; ++k)
                    {
                        const double a = std::sin (juce::MathConstants<double>::twoPi * (k + 0.5) / steps) * wave;
                        g.setColour (a > 0 ? light (static_cast<float> (0.13 * a)) : dark (static_cast<float> (-0.42 * a)));
                        g.fillPath (quad (f, juce::jmin (f.lenU, u + w * k / steps), 0, juce::jmin (f.lenU, u + w * (k + 1) / steps), f.lenV));
                    }
                }
                break;
            }
            default: // espuma em cunhas
            {
                const double s = piece (0.5, 18.0);
                int row = 0;
                for (double v = 0; v < f.lenV; v += s, ++row)
                {
                    int col = 0;
                    for (double u = 0; u < f.lenU; u += s, ++col)
                    {
                        const double u1 = juce::jmin (f.lenU, u + s), v1 = juce::jmin (f.lenV, v + s);
                        const bool upright = (row + col) % 2 == 0;
                        for (int k = 0; k < 4; ++k)
                        {
                            const double a = k / 4.0, b = (k + 1) / 4.0;
                            g.setColour (k % 2 == 0 ? light (0.13f) : dark (0.38f));
                            g.fillPath (upright ? quad (f, u + (u1 - u) * a, v, u + (u1 - u) * b, v1)
                                                : quad (f, u, v + (v1 - v) * a, u1, v + (v1 - v) * b));
                        }
                    }
                }
                break;
            }
        }
    }

    //==============================================================================
    // Som em movimento
    static juce::Colour waveColour (int order)
    {
        const auto warm = juce::Colour (0xffffe2a0), cool = juce::Colour (0xff7fd8ff);
        return order == 0 ? warm : warm.interpolatedWith (cool, juce::jmin (1.0f, 0.55f + 0.22f * static_cast<float> (order - 1)));
    }

    void paintGlow (juce::Graphics& g) const
    {
        if (glow <= 0.004f || bypassed)
            return;
        const auto colour = juce::Colour (0xff6fc8ff);
        const auto centre = project ({ scene.p.width * 0.5, scene.p.length * 0.5, 0.0 });
        const auto edge = project ({ 0.0, scene.p.length, 0.0 });
        for (const auto& f : visibleFaces())
        {
            const float a = glow * (f.inward.z > 0.5 ? 0.42f : 0.30f);
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (a), centre, colour.withAlpha (a * 0.35f), edge, true));
            g.fillPath (outline (f));
        }
        // Partículas do campo difuso: som vindo de toda parte.
        juce::Random rnd (5);
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height, step = 0.05 * diagonal();
        for (int i = 0; i < 130; ++i)
        {
            const double a = rnd.nextDouble() * juce::MathConstants<double>::twoPi, up = rnd.nextDouble() - 0.5;
            const double t = moteTime * step * (0.5 + rnd.nextDouble());
            Vec3 q;
            q.x = rnd.nextDouble() * W + t * std::cos (a);
            q.y = rnd.nextDouble() * L + t * std::sin (a);
            q.z = rnd.nextDouble() * H + t * up;
            const auto c = project (foldIntoRoom (q));
            const float r = 0.9f + 1.3f * rnd.nextFloat();
            g.setColour (juce::Colour (0xffd8f2ff).withAlpha (juce::jmin (0.85f, glow * (0.35f + 0.65f * rnd.nextFloat()))));
            g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        }
    }

    // Trecho do círculo (cu, cv, r) dentro do retângulo da superfície, com as pontas exatas.
    void addArc (juce::Path& path, const Face& f, double cu, double cv, double r) const
    {
        const double pi = juce::MathConstants<double>::pi;
        std::array<double, 9> cuts {};
        std::size_t n = 0;
        cuts[n++] = -pi;
        for (double edge : { 0.0, f.lenU })
        {
            const double c = (edge - cu) / r;
            if (std::abs (c) < 1.0)
            {
                cuts[n++] = std::acos (c);
                cuts[n++] = -std::acos (c);
            }
        }
        for (double edge : { 0.0, f.lenV })
        {
            const double s = (edge - cv) / r;
            if (std::abs (s) < 1.0)
            {
                const double a = std::asin (s);
                cuts[n++] = a;
                cuts[n++] = a >= 0.0 ? pi - a : -pi - a;
            }
        }
        std::sort (cuts.begin(), cuts.begin() + static_cast<std::ptrdiff_t> (n));
        for (std::size_t i = 0; i < n; ++i)
        {
            const double a0 = cuts[i], a1 = i + 1 < n ? cuts[i + 1] : pi;
            const double mid = 0.5 * (a0 + a1), u = cu + r * std::cos (mid), v = cv + r * std::sin (mid);
            if (a1 - a0 < 1.0e-5 || u < 0.0 || u > f.lenU || v < 0.0 || v > f.lenV)
                continue;
            const int steps = juce::jlimit (3, 72, static_cast<int> ((a1 - a0) * 12.0) + 3);
            for (int k = 0; k <= steps; ++k)
            {
                const double a = a0 + (a1 - a0) * k / steps;
                const auto pt = project (f.at (cu + r * std::cos (a), cv + r * std::sin (a)));
                if (k == 0)
                    path.startNewSubPath (pt);
                else
                    path.lineTo (pt);
            }
        }
    }

    void paintWaves (juce::Graphics& g) const
    {
        if (pulses.empty() || scene.reflections.empty())
            return;
        const auto visible = visibleFaces();
        for (const auto& pulse : pulses)
        {
            const double R = radiusOf (pulse);
            const float fade = fadeOf (pulse);
            for (const auto& r : scene.reflections)
            {
                if (r.order > 2)
                    continue;
                const float a = fade * static_cast<float> (std::pow (strength (r), 0.7)) * (r.order == 0 ? 1.0f : 0.8f);
                if (a < 0.02f)
                    continue;
                juce::Path path;
                for (const auto& f : visible)
                {
                    const auto d = positionOf (r) - f.origin;
                    const double height = d.dot (f.inward);
                    if (height < -1.0e-6 || height >= R)
                        continue; // a imagem do outro lado deixa o mesmo rastro nesta superfície
                    addArc (path, f, d.dot (f.u), d.dot (f.v), std::sqrt (R * R - height * height));
                }
                if (path.isEmpty())
                    continue;
                const auto colour = waveColour (r.order);
                const auto joint = juce::PathStrokeType::curved;
                g.setColour (colour.withAlpha (a * 0.16f));
                g.strokePath (path, juce::PathStrokeType (r.order == 0 ? 11.0f : 8.0f, joint));
                g.setColour (colour.withAlpha (juce::jmin (1.0f, a)));
                g.strokePath (path, juce::PathStrokeType (r.order == 0 ? 2.4f : 1.7f, joint));
            }
        }
    }

    void paintRays (juce::Graphics& g) const
    {
        if (scene.reflections.empty())
            return;
        const float dim = bypassed ? 0.4f : 1.0f;
        for (const auto& r : scene.reflections)
        {
            if (r.order > 1)
                continue;
            const auto level = static_cast<float> (strength (r));
            juce::Path path;
            const auto points = rayPoints (r);
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (i == 0)
                    path.startNewSubPath (project (points[i]));
                else
                    path.lineTo (project (points[i]));
            }
            const auto colour = waveColour (r.order);
            g.setColour (colour.withAlpha (dim * (r.order == 0 ? 0.75f : 0.08f + 0.5f * level)));
            if (r.order == 0)
            {
                g.strokePath (path, juce::PathStrokeType (1.8f));
            }
            else
            {
                juce::Path dashed;
                const float dashes[] { 5.0f, 4.0f };
                juce::PathStrokeType (1.2f).createDashedStroke (dashed, path, dashes, 2);
                g.fillPath (dashed);
                const auto c = project (points[points.size() / 2]); // onde bate
                g.setColour (colour.withAlpha (dim * (0.25f + 0.7f * level)));
                g.fillEllipse (c.x - 2.6f, c.y - 2.6f, 5.2f, 5.2f);
            }
            if (bypassed)
                continue;
            // O pedaço de som que vai chegar ao ouvido.
            for (const auto& q : pulses)
            {
                const double t = radiusOf (q) / juce::jmax (0.01, pathLength (r));
                if (t >= 1.0)
                    continue;
                const auto c = project (rayPoints (r, juce::jmax (1.0e-6, t)).back());
                const float a = juce::jlimit (0.0f, 1.0f, (0.35f + 0.65f * level) * q.level);
                g.setColour (colour.withAlpha (a * 0.3f));
                g.fillEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f);
                g.setColour (juce::Colours::white.withAlpha (a));
                g.fillEllipse (c.x - 2.8f, c.y - 2.8f, 5.6f, 5.6f);
            }
        }
    }

    //==============================================================================
    // Objetos
    void paintStand (juce::Graphics& g, Vec3 at, float radius) const
    {
        const auto floorPoint = project ({ at.x, at.y, 0 }), top = project (at);
        const float squash = static_cast<float> (juce::jmax (0.3, std::sin (pitch)));
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (floorPoint.x - radius, floorPoint.y - radius * squash, 2 * radius, 2 * radius * squash);
        g.setColour (juce::Colour (0xffb9b6ae).withAlpha (0.8f));
        g.drawLine ({ floorPoint, top }, 2.0f);
    }

    void paintSpeaker (juce::Graphics& g) const
    {
        const auto at = source(), ear = listener();
        const double ppm = pixelsPerMetre (at);
        const double size = juce::jlimit (46.0, 84.0, 0.9 * ppm) / ppm; // altura da caixa em metros
        paintStand (g, at, static_cast<float> (size * 0.4 * ppm));

        const double dx = ear.x - at.x, dy = ear.y - at.y, len = std::sqrt (dx * dx + dy * dy);
        const Vec3 forward = len < 0.05 ? Vec3 { 0, 1, 0 } : Vec3 { dx / len, dy / len, 0 };
        const Vec3 side { -forward.y, forward.x, 0 }, up { 0, 0, 1 };
        const double hw = size * 0.32, hd = size * 0.28, hh = size * 0.5;
        const auto corner = [&] (double s, double f, double u) { return at + side * (s * hw) + forward * (f * hd) + up * (u * hh); };
        const auto eye = cameraPosition();
        const auto body = juce::Colour (hover == Target::source ? 0xff5a5450 : 0xff3d3835);

        const auto drawFace = [&] (Vec3 n, Vec3 a, Vec3 b, Vec3 c, Vec3 d, float bright) {
            if ((eye - (a + c) * 0.5).dot (n) <= 0.0)
                return false;
            juce::Path p;
            p.startNewSubPath (project (a));
            p.lineTo (project (b));
            p.lineTo (project (c));
            p.lineTo (project (d));
            p.closeSubPath();
            g.setColour (body.withMultipliedBrightness (bright));
            g.fillPath (p);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.strokePath (p, juce::PathStrokeType (1.0f));
            return true;
        };
        drawFace (up, corner (-1, -1, 1), corner (1, -1, 1), corner (1, 1, 1), corner (-1, 1, 1), 1.7f);
        drawFace (side, corner (1, -1, -1), corner (1, 1, -1), corner (1, 1, 1), corner (1, -1, 1), 0.8f);
        drawFace (side * -1.0, corner (-1, -1, -1), corner (-1, 1, -1), corner (-1, 1, 1), corner (-1, -1, 1), 0.8f);
        drawFace (forward * -1.0, corner (-1, -1, -1), corner (1, -1, -1), corner (1, -1, 1), corner (-1, -1, 1), 0.9f);
        const bool front = drawFace (forward, corner (-1, 1, -1), corner (1, 1, -1), corner (1, 1, 1), corner (-1, 1, 1), 1.15f);

        float kick = 0.0f; // o cone acende quando o som sai
        for (const auto& q : pulses)
            kick = juce::jmax (kick, q.level * static_cast<float> (std::exp (-q.age * 4.0)));
        if (front)
        {
            const auto disc = [&] (double centre, double radius) {
                juce::Path p;
                for (int i = 0; i < 28; ++i)
                {
                    const double a = juce::MathConstants<double>::twoPi * i / 28.0;
                    const auto pt = project (at + forward * (hd * 1.01) + side * (std::cos (a) * radius * hw) + up * (centre * hh + std::sin (a) * radius * hw));
                    if (i == 0)
                        p.startNewSubPath (pt);
                    else
                        p.lineTo (pt);
                }
                p.closeSubPath();
                return p;
            };
            const std::pair<double, double> cones[] { { -0.32, 0.72 }, { 0.58, 0.34 } };
            for (const auto& cone : cones)
            {
                g.setColour (juce::Colour (0xff0e0d0c));
                g.fillPath (disc (cone.first, cone.second));
                g.setColour (juce::Colour (0xffd9b45c).interpolatedWith (juce::Colours::white, kick));
                g.strokePath (disc (cone.first, cone.second), juce::PathStrokeType (1.2f));
                g.fillPath (disc (cone.first, cone.second * 0.42));
            }
        }
        if (kick > 0.02f)
        {
            const auto c = project (at);
            const auto radius = static_cast<float> (size * ppm);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffe2a0).withAlpha (0.5f * kick), c, juce::Colour (0x00ffe2a0), c.translated (radius, 0), true));
            g.fillEllipse (c.x - radius, c.y - radius, 2 * radius, 2 * radius);
        }
    }

    void paintHead (juce::Graphics& g) const
    {
        const auto at = listener();
        const double ppm = pixelsPerMetre (at);
        const auto r = static_cast<float> (juce::jlimit (15.0, 26.0, 0.24 * ppm));
        paintStand (g, at, r * 1.2f);
        const auto c = project (at);
        const auto unit = [&] (Vec3 dir) { return project (at + dir * (r / ppm)) - c; };
        const auto right = unit ({ 1, 0, 0 }), nose = unit ({ 0, -1, 0 }), top = unit ({ 0, 0, 1 });

        if (headFlash > 0.01f && ! bypassed)
        {
            const float R = r * (2.2f + headFlash);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffe2a0).withAlpha (0.75f * headFlash), c, juce::Colour (0x00ffe2a0), c.translated (R, 0), true));
            g.fillEllipse (c.x - R, c.y - R, 2 * R, 2 * R);
        }

        const bool hot = hover == Target::listener;
        const auto skinTone = juce::Colour (0xffe8dccb), cups = juce::Colour (0xff2b2725);
        const auto blob = [&] (juce::Point<float> p, float s, juce::Colour col) {
            g.setColour (col);
            g.fillEllipse (p.x - s, p.y - s, 2 * s, 2 * s);
        };
        blob (c + nose * 1.02f, r * 0.24f, skinTone.darker (0.15f)); // o nariz aponta para a frente da sala
        g.setGradientFill (juce::ColourGradient (skinTone.brighter (hot ? 0.6f : 0.2f), c.translated (-r * 0.4f, -r * 0.5f), skinTone.darker (0.55f), c.translated (r * 0.7f, r * 0.9f), true));
        g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.0f);
        juce::Path band; // fones
        band.startNewSubPath (c - right * 0.98f);
        band.cubicTo (c - right * 0.9f + top * 1.25f, c + right * 0.9f + top * 1.25f, c + right * 0.98f);
        g.setColour (cups);
        g.strokePath (band, juce::PathStrokeType (r * 0.2f));
        for (float s : { -1.0f, 1.0f })
        {
            blob (c + right * (s * 0.98f), r * 0.4f, cups);
            blob (c + right * (s * 1.02f), r * 0.17f, juce::Colour (0xffd9b45c));
        }
    }

    //==============================================================================
    // Etiquetas de medida (também são alças)
    std::pair<Vec3, Vec3> handleAxis (Target t) const
    {
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        const double openSide = yaw >= 0.0 ? 0.0 : W; // lado sem parede à vista
        switch (t)
        {
            case Target::left: return { { 0, L * 0.5, H * 0.5 }, { -1, 0, 0 } };
            case Target::right: return { { W, L * 0.5, H * 0.5 }, { 1, 0, 0 } };
            case Target::front: return { { W * 0.5, 0, H * 0.5 }, { 0, -1, 0 } };
            case Target::widthTag: return { { W * 0.5, L, 0 }, { 1, 0, 0 } };
            case Target::lengthTag: return { { openSide, L * 0.5, 0 }, { 0, 1, 0 } };
            case Target::heightTag: return { { W - openSide, L, H * 0.5 }, { 0, 0, 1 } };
            case Target::none: case Target::source: case Target::listener: break;
        }
        return {};
    }

    static int dimensionOf (Target t)
    {
        switch (t)
        {
            case Target::left: case Target::right: case Target::widthTag: return 0;
            case Target::front: case Target::lengthTag: return 1;
            case Target::heightTag: return 2;
            case Target::none: case Target::source: case Target::listener: break;
        }
        return -1;
    }

    bool tagVisible (Target t) const { return t != Target::heightTag || pitch < 1.25; }

    juce::Rectangle<float> tagBounds (Target t) const
    {
        const auto anchor = handleAxis (t).first;
        const auto c = project (anchor);
        // Sempre do lado de fora da aresta.
        const float side = yaw >= 0.0 ? 1.0f : -1.0f, turn = static_cast<float> (juce::jlimit (-1.0, 1.0, yaw * 2.0));
        const auto offset = t == Target::widthTag ? juce::Point<float> (46.0f * turn, 20.0f)
                          : t == Target::lengthTag ? juce::Point<float> (-52.0f * side, 16.0f * std::abs (turn))
                                                   : juce::Point<float> (54.0f * side, 0.0f);
        const auto r = juce::Rectangle<float> (90.0f, 22.0f).withCentre (c + offset);
        return r.constrainedWithin (getLocalBounds().toFloat().reduced (8.0f));
    }

    void paintLabels (juce::Graphics& g) const
    {
        const auto& pal = skin::palette (skinIndex);
        // Parede sob o mouse ou sendo arrastada.
        if (hover == Target::left || hover == Target::right || hover == Target::front)
            for (const auto& f : visibleFaces())
                if (f.target == hover)
                {
                    g.setColour (pal.accent.withAlpha (0.13f));
                    g.fillPath (outline (f));
                    g.setColour (pal.accent.withAlpha (0.9f));
                    g.strokePath (outline (f), juce::PathStrokeType (1.6f));
                }

        const std::pair<Target, juce::String> tags[] {
            { Target::widthTag, "W " + juce::String (scene.p.width, 2) + " m" },
            { Target::lengthTag, "L " + juce::String (scene.p.length, 2) + " m" },
            { Target::heightTag, "H " + juce::String (scene.p.height, 2) + " m" } };
        for (const auto& [t, text] : tags)
        {
            if (! tagVisible (t))
                continue;
            const auto r = tagBounds (t);
            const bool hot = dimensionOf (hover) == dimensionOf (t);
            g.setColour (juce::Colours::black.withAlpha (0.72f));
            g.fillRoundedRectangle (r, 11.0f);
            g.setColour (pal.accent.withAlpha (hot ? 1.0f : 0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 11.0f, hot ? 1.6f : 1.0f);
            g.setColour (hot ? pal.accent : juce::Colour (0xfff2ebdf));
            g.setFont (skin::smallCaps (12.0f, 0.03f));
            g.drawText (text, r, juce::Justification::centred);
        }
    }

    //==============================================================================
    Target hitTarget (juce::Point<float> m) const
    {
        const float toSource = m.getDistanceFrom (sourcePoint()), toListener = m.getDistanceFrom (listenerPoint());
        if (toListener < 26.0f && toListener <= toSource)
            return Target::listener;
        if (toSource < 32.0f)
            return Target::source;
        for (auto t : { Target::widthTag, Target::lengthTag, Target::heightTag })
            if (tagVisible (t) && tagBounds (t).expanded (4.0f).contains (m))
                return t;
        for (const auto& f : visibleFaces())
            if (f.target != Target::none && outline (f).contains (m))
                return f.target;
        return Target::none;
    }

    void setHover (Target t)
    {
        if (t == hover)
            return;
        hover = t;
        const int dim = dimensionOf (t);
        setMouseCursor (t == Target::source || t == Target::listener ? juce::MouseCursor::DraggingHandCursor
                        : dim == 0 ? juce::MouseCursor::LeftRightResizeCursor
                        : dim > 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    Scene scene;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 7> attachments;
    int skinIndex = skin::oficina;
    bool bypassed = false;

    double yaw = defaultYaw, pitch = defaultPitch, yawTarget = defaultYaw, pitchTarget = defaultPitch;
    View view, settleFrom;
    double settle = 1.0;
    juce::Image background;
    float backgroundScale = 0.0f;

    std::vector<Pulse> pulses;
    float glow = 0.0f, pingTail = 0.0f, headFlash = 0.0f;
    double moteTime = 0.0;
    bool wasMoving = false;

    Target hover = Target::none, dragging = Target::none;
    bool orbiting = false;
    juce::Point<float> lastMouse, grabOffset;
    Params dragStart;
    double dragMetres = 0.0, yawAtDown = 0.0, pitchAtDown = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomView)
};
} // namespace sala
