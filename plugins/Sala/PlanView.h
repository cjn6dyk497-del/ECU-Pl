#pragma once

// Planta da sala vista de cima, para posicionar com precisão. Mesma geometria e mesmos pulsos da cena.

#include "RoomScene.h"

namespace sala
{
class PlanView final : public juce::Component
{
public:
    PlanView (juce::AudioProcessorValueTreeState& state, const SoundMotion& m) : geometry (state), motion (m) { setTitle ("Plan"); }

    void setScene (const RoomScene& s, juce::Colour highlight)
    {
        scene = s;
        accent = highlight;
        if (dragging < resizeX)
            fit = fitFor (scene.p);
        repaint();
    }

    juce::Point<float> toScreen (double x, double y) const
    {
        const auto r = roomArea();
        return { r.getX() + static_cast<float> (x * fit), r.getY() + static_cast<float> (y * fit) };
    }

    void resized() override { fit = fitFor (scene.p); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xe60b0b0e));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (accent.withAlpha (0.5f));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.setFont (skin::smallCaps (10.5f, 0.2f));
        g.drawText ("PLAN", 11, 6, 80, 13, juce::Justification::centredLeft);
        g.drawText ("FRONT", getWidth() - 91, 6, 80, 13, juce::Justification::centredRight);

        const auto r = roomArea();
        const auto floorColour = materialColour (scene.p.floor), wall = materialColour (scene.p.walls);
        g.setColour (floorColour.withMultipliedBrightness (0.36f));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); // malha de metros
        const double step = fit > 26.0 ? 1.0 : (fit > 9.0 ? 2.0 : (fit > 4.5 ? 5.0 : 10.0));
        for (double x = step; x < scene.p.width; x += step)
            g.drawVerticalLine (juce::roundToInt (toScreen (x, 0).x), r.getY(), r.getBottom());
        for (double y = step; y < scene.p.length; y += step)
            g.drawHorizontalLine (juce::roundToInt (toScreen (0, y).y), r.getX(), r.getRight());

        // Ondas na altura do piso.
        for (const auto& pulse : motion.pulses)
        {
            const double R = SoundMotion::radiusOf (scene, pulse);
            for (const auto& q : scene.shown)
            {
                if (q.z < 0.0 || q.z >= R)
                    continue;
                const float a = scene.waveLevel (q, SoundMotion::fadeOf (scene, pulse), pulse.level);
                if (a < 0.04f)
                    continue;
                const double radius = std::sqrt (R * R - q.z * q.z);
                juce::Path path;
                arcsInside (q.x, q.y, radius, scene.p.width, scene.p.length, [&] (double a0, double a1) {
                    const int steps = juce::jlimit (3, 60, static_cast<int> ((a1 - a0) * 12.0) + 3);
                    for (int k = 0; k <= steps; ++k)
                    {
                        const double t = a0 + (a1 - a0) * k / steps;
                        const auto pt = toScreen (q.x + radius * std::cos (t), q.y + radius * std::sin (t));
                        if (k == 0)
                            path.startNewSubPath (pt);
                        else
                            path.lineTo (pt);
                    }
                });
                g.setColour (bounceColour (bouncesOf (q)).withAlpha (juce::jmin (1.0f, a)));
                g.strokePath (path, juce::PathStrokeType (q.order == 0 ? 1.8f : 1.1f));
            }
        }

        const auto s = scene.source();
        const auto ps = toScreen (s.x, s.y), first = micAt (0);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        const float dashes[] { 4.0f, 4.0f };
        for (int i = 0; i < maxMics; ++i)
            if (micOn (scene.p, i))
                g.drawDashedLine ({ ps, micAt (i) }, dashes, 2, 1.0f);
        g.setColour (wall.brighter (0.15f));
        g.drawRect (r.expanded (4.0f), 4.0f);
        if (hover >= resizeX || dragging >= resizeX)
        {
            const int h = dragging != nothing ? dragging : hover;
            g.setColour (accent);
            if (h == resizeX)
                g.fillRect (r.getRight(), r.getY() - 4.0f, 4.0f, r.getHeight() + 8.0f);
            else
                g.fillRect (r.getX() - 4.0f, r.getBottom(), r.getWidth() + 8.0f, 4.0f);
        }

        // Alças para puxar as paredes.
        for (const auto& grip : { juce::Rectangle<float> (5.0f, 24.0f).withCentre ({ r.getRight() + 2.0f, r.getCentreY() }),
                                  juce::Rectangle<float> (24.0f, 5.0f).withCentre ({ r.getCentreX(), r.getBottom() + 2.0f }) })
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (grip.expanded (1.5f), 4.0f);
            g.setColour (accent.interpolatedWith (juce::Colours::white, 0.3f));
            g.fillRoundedRectangle (grip, 2.5f);
        }

        // Fonte virada para o microfone 1.
        {
            juce::Path box;
            box.addRoundedRectangle (-7.0f, -6.0f, 14.0f, 12.0f, 2.0f);
            const auto turn = juce::AffineTransform::rotation (std::atan2 (first.y - ps.y, first.x - ps.x) - juce::MathConstants<float>::halfPi).translated (ps);
            g.setColour (juce::Colour (0xff1c1b20));
            g.fillPath (box, turn);
            g.setColour (hover == moveSource || dragging == moveSource ? juce::Colours::white : accent);
            g.strokePath (box, juce::PathStrokeType (1.5f), turn);
            juce::Path cone;
            cone.addTriangle (-4.0f, 6.0f, 4.0f, 6.0f, 0.0f, 1.0f);
            g.fillPath (cone, turn);
        }
        // Microfones, com um bico para onde apontam.
        for (int i = maxMics - 1; i >= 0; --i)
        {
            if (! micOn (scene.p, i))
                continue;
            const auto c = micAt (i);
            const float aim = micModelOf (scene.p, i) == discPair || c.getDistanceFrom (ps) < 1.0f ? -juce::MathConstants<float>::halfPi : std::atan2 (ps.y - c.y, ps.x - c.x);
            const bool hot = hover == moveMic + i || dragging == moveMic + i;
            juce::Path beak;
            beak.addTriangle (5.0f, -5.0f, 5.0f, 5.0f, 13.0f, 0.0f);
            g.setColour (hot ? accent : juce::Colour (0xffe8dccb));
            g.fillPath (beak, juce::AffineTransform::rotation (aim).translated (c));
            g.fillEllipse (c.x - 7.5f, c.y - 7.5f, 15.0f, 15.0f);
            g.setColour (juce::Colour (0xff1c1b20));
            g.setFont (juce::Font (juce::FontOptions (skin::sans(), 11.0f, juce::Font::bold)));
            g.drawText (juce::String (i + 1), juce::Rectangle<float> (15.0f, 15.0f).withCentre (c), juce::Justification::centred, false);
        }

        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.setFont (skin::smallCaps (9.5f, 0.0f));
        const auto metres = [] (double v) { return juce::String (v, 1) + " m"; };
        g.drawText (metres (scene.p.width) + juce::String::fromUTF8 (" \xc3\x97 ") + metres (scene.p.length), 11, getHeight() - 18, getWidth() - 22, 13, juce::Justification::centredLeft);
        g.drawText (metres ((s - scene.mic (0)).length()) + " apart", 11, getHeight() - 18, getWidth() - 22, 13, juce::Justification::centredRight);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (hitTarget (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (nothing); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = hitTarget (e.position);
        dragStart = scene.p;
        if (isObject (dragging))
        {
            const auto s = scene.source();
            grab = (dragging == moveSource ? toScreen (s.x, s.y) : micAt (dragging - moveMic)) - e.position;
            geometry.begin (firstId());
            geometry.begin (firstId() + 1);
        }
        else if (dragging != nothing)
        {
            geometry.begin (dragging == resizeX ? GeometryParams::width : GeometryParams::length);
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isObject (dragging))
        {
            const auto p = e.position + grab - roomArea().getPosition();
            geometry.place (firstId(), scene.p, p.x / fit, p.y / fit);
        }
        else if (dragging != nothing)
        {
            // Escala parada durante o arraste; a sala é centrada, daí o 2.
            const int id = dragging == resizeX ? GeometryParams::width : GeometryParams::length;
            const double moved = dragging == resizeX ? e.getDistanceFromDragStartX() : e.getDistanceFromDragStartY();
            geometry.set (id, juce::jlimit (2.0, GeometryParams::top (id), GeometryParams::dimension (dragStart, id) + 2.0 * moved / fit));
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (isObject (dragging))
        {
            geometry.end (firstId());
            geometry.end (firstId() + 1);
        }
        else if (dragging != nothing)
        {
            geometry.end (dragging == resizeX ? GeometryParams::width : GeometryParams::length);
        }
        dragging = nothing;
        fit = fitFor (scene.p);
        setHover (hitTarget (e.position));
        repaint();
    }

private:
    enum { nothing = 0, moveSource, moveMic, resizeX = moveMic + maxMics, resizeY };
    static bool isObject (int t) { return t == moveSource || (t >= moveMic && t < resizeX); }
    juce::Point<float> micAt (int i) const
    {
        const auto m = scene.mic (i);
        return toScreen (m.x, m.y);
    }

    int firstId() const { return dragging == moveSource ? static_cast<int> (GeometryParams::sourceX) : GeometryParams::micX + 2 * (dragging - moveMic); }

    double fitFor (const Params& p) const
    {
        const double w = juce::jmax (10, getWidth() - 40), h = juce::jmax (10, getHeight() - 62);
        return juce::jmin (w / p.width, h / p.length);
    }
    juce::Rectangle<float> roomArea() const
    {
        return juce::Rectangle<float> (static_cast<float> (scene.p.width * fit), static_cast<float> (scene.p.length * fit))
            .withCentre (getLocalBounds().toFloat().getCentre());
    }

    int hitTarget (juce::Point<float> m) const
    {
        const auto s = scene.source();
        int best = moveSource;
        float away = m.getDistanceFrom (toScreen (s.x, s.y));
        for (int i = 0; i < maxMics; ++i)
            if (const float d = m.getDistanceFrom (micAt (i)); micOn (scene.p, i) && d <= away)
            {
                best = moveMic + i;
                away = d;
            }
        if (away < 14.0f)
            return best;
        const auto r = roomArea();
        if (std::abs (m.x - r.getRight()) < 8.0f && m.y > r.getY() && m.y < r.getBottom())
            return resizeX;
        if (std::abs (m.y - r.getBottom()) < 8.0f && m.x > r.getX() && m.x < r.getRight())
            return resizeY;
        return nothing;
    }

    void setHover (int h)
    {
        if (h == hover)
            return;
        hover = h;
        setMouseCursor (h == nothing ? juce::MouseCursor::NormalCursor : (h == resizeX ? juce::MouseCursor::LeftRightResizeCursor
                        : (h == resizeY ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::DraggingHandCursor)));
        repaint();
    }

    RoomScene scene;
    GeometryParams geometry;
    const SoundMotion& motion;
    juce::Colour accent { juce::Colours::white };
    double fit = 10.0;
    int hover = nothing, dragging = nothing;
    juce::Point<float> grab;
    Params dragStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlanView)
};
} // namespace sala
