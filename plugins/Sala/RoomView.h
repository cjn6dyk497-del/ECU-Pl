#pragma once

// A cena: o cenário visto de dentro, com o som desenhado sobre ele.
// Fundo (Arena::paintBack) pintado por ArenaPainter e guardado em imagem; a cada quadro entram a exposição, a luz viva do
// cenário, as ondas com brilho aditivo, o alto-falante e o ouvinte. As ondas saem de
// computeReflections(), a mesma conta que alimenta o som.

#include "ArenaPainter.h"
#include "ListenerSprite.h"
#include "RoomScene.h"

namespace sala
{
class RoomView final : public juce::Component
{
public:
    explicit RoomView (juce::AudioProcessorValueTreeState& state) : geometry (state)
    {
        setOpaque (true);
        setTitle ("Room");
    }

    void setSkin (int s)
    {
        skinIndex = s;
        dirty = true;
        repaint();
    }

    // direction: de que lado o novo cenário entra (0 = sem deslizar). Mudou o lugar, a câmera ou
    // as medidas: a cena atual segue na tela até o fundo novo ficar pronto.
    void show (const RoomScene& s, const Arena& a, int index, int count, int direction)
    {
        const bool newArena = wantedArena != &a, moved = needsBackground (s.p, wanted.p, ! movingListener() && ! photo::has (a));
        wanted = s;
        wantedArena = &a;
        wantedIndex = index;
        arenaCount = count;
        if (newArena)
        {
            arriving = true;
            arrivalDirection = direction;
            lookYaw = lookPitch = 0.0;
        }
        if (newArena || moved)
            order (! newArena);
        else if (! ordered())
            scene = wanted;
        dirty = true;
        repaint();
    }

    void setBypassed (bool b)
    {
        if (b != bypassed)
        {
            bypassed = b;
            dirty = true;
            repaint();
        }
    }

    // Com a gaveta aberta a cena se recentra no que sobra e mostra as arestas e os raios.
    void setEditing (bool e, int drawerWidth)
    {
        if (e == editing)
            return;
        editing = e;
        hidden = e ? drawerWidth : 0;
        if (wantedArena != nullptr)
        {
            blend = true;
            order (false);
        }
        dirty = true;
        repaint();
    }

    // Largura coberta pela gaveta: ali não vale a pena redesenhar.
    void setCovered (int pixels)
    {
        covered = pixels;
        dirty = true;
    }

    // Largura ocupada pela planta no canto de cima: o nome do lugar encolhe para não passar por baixo.
    void setCornerWidth (int pixels)
    {
        cornerWidth = pixels;
        dirty = true;
    }

    // Clique numa superfície: 0 = paredes, 1 = piso, 2 = teto, e onde foi.
    std::function<void (int, juce::Point<int>)> onSurface;
    // Superfície realçada enquanto o menu dela está aberto; -1 = nenhuma.
    void setSelected (int surface)
    {
        selected = surface < 0 ? Target::none : surfaces[static_cast<std::size_t> (surface)];
        dirty = true;
        repaint();
    }

    void ping (float level = 1.0f)
    {
        motion.ping (level);
        dirty = true;
        repaint();
    }

    void tick (double seconds, float tailLevel)
    {
        sounding = motion.tick (scene, seconds, tailLevel);
        time += seconds;
        if (transition != Transition::none)
        {
            transitionTime += seconds;
            if (transitionTime >= transitionLength())
            {
                transition = Transition::none;
                previous = {};
            }
        }
        titleAge += seconds;
        sinceChange += seconds;
        waiting = arriving && ordered() ? juce::jmin (1.0, waiting + seconds * 4.0) : 0.0;
        receive();
        if (arena != nullptr)
            placeHandles(); // o mouse precisa delas mesmo antes do próximo quadro
        if (draft && ! ordered() && sinceChange > 0.18)
            order (false); // sossegou: agora o definitivo
        const auto k = static_cast<float> (1.0 - std::exp (-seconds * 3.0));
        stage += ((motion.pulses.empty() ? 0.0f : 1.0f) - stage) * k;
        lean += (leanTarget - lean) * k;

        // Em silêncio o lugar só respira: menos quadros, menos CPU.
        const bool lively = sounding || transition != Transition::none || titleAge < 1.2 || ordered() || dragging != Target::none || lean.getDistanceFrom (leanTarget) > 0.4f || (stage > 0.02f && stage < 0.98f);
        sinceFrame += seconds;
        if (lively || sinceFrame > 0.062)
        {
            sinceFrame = 0.0;
            dirty = true;
            repaint (getLocalBounds().withTrimmedRight (covered));
        }
    }

    bool isAnimating() const { return sounding; }
    bool isReady() const { return background.isValid() && ! ordered() && ! draft; } // fundo definitivo na tela
    bool isChanging() const { return transition != Transition::none; }
    const SoundMotion& sound() const { return motion; }
    const ArenaCamera& currentCamera() const { return camera; }
    bool showsDraft() const { return draft; }
    double backgroundCost() const { return lastBackCost; } // ms
    double frameCost() const { return lastFrameCost; }     // ms

    juce::Point<float> sourcePoint() const { return camera.project (scene.source()) + offset(); }
    juce::Point<float> listenerPoint() const { return camera.project (scene.listener()) + offset(); }
    juce::Point<float> listenerBadge() const { return badge (Target::listener) + offset(); }
    juce::Point<float> badgePoint() const { return badge (Target::source) + offset(); } // botão de mover da caixa
    // Alça da medida (GeometryParams::width, length ou height).
    juce::Point<float> handlePoint (int dimension) const { return handles[static_cast<std::size_t> (dimension)].box.getCentre() + offset(); }
    // Um ponto livre da superfície, para os testes.
    juce::Point<float> surfacePoint (int surface) const
    {
        for (float y = 230.0f; y < 640.0f; y += 11.0f)
            for (float x = 90.0f; x < static_cast<float> (getWidth() - covered) - 90.0f; x += 17.0f)
                if (hitTarget ({ x, y }) == surfaces[static_cast<std::size_t> (surface)])
                    return { x, y };
        return {};
    }

    //==============================================================================
    void resized() override
    {
        if (wantedArena != nullptr)
            order (background.isValid());
        dirty = true;
    }

    void paint (juce::Graphics& g) override
    {
        if (arena == nullptr || getWidth() < 10)
        {
            g.fillAll (juce::Colour (0xff08080a)); // o primeiro fundo ainda não chegou
            return;
        }
        // Em telas densas a cena fica num tamanho razoável e é ampliada.
        const double physical = g.getInternalContext().getPhysicalPixelScaleFactor();
        const double best = bestScale (physical);
        const int w = juce::roundToInt (getWidth() * best), h = juce::roundToInt (getHeight() * best);
        if (! frame.isValid() || frame.getWidth() != w || frame.getHeight() != h)
        {
            frame = light::makeImage (w, h);
            scale = best;
            previous = {};
            transition = Transition::none;
            dirty = true;
        }
        if (dirty)
            compose();
        if (std::abs (physical - scale) < 1.0e-3)
        {
            juce::Graphics::ScopedSaveState saved (g);
            g.addTransform (juce::AffineTransform::scale (static_cast<float> (1.0 / scale)));
            g.drawImageAt (frame, 0, 0);
        }
        else
        {
            g.drawImage (frame, getLocalBounds().toFloat());
        }
    }

    //==============================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        mouse = e.position;
        setHover (hitTarget (e.position));
        leanTarget = { (0.5f - e.position.x / static_cast<float> (getWidth())) * 14.0f, (0.5f - e.position.y / static_cast<float> (getHeight())) * 7.0f };
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        setHover (Target::none);
        leanTarget = {};
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto target = hitTarget (e.position);
        dragging = isSurface (target) ? Target::none : target;
        pressed = target;
        mouse = e.position;
        setHover (target);
        dragStart = scene.p;
        yawAtDown = lookYaw;
        pitchAtDown = lookPitch;
        if (dragging == Target::source || dragging == Target::listener)
        {
            // Arrasta no plano da altura em que o objeto foi pego, sempre abaixo dos olhos.
            const auto at = dragging == Target::source ? scene.source() : scene.listener();
            const double fromFloor = (camera.project ({ at.x, at.y, 0.0 }) + offset() - e.position).y / camera.pixelsPerMetre (at);
            grabHeight = juce::jlimit (0.0, juce::jmax (0.0, camera.eye.z - 0.6), fromFloor);
            grabOffset = camera.project ({ at.x, at.y, grabHeight }) + offset() - e.position;
            grabbedTag = dragging == Target::listener && listenerIsYou();
            const int first = dragging == Target::source ? GeometryParams::sourceX : GeometryParams::listenerX;
            geometry.begin (first);
            geometry.begin (first + 1);
        }
        else if (dimensionOf (dragging) >= 0)
        {
            const auto& handle = handles[static_cast<std::size_t> (dimensionOf (dragging))];
            const auto anchor = handle.at, axis = handle.axis;
            const auto v = camera.project (anchor + axis * 0.05) - camera.project (anchor - axis * 0.05);
            const double len = std::sqrt (static_cast<double> (v.x * v.x + v.y * v.y)) * 10.0; // pixels por metro
            const double useful = juce::jmax (30.0, len);
            dragAxis = len < 1.0e-3 ? juce::Point<double> { 1.0, 0.0 } : juce::Point<double> { v.x * 10.0 / len / useful, v.y * 10.0 / len / useful };
            geometry.begin (dimensionOf (dragging));
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto delta = e.getOffsetFromDragStart().toDouble();
        mouse = e.position;
        if (dragging == Target::source || dragging == Target::listener)
        {
            auto w = camera.unproject (e.position + grabOffset - offset(), grabHeight);
            double nearest = camera.eye.y - 1.1; // nada passa por cima da câmera
            if (grabbedTag) // sem figura na tela: anda em metros a partir de onde estava
            {
                w.x = dragStart.listenerX * dragStart.width + delta.x * 1.6 / camera.focal;
                w.y = dragStart.listenerY * dragStart.length + delta.y * 3.0 / camera.focal;
                nearest = scene.p.length;
            }
            geometry.place (dragging == Target::source, scene.p, w.x, juce::jmin (nearest, w.y));
        }
        else if (const int dim = dimensionOf (dragging); dim >= 0)
        {
            const double start = GeometryParams::dimension (dragStart, dim);
            geometry.set (dim, juce::jlimit (2.0, GeometryParams::top (dim), start + delta.x * dragAxis.x + delta.y * dragAxis.y));
        }
        else if (e.mouseWasDraggedSinceMouseDown())
        {
            pressed = Target::none; // arrastar uma superfície só vira o olhar
            lookYaw = juce::jlimit (-0.30, 0.30, yawAtDown - delta.x * 0.0008);
            lookPitch = juce::jlimit (-0.10, 0.16, pitchAtDown + delta.y * 0.0006);
            if (photo::has (*wantedArena))
                photo::limitLook (lookYaw, lookPitch);
            order (true);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto was = dragging;
        dragging = Target::none;
        if (was == Target::source || was == Target::listener)
        {
            const int first = was == Target::source ? GeometryParams::sourceX : GeometryParams::listenerX;
            geometry.end (first);
            geometry.end (first + 1);
            if (was == Target::listener && ! photo::has (*wantedArena)) // só agora a câmera segue o ouvinte
            {
                blend = true;
                order (false);
            }
        }
        else if (dimensionOf (was) >= 0)
        {
            geometry.end (dimensionOf (was));
        }
        setHover (hitTarget (e.position));
        for (std::size_t i = 0; i < surfaces.size(); ++i)
            if (pressed == surfaces[i] && onSurface != nullptr)
                onSurface (static_cast<int> (i), e.position.roundToInt());
        pressed = Target::none;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto t = hitTarget (e.position);
        if (t == Target::source || t == Target::listener)
        {
            geometry.once (t == Target::source ? GeometryParams::sourceX : GeometryParams::listenerX, t == Target::source ? 0.5 : 0.42);
            geometry.once (t == Target::source ? GeometryParams::sourceY : GeometryParams::listenerY, t == Target::source ? 0.25 : 0.7);
        }
    }

private:
    enum class Target { none, source, listener, widthTag, lengthTag, heightTag, walls, floor, ceiling };
    static constexpr std::array<Target, 3> surfaces { Target::walls, Target::floor, Target::ceiling };
    static bool isSurface (Target t) { return t == Target::walls || t == Target::floor || t == Target::ceiling; }
    enum class Transition { none, slide, dissolve };
    static constexpr float overscan = 24.0f; // sobra do fundo para o balanço da câmera

    // Uma superfície da sala: origem e dois eixos em metros.
    struct Face
    {
        Vec3 origin, u, v, inward;
        double lenU, lenV;
        Target target;
        Vec3 at (double a, double b) const { return origin + u * a + v * b; }
    };

    std::array<Face, 5> faces() const
    {
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        return { { { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, W, L, Target::floor },
                   { { 0, 0, H }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, W, L, Target::ceiling },
                   { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 }, W, H, Target::walls },
                   { { 0, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 }, L, H, Target::walls },
                   { { W, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { -1, 0, 0 }, L, H, Target::walls } } };
    }
    // reach: até onde a superfície segue em y; a câmera pode estar além da parede do fundo.
    juce::Path outline (const Face& f, double reach = 0.0) const
    {
        const double u = f.u.y > 0.5 ? juce::jmax (f.lenU, reach) : f.lenU, v = f.v.y > 0.5 ? juce::jmax (f.lenV, reach) : f.lenV;
        return camera.polygon ({ f.at (0, 0), f.at (u, 0), f.at (u, v), f.at (0, v) });
    }

    //==============================================================================
    // Fundos. Só um pedido por vez; o que mudar no caminho entra no próximo.
    static bool needsBackground (const Params& a, const Params& b, bool followListener)
    {
        const auto differs = [] (float x, float y) { return x < y || y < x; };
        return differs (a.width, b.width) || differs (a.length, b.length) || differs (a.height, b.height)
            || a.walls != b.walls || a.floor != b.floor || a.ceiling != b.ceiling
            || (followListener && (differs (a.listenerX, b.listenerX) || differs (a.listenerY, b.listenerY)));
    }
    // Cor média do fundo, puxada para um claro médio: a luz que cai nos objetos.
    static juce::Colour averageLight (const juce::Image& image)
    {
        const juce::Image::BitmapData d (image, juce::Image::BitmapData::readOnly);
        double r = 0.0, g = 0.0, b = 0.0, n = 0.0;
        for (int y = d.height / 5; y < d.height * 4 / 5; y += 9)
            for (int x = 0; x < d.width; x += 9)
            {
                const auto c = d.getPixelColour (x, y);
                r += c.getRed();
                g += c.getGreen();
                b += c.getBlue();
                n += 255.0;
            }
        const double top = juce::jmax (1.0e-3, juce::jmax (r, g, b) / n), k = juce::jlimit (0.35, 0.85, 0.3 + top) / top / n;
        return juce::Colour::fromFloatRGBA (static_cast<float> (r * k), static_cast<float> (g * k), static_cast<float> (b * k), 1.0f).withMultipliedSaturation (0.7f);
    }
    bool ordered() const { return job != nullptr || again; }

    double bestScale (double physical) const
    {
        const double cap = std::sqrt (1.3e6 / juce::jmax (1.0, static_cast<double> (getWidth()) * getHeight()));
        return juce::jmax (0.5, juce::jmin (physical, cap));
    }

    void order (bool moving) // moving: ainda está mudando, serve um rascunho
    {
        sinceChange = 0.0;
        if (job != nullptr || getWidth() < 10)
        {
            again = getWidth() >= 10;
            againMoving = moving;
            return;
        }
        if (! frame.isValid())
            scale = bestScale (juce::Component::getApproximateScaleFactorForComponent (this) * (getPeer() != nullptr ? getPeer()->getPlatformScaleFactor() : 1.0));
        job = std::make_shared<BackgroundJob>();
        job->arena = wantedArena;
        job->p = wanted.p;
        job->screen = getLocalBounds().toFloat();
        photo::aim (job->camera, *wantedArena, wanted.p, job->screen, lookYaw, lookPitch, hidden);
        job->overscan = overscan;
        job->scale = scale;
        job->quality = moving && lastBackCost > 40.0 ? 0.4 : 1.0;
        job->time = time;
        jobIndex = wantedIndex;
        painter->submit (job);
    }

    void receive()
    {
        if (job == nullptr || ! job->done.load (std::memory_order_acquire))
            return;
        const auto ready = std::move (job);
        job = nullptr;
        if (ready->arena == wantedArena) // outro cenário já foi pedido? então este nem aparece
        {
            if (arena != ready->arena)
            {
                startTransition (arrivalDirection == 0 ? Transition::dissolve : Transition::slide, arrivalDirection);
                motion.pulses.clear();
                titleAge = arena == nullptr ? 0.0 : -0.22;
                arriving = false;
                waiting = 0.0;
            }
            else if (blend)
            {
                startTransition (Transition::dissolve, 0);
            }
            blend = false;
            arena = ready->arena;
            arenaIndex = jobIndex;
            background = ready->result;
            camera = ready->camera;
            ambient = averageLight (background);
            draft = ready->quality < 1.0;
            if (! draft)
                lastBackCost = ready->cost;
            scene.update (ready->p);
            if (! needsBackground (wanted.p, ready->p, ! movingListener() && ! photo::has (*wantedArena)))
                scene = wanted;
            dirty = true;
        }
        if (again)
        {
            again = false;
            order (againMoving);
        }
    }
    bool movingListener() const { return dragging == Target::listener; }

    // Balanço da câmera em pixels lógicos: respiração lenta mais o olhar que segue o mouse.
    juce::Point<float> offset() const
    {
        const double pi2 = juce::MathConstants<double>::twoPi;
        return { static_cast<float> (7.0 * std::sin (time * pi2 / 13.0)) + lean.x, static_cast<float> (4.0 * std::sin (time * pi2 / 8.6)) + lean.y };
    }

    double transitionLength() const { return transition == Transition::slide ? 0.55 : 0.3; }

    void startTransition (Transition t, int direction)
    {
        if (! frame.isValid() || ! everDrawn)
            return;
        previous = frame.createCopy();
        transition = t;
        transitionTime = 0.0;
        slideDirection = direction;
    }

    //==============================================================================
    void compose()
    {
        const auto across = [this] (int length) { return static_cast<int> (std::ceil ((static_cast<float> (length) + 2.0f * overscan) * scale)) + 2; };
        if (const int w = across (getWidth()), h = across (getHeight()); background.getWidth() != w || background.getHeight() != h)
        {
            // A janela mudou de tamanho: estica o que há e pede o definitivo.
            auto fitted = light::makeImage (w, h);
            juce::Graphics (fitted).drawImage (background, fitted.getBounds().toFloat());
            background = fitted;
            order (false);
        }
        const double start = juce::Time::getMillisecondCounterHiRes();
        const float power = bypassed ? 0.0f : 1.0f;
        const auto shift = offset();
        // Com ondas no ar o lugar escurece um pouco, para o som ser a luz.
        const float exposure = bypassed ? 0.38f : 0.92f - 0.14f * stage + 0.05f * motion.tail + 0.05f * motion.hit - 0.5f * static_cast<float> (waiting);
        light::drawShifted (frame, background, (overscan - shift.x) * scale, (overscan - shift.y) * scale, exposure);

        const auto camera2d = juce::AffineTransform::translation (shift).scaled (static_cast<float> (scale));
        const bool settled = transition != Transition::slide;
        {
            juce::Graphics g (frame);
            g.addTransform (camera2d);
            const auto view = camera.view (scene.p, getLocalBounds().toFloat().expanded (overscan), time, motion.tail, motion.hit);
            if (! bypassed && photo::has (*arena))
                photo::paintLive (g, view, *arena);
            else if (! bypassed)
                arena->paintLive (g, view);
        }

        // Camada de luz em baixa resolução, desfocada e somada.
        if (power > 0.0f && (sounding || motion.hit > 0.0f))
        {
            constexpr int reduce = 4;
            const int w = frame.getWidth() / reduce, h = frame.getHeight() / reduce;
            if (glow.getWidth() != w || glow.getHeight() != h)
                glow = light::makeImage (w, h);
            glow.clear (glow.getBounds());
            {
                juce::Graphics g (glow);
                g.addTransform (camera2d.scaled (1.0f / reduce));
                paintLight (g);
            }
            light::blur (glow, juce::jmax (1, juce::roundToInt (4.0 * scale)), blurLine);
            light::addGlow (frame, glow, 1.0f, glowLine);
        }

        juce::Graphics g (frame);
        g.addTransform (camera2d);
        placeHandles();
        if (! bypassed)
            paintSurfaces (g);
        if (! bypassed)
            paintWaves (g, false);
        paintRays (g);
        const auto s = scene.source(), l = scene.listener();
        const bool listenerNearer = camera.depth (l) <= camera.depth (s);
        if (listenerNearer)
            paintSpeaker (g);
        paintListener (g);
        if (! listenerNearer)
            paintSpeaker (g);
        if (! bypassed)
            paintHandles (g);

        if (transition == Transition::slide)
            light::slide (frame, previous, static_cast<float> (transitionTime / transitionLength()), slideDirection, slideCopy);
        else if (transition == Transition::dissolve)
            light::dissolve (frame, previous, static_cast<float> (transitionTime / transitionLength()));

        juce::Graphics top (frame);
        top.addTransform (juce::AffineTransform::scale (static_cast<float> (scale)));
        if (! settled)
            paintSeam (top);
        paintTitle (top);
        paintHoverLabel (top);
        lastFrameCost = juce::Time::getMillisecondCounterHiRes() - start;
        dirty = false;
        everDrawn = true;
    }

    // Clarão na emenda entre os dois cenários.
    void paintSeam (juce::Graphics& g) const
    {
        const auto t = static_cast<float> (transitionTime / transitionLength());
        const float e = t * t * (3.0f - 2.0f * t), W = static_cast<float> (getWidth()), H = static_cast<float> (getHeight());
        const float x = slideDirection > 0 ? W * (1.0f - e) : W * e, power = 1.0f - std::abs (2.0f * t - 1.0f);
        const auto colour = accent().interpolatedWith (juce::Colours::white, 0.5f);
        for (float side : { -1.0f, 1.0f })
        {
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.55f * power), x, 0.0f, colour.withAlpha (0.0f), x + side * 170.0f, 0.0f, false));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (x, x + side * 170.0f), 0.0f, juce::jmax (x, x + side * 170.0f), H));
        }
        g.setColour (juce::Colours::white.withAlpha (0.8f * power));
        g.fillRect (x - 1.0f, 0.0f, 2.0f, H);
    }

    //==============================================================================
    juce::Colour accent() const { return juce::Colour (arena->accent); }
    juce::Colour waveColour (int order) const
    {
        return order == 0 ? accent().interpolatedWith (juce::Colours::white, 0.5f)
                          : accent().interpolatedWith (juce::Colours::white, 0.34f - 0.12f * static_cast<float> (order - 1));
    }

    // Tudo que brilha: vai para a camada desfocada.
    void paintLight (juce::Graphics& g) const
    {
        const auto area = getLocalBounds().toFloat().expanded (overscan);
        const auto deep = camera.project ({ scene.p.width * 0.5, 0.0, juce::jmin (3.0, scene.p.height * 0.5) });
        const float room = 0.018f * motion.tail + 0.014f * motion.hit; // quase nada: os pretos da foto ficam pretos
        if (room > 0.002f)
        {
            g.setGradientFill (juce::ColourGradient (accent().withAlpha (room), deep, accent().withAlpha (room * 0.35f), deep.translated (area.getWidth() * 0.6f, 0.0f), true));
            g.fillRect (area);
        }
        paintWaves (g, true);
        paintImpacts (g);

        const auto spot = [&] (Vec3 at, double radius, juce::Colour c, float a) {
            if (a < 0.01f || ! camera.inFront (at))
                return;
            const auto p = camera.project (at);
            const auto r = static_cast<float> (juce::jmin (420.0, juce::jmax (36.0, radius * camera.pixelsPerMetre (at))));
            g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jmin (1.0f, a)), p, c.withAlpha (0.0f), p.translated (r, 0.0f), true));
            g.fillEllipse (p.x - r, p.y - r, 2 * r, 2 * r);
        };
        spot (scene.source(), 1.4, waveColour (0), 0.8f * kick());
        spot (scene.listener(), 0.7, waveColour (1), 0.22f * motion.arrival);
    }

    float kick() const // quanto o alto-falante está empurrando agora
    {
        float k = 0.0f;
        for (const auto& q : motion.pulses)
            k = juce::jmax (k, q.level * static_cast<float> (std::exp (-q.age * 4.0)));
        return k;
    }

    // A pancada na superfície: uma mancha de luz que cresce de onde a onda encosta.
    void paintImpacts (juce::Graphics& g) const
    {
        for (const auto& pulse : motion.pulses)
            for (const auto& r : scene.reflections)
            {
                if (r.order != 1)
                    continue;
                const auto image = RoomScene::positionOf (r), src = scene.source();
                const auto normal = image - src;
                const double height = normal.length() * 0.5, grown = SoundMotion::radiusOf (scene, pulse) - height;
                if (grown <= 0.0 || height < 1.0e-6)
                    continue;
                const double since = grown / speedOfSound * SoundMotion::slowMotion (scene);
                const float a = pulse.level * static_cast<float> (0.09 * scene.strength (r) * std::exp (-since * 3.2));
                if (a < 0.015f)
                    continue;
                const auto n = normal * (0.5 / height);
                const Vec3 u = std::abs (n.x) > 0.5 ? Vec3 { 0, 1, 0 } : Vec3 { 1, 0, 0 }, v = std::abs (n.z) > 0.5 ? Vec3 { 0, 1, 0 } : Vec3 { 0, 0, 1 };
                const auto centre = src + normal * 0.5;
                for (double ring : { 1.0, 0.66, 0.33 })
                {
                    const double radius = ring * juce::jmin (0.2 * scene.diagonal(), 0.25 + std::sqrt (grown * (2.0 * height + grown)));
                    std::vector<Vec3> disc;
                    for (int i = 0; i < 28; ++i)
                    {
                        const double t = juce::MathConstants<double>::twoPi * i / 28.0;
                        const auto q = centre + u * (radius * std::cos (t)) + v * (radius * std::sin (t));
                        disc.push_back ({ juce::jlimit (0.0, static_cast<double> (scene.p.width), q.x), juce::jlimit (0.0, static_cast<double> (scene.p.length), q.y),
                                          juce::jlimit (0.0, static_cast<double> (scene.p.height), q.z) });
                    }
                    g.setColour (waveColour (1).withAlpha (a * 0.4f));
                    g.fillPath (camera.polygon (disc));
                }
            }
    }

    // Rastro da esfera de raio R sobre uma superfície; para onde a câmera não alcança, interrompe.
    void addArc (juce::Path& path, const Face& f, double cu, double cv, double r) const
    {
        arcsInside (cu, cv, r, f.lenU, f.lenV, [&] (double a0, double a1) {
            const int steps = juce::jlimit (4, 110, static_cast<int> ((a1 - a0) * 18.0) + 4);
            bool open = false;
            for (int k = 0; k <= steps; ++k)
            {
                const double a = a0 + (a1 - a0) * k / steps;
                const auto w = f.at (cu + r * std::cos (a), cv + r * std::sin (a));
                if (! camera.inFront (w))
                {
                    open = false;
                    continue;
                }
                const auto pt = camera.project (w);
                if (open)
                    path.lineTo (pt);
                else
                    path.startNewSubPath (pt);
                open = true;
            }
        });
    }

    void paintWaves (juce::Graphics& g, bool soft) const
    {
        if (motion.pulses.empty() || scene.reflections.empty())
            return;
        const auto sides = faces();
        const double spacing = 0.03 * scene.diagonal();
        for (const auto& pulse : motion.pulses)
        {
            const double R = SoundMotion::radiusOf (scene, pulse);
            const float fade = SoundMotion::fadeOf (scene, pulse);
            for (const auto& r : scene.reflections)
            {
                // Poucas linhas, para o lugar aparecer: a segunda batida é só luz, sem traço.
                if (r.order > (soft ? 2 : 1))
                    continue;
                const float a = fade * static_cast<float> (std::pow (scene.strength (r), 0.7)) * (r.order == 0 ? 1.0f : (r.order == 1 ? 0.42f : 0.14f));
                if (a < 0.05f)
                    continue;
                // Atrás da onda direta vai uma ondulação mais fraca.
                const int ripples = r.order == 0 ? 2 : 1;
                for (int ripple = 0; ripple < ripples; ++ripple)
                {
                    if (soft && ripple > 0)
                        break;
                    const double radius = R - ripple * spacing;
                    if (radius <= 0.05)
                        break;
                    juce::Path path;
                    for (const auto& f : sides)
                    {
                        const auto d = RoomScene::positionOf (r) - f.origin;
                        const double height = d.dot (f.inward);
                        if (height < -1.0e-6 || height >= radius)
                            continue; // a imagem do outro lado deixa o mesmo rastro nesta superfície
                        addArc (path, f, d.dot (f.u), d.dot (f.v), std::sqrt (radius * radius - height * height));
                    }
                    if (path.isEmpty())
                        continue;
                    const float level = a * (ripple == 0 ? 1.0f : 0.34f / static_cast<float> (ripple));
                    const float width = soft ? (r.order == 0 ? 8.0f : 5.0f) : (r.order == 0 ? 2.3f : 1.2f) - 0.7f * static_cast<float> (ripple);
                    g.setColour (waveColour (r.order).withAlpha (juce::jmin (1.0f, level * (soft ? 0.55f : 0.85f))));
                    g.strokePath (path, juce::PathStrokeType (juce::jmax (0.9f, width), juce::PathStrokeType::curved));
                }
            }
        }
    }

    // Raios discretos; aparecem mais ao mexer nos objetos ou com a gaveta aberta.
    void paintRays (juce::Graphics& g) const
    {
        if (scene.reflections.empty() || bypassed)
            return;
        const bool handling = dragging == Target::source || dragging == Target::listener || hover == Target::source || hover == Target::listener;
        const float base = handling ? 0.55f : (editing ? 0.22f : 0.0f);
        for (const auto& r : scene.reflections)
        {
            if (r.order > 1)
                continue;
            const auto level = static_cast<float> (scene.strength (r));
            const auto colour = waveColour (r.order);
            if (base > 0.0f)
            {
                const auto points = scene.rayPoints (r);
                g.setColour (colour.withAlpha (base * (r.order == 0 ? 1.0f : 0.25f + 0.6f * level)));
                for (std::size_t i = 1; i < points.size(); ++i)
                {
                    juce::Line<float> line;
                    if (! camera.line (points[i - 1], points[i], line))
                        continue;
                    const float dashes[] { 5.0f, 5.0f };
                    if (r.order == 0)
                        g.drawLine (line, 1.4f);
                    else
                        g.drawDashedLine (line, dashes, 2, 1.1f);
                }
            }
            // O pedaço de som que vai chegar ao ouvido.
            for (const auto& q : motion.pulses)
            {
                const double t = SoundMotion::radiusOf (scene, q) / juce::jmax (0.01, scene.pathLength (r));
                if (t >= 1.0)
                    continue;
                const auto at = scene.rayPoints (r, juce::jmax (1.0e-6, t)).back();
                if (! camera.inFront (at))
                    continue;
                const auto c = camera.project (at);
                const float a = juce::jlimit (0.0f, 1.0f, (0.3f + 0.7f * level) * q.level), size = r.order == 0 ? 4.0f : 2.8f;
                g.setColour (colour.withAlpha (a * 0.3f));
                g.fillEllipse (c.x - size * 2.2f, c.y - size * 2.2f, size * 4.4f, size * 4.4f);
                g.setColour (juce::Colours::white.withAlpha (a));
                g.fillEllipse (c.x - size, c.y - size, 2 * size, 2 * size);
            }
        }
    }

    //==============================================================================
    // Objetos
    void paintShadow (juce::Graphics& g, Vec3 at, double radius, float strength = 1.0f) const
    {
        const auto c = camera.project ({ at.x, at.y, 0.0 });
        const double ppm = camera.pixelsPerMetre ({ at.x, at.y, 0.0 });
        const auto rx = static_cast<float> (radius * ppm);
        const auto ry = static_cast<float> (juce::jmax (2.0, rx * (camera.eye.z / juce::jmax (1.0, camera.depth ({ at.x, at.y, 0.0 })))));
        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.7f * strength), 0.0f, 0.0f, juce::Colours::transparentBlack, 1.0f, 0.0f, true);
        juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::scale (rx, ry).translated (c));
        g.setGradientFill (shade);
        g.fillEllipse (-1.0f, -1.0f, 2.0f, 2.0f);
    }

    double speakerSize (double ppm) const { return juce::jlimit (48.0, 170.0, 0.8 * ppm) / ppm; } // altura da caixa, em metros

    void paintSpeaker (juce::Graphics& g) const
    {
        const auto at = scene.source(), ear = scene.listener();
        if (camera.depth (at) < 0.8)
            return;
        const double ppm = camera.pixelsPerMetre (at), size = speakerSize (ppm);
        paintShadow (g, at, size * 0.62);
        juce::Line<float> stand;
        if (camera.line ({ at.x, at.y, 0.0 }, at, stand))
        {
            const auto w = static_cast<float> (juce::jmax (3.0, size * 0.07 * ppm));
            g.setColour (juce::Colour (0xff121214));
            g.drawLine (stand, w);
            g.setColour (ambient.withAlpha (0.35f)); // reflexo no tubo
            g.drawLine (stand.getStartX() - w * 0.2f, stand.getStartY(), stand.getEndX() - w * 0.2f, stand.getEndY(), juce::jmax (0.7f, w * 0.18f));
        }

        const double dx = ear.x - at.x, dy = ear.y - at.y, len = std::sqrt (dx * dx + dy * dy);
        const Vec3 forward = len < 0.05 ? Vec3 { 0, 1, 0 } : Vec3 { dx / len, dy / len, 0 };
        const Vec3 side { -forward.y, forward.x, 0 }, up { 0, 0, 1 };
        const double hw = size * 0.31, hd = size * 0.27, hh = size * 0.5;
        const auto corner = [&] (double s, double f, double u) { return at + side * (s * hw) + forward * (f * hd) + up * (u * hh); };
        const bool hot = hover == Target::source || dragging == Target::source;
        const float push = kick();
        // Caixa preta fosca; a luz do lugar tinge as faces e risca de leve as quinas.
        const auto light = ambient.withMultipliedBrightness (1.2f);
        const auto body = juce::Colour (0xff1d1d20).interpolatedWith (light, 0.10f).interpolatedWith (accent(), hot ? 0.18f : 0.0f);

        const auto drawFace = [&] (Vec3 n, const std::vector<Vec3>& c, float bright) {
            if ((camera.eye - (c[0] + c[2]) * 0.5).dot (n) <= 0.0)
                return false;
            const auto p = camera.polygon (c);
            const auto b = p.getBounds();
            const auto tone = body.withMultipliedBrightness (bright);
            g.setGradientFill (juce::ColourGradient (tone.brighter (0.22f), b.getTopLeft(), tone.darker (0.55f), b.getBottomRight(), false));
            g.fillPath (p);
            g.setColour (light.withAlpha (hot ? 0.55f : 0.16f));
            g.strokePath (p, juce::PathStrokeType (hot ? 1.2f : 0.8f));
            return true;
        };
        drawFace (up, { corner (-1, -1, 1), corner (1, -1, 1), corner (1, 1, 1), corner (-1, 1, 1) }, 1.7f);
        drawFace (side, { corner (1, -1, -1), corner (1, 1, -1), corner (1, 1, 1), corner (1, -1, 1) }, 0.65f);
        drawFace (side * -1.0, { corner (-1, -1, -1), corner (-1, 1, -1), corner (-1, 1, 1), corner (-1, -1, 1) }, 0.65f);
        drawFace (forward * -1.0, { corner (-1, -1, -1), corner (1, -1, -1), corner (1, -1, 1), corner (-1, -1, 1) }, 0.8f);
        if (! drawFace (forward, { corner (-1, 1, -1), corner (1, 1, -1), corner (1, 1, 1), corner (-1, 1, 1) }, 1.0f))
            return;

        const auto disc = [&] (double centre, double radius) {
            std::vector<Vec3> c;
            for (int i = 0; i < 40; ++i)
            {
                const double a = juce::MathConstants<double>::twoPi * i / 40.0;
                c.push_back (at + forward * (hd * 1.01) + side * (std::cos (a) * radius * hw) + up * (centre * hh + std::sin (a) * radius * hw));
            }
            return camera.polygon (c);
        };
        const auto shaded = [&] (const juce::Path& p, juce::Colour high, juce::Colour low) { // claro em cima, escuro embaixo
            const auto b = p.getBounds();
            g.setGradientFill (juce::ColourGradient (high, b.getCentreX() - b.getWidth() * 0.2f, b.getY(), low, b.getCentreX() + b.getWidth() * 0.2f, b.getBottom(), false));
            g.fillPath (p);
        };
        const auto metal = juce::Colour (0xff55565a).interpolatedWith (light, 0.25f), black = juce::Colour (0xff070708);
        const auto shine = accent().interpolatedWith (juce::Colours::white, 0.5f);
        const double move = 0.03 * push;
        // Alto-falante de graves: aro, borda de borracha, cone fundo e calota.
        shaded (disc (-0.30, 0.80), metal.darker (0.2f), black);
        shaded (disc (-0.30, 0.755), black, metal.darker (1.1f));
        shaded (disc (-0.30, 0.62 + move), black.brighter (0.04f), juce::Colour (0xff3b3b3f).interpolatedWith (light, 0.15f).interpolatedWith (shine, 0.45f * push));
        shaded (disc (-0.30, 0.25 + move), juce::Colour (0xff4a4a4f).interpolatedWith (light, 0.2f).interpolatedWith (shine, 0.6f * push), black);
        // Corneta e domo de agudos.
        shaded (disc (0.60, 0.40), metal.darker (0.6f), black);
        shaded (disc (0.60, 0.30), black, metal.darker (0.9f));
        shaded (disc (0.60, 0.15), metal.brighter (0.3f).interpolatedWith (shine, 0.6f * push), black);
        // Luz de ligado.
        const auto led = camera.project (at + forward * (hd * 1.01) + side * (0.78 * hw) + up * (-0.90 * hh));
        const auto dot = juce::jmax (1.2f, static_cast<float> (size * ppm * 0.009));
        g.setColour (accent().brighter (0.3f));
        g.fillEllipse (led.x - dot, led.y - dot, 2 * dot, 2 * dot);
    }

    // O ouvinte de costas, na altura dos ouvidos do modelo.
    void paintListener (juce::Graphics& g)
    {
        const auto at = scene.listener();
        // Perto da câmera a figura some aos poucos; na frente da caixa, deixa a caixa aparecer.
        float solid = photo::listenerVisibility (camera, at);
        if (solid < 0.02f)
            return;
        if (camera.depth (at) < camera.depth (scene.source()) && silhouette (at, 0.24, 0.2, 1.4).contains (camera.project (scene.source())))
            solid *= 0.62f;
        const auto k = static_cast<float> (juce::jmax (60.0, camera.pixelsPerMetre (at)));
        paintShadow (g, at, 0.42, solid);
        const auto ear = camera.project (at);
        const auto reach = static_cast<float> (at.z / 1.5); // em sala baixa, encurta para os pés tocarem o chão
        const auto& figure = listener.image (ambient);
        const float unit = k / ListenerSprite::density;

        // A figura já reduzida para o tamanho da tela; a cada quadro só se desloca.
        const float px = static_cast<float> (scale);
        const int w = juce::jmax (1, juce::roundToInt (static_cast<float> (figure.getWidth()) * unit * px)), h = juce::jmax (1, juce::roundToInt (static_cast<float> (figure.getHeight()) * unit * reach * px));
        if (figureLight != ambient || sized.getWidth() != w || sized.getHeight() != h)
        {
            figureLight = ambient;
            sized = figure.rescaled (w, h, juce::Graphics::highResamplingQuality);
        }
        const bool hot = hover == Target::listener || dragging == Target::listener;
        const auto place = juce::AffineTransform::scale (1.0f / px).translated (ear.x + ListenerSprite::left * k, ear.y + ListenerSprite::top * k * reach);
        g.setOpacity (solid);
        g.drawImageTransformed (sized, place);
        if (hot)
        {
            g.setColour (accent().interpolatedWith (juce::Colours::white, 0.4f).withAlpha (0.16f));
            g.drawImageTransformed (sized, place, true);
        }
    }

    //==============================================================================
    // O que se pode mudar, sempre à vista: linhas de medida com alças, e superfícies que se clicam.
    struct Handle
    {
        Vec3 from, to, at, axis; // linha de medida, ponto da alça e para onde a medida cresce
        juce::Rectangle<float> box;
        double place = 0.5; // onde a alça ficou na linha
    };

    static int dimensionOf (Target t)
    {
        switch (t)
        {
            case Target::widthTag: return GeometryParams::width;
            case Target::lengthTag: return GeometryParams::length;
            case Target::heightTag: return GeometryParams::height;
            case Target::none: case Target::source: case Target::listener:
            case Target::walls: case Target::floor: case Target::ceiling: break;
        }
        return -1;
    }

    juce::Rectangle<float> silhouette (Vec3 at, double halfWidth, double above, double below) const
    {
        if (camera.depth (at) < 0.8)
            return {};
        const auto c = camera.project (at);
        const auto k = static_cast<float> (camera.pixelsPerMetre (at));
        return { c.x - static_cast<float> (halfWidth) * k, c.y - static_cast<float> (above) * k, static_cast<float> (2.0 * halfWidth) * k, static_cast<float> (above + below) * k };
    }

    // As linhas ficam na profundidade em que a sala tem um bom tamanho na tela; cada alça procura
    // na sua linha um lugar que não cubra a caixa, o ouvinte nem outra alça.
    void placeHandles()
    {
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        const double near = camera.eye.y - 1.2, slice = juce::jlimit (0.0, juce::jmin (L, near), camera.eye.y - camera.focal * W / 600.0);
        const double deep = juce::jmin (L, near);
        const std::array<double, 3> kept { handles[0].place, handles[1].place, handles[2].place };
        handles[GeometryParams::width] = { { 0, slice, 0 }, { W, slice, 0 }, {}, { 1, 0, 0 }, {}, kept[0] };
        handles[GeometryParams::length] = { { W, 0, 0 }, { W, deep, 0 }, {}, { 0, 1, 0 }, {}, kept[1] };
        handles[GeometryParams::height] = { { 0, slice, 0 }, { 0, slice, H }, {}, { 0, 0, 1 }, {}, kept[2] };

        const auto s = scene.source(), l = scene.listener();
        const double box = camera.depth (s) < 0.8 ? 0.9 : speakerSize (camera.pixelsPerMetre (s));
        std::vector<juce::Rectangle<float>> busy { silhouette (s, box * 0.4, box * 0.9, box * 0.6), listenerIsYou() ? youTag() : silhouette (l, 0.3, 0.45, l.z) };
        const auto free = getLocalBounds().withTrimmedRight (covered).toFloat().withTrimmedTop (228.0f).withTrimmedBottom (184.0f).reduced (82.0f, 0.0f);
        for (std::size_t i = 0; i < handles.size(); ++i)
        {
            auto& h = handles[i];
            const bool held = dimensionOf (dragging) == static_cast<int> (i); // na mão, não muda de lugar
            const double before = h.place;
            const bool upright = h.axis.z > 0.5;
            const auto size = upright ? juce::Rectangle<float> (88.0f, 36.0f) : juce::Rectangle<float> (112.0f, 26.0f);
            float best = 1.0e9f;
            for (double t : { 0.5, 0.62, 0.38, 0.74, 0.26, 0.86, 0.14 })
            {
                const auto at = h.from + (h.to - h.from) * t;
                if (! camera.inFront (at) || (held && std::abs (t - before) > 1.0e-6))
                    continue;
                const auto spot = camera.project (at);
                const auto r = size.withCentre (spot).constrainedWithin (free);
                float cost = r.getCentre().getDistanceFrom (spot) * 4.0f + static_cast<float> (std::abs (t - 0.5)) * 60.0f;
                for (const auto& b : busy)
                {
                    const auto both = b.getIntersection (r.expanded (6.0f));
                    cost += both.getWidth() * both.getHeight();
                }
                if (cost < best)
                {
                    best = cost;
                    h.at = at;
                    h.box = r;
                    h.place = t;
                }
            }
            busy.push_back (h.box);
        }
    }

    void paintSurfaces (juce::Graphics& g) const
    {
        const bool menu = selected != Target::none;
        for (const auto& f : faces())
        {
            const bool lit = f.target == (menu ? selected : hover);
            if (lit)
            {
                const auto shape = outline (f, camera.eye.y);
                g.setColour (accent().withAlpha (menu ? 0.26f : 0.16f));
                g.fillPath (shape);
                g.setColour (accent().interpolatedWith (juce::Colours::white, 0.4f).withAlpha (0.9f));
                g.strokePath (shape, juce::PathStrokeType (2.0f));
            }
            else if (editing)
            {
                g.setColour (accent().interpolatedWith (juce::Colours::white, 0.3f).withAlpha (0.2f));
                g.strokePath (outline (f), juce::PathStrokeType (1.0f));
            }
        }
    }

    // Recorta a linha ao retângulo e diz quais pontas sobraram; falso se ela passa toda por fora.
    static bool keepInside (juce::Line<float>& line, juce::Rectangle<float> r, bool& startSeen, bool& endSeen)
    {
        const auto a = line.getStart(), d = line.getEnd() - a;
        float t0 = 0.0f, t1 = 1.0f;
        const auto cut = [&] (float speed, float room) { // speed * t <= room
            if (std::abs (speed) < 1.0e-6f)
                return room >= 0.0f;
            if (speed > 0.0f)
                t1 = juce::jmin (t1, room / speed);
            else
                t0 = juce::jmax (t0, room / speed);
            return t0 < t1;
        };
        if (! (cut (-d.x, a.x - r.getX()) && cut (d.x, r.getRight() - a.x) && cut (-d.y, a.y - r.getY()) && cut (d.y, r.getBottom() - a.y)))
            return false;
        startSeen = t0 <= 0.0f;
        endSeen = t1 >= 1.0f;
        line = { a + d * t0, a + d * t1 };
        return true;
    }

    // Ponta de seta em p, apontando para d.
    static void arrowHead (juce::Graphics& g, juce::Point<float> p, juce::Point<float> d, float size)
    {
        const juce::Point<float> n (-d.y, d.x);
        juce::Path path;
        path.addTriangle (p + d * size, p + n * (size * 0.8f), p - n * (size * 0.8f));
        g.fillPath (path);
    }

    void paintHandles (juce::Graphics& g) const
    {
        // As linhas não passam por cima do título, da planta nem da barra de baixo.
        const auto free = getLocalBounds().withTrimmedRight (covered).toFloat().withTrimmedTop (cornerWidth > 0 ? 274.0f : 226.0f).withTrimmedBottom (180.0f) - offset();
        const juce::String names[] { "W ", "L ", "H " };
        const Target targets[] { Target::widthTag, Target::lengthTag, Target::heightTag };
        for (std::size_t i = 0; i < handles.size(); ++i)
        {
            const auto& h = handles[i];
            if (h.box.isEmpty())
                continue;
            const bool hot = hover == targets[i] || dragging == targets[i];
            juce::Line<float> line;
            bool startSeen = true, endSeen = true;
            if (camera.line (h.from, h.to, line) && keepInside (line, free, startSeen, endSeen))
            {
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.drawLine (line, 3.4f);
                g.setColour (juce::Colours::white.withAlpha (hot ? 1.0f : 0.6f));
                g.drawLine (line, hot ? 2.2f : 1.4f);
                const auto d = (line.getEnd() - line.getStart()) / juce::jmax (1.0f, line.getLength());
                if (line.getLength() > 40.0f)
                {
                    if (endSeen)
                        arrowHead (g, line.getEnd() - d * 8.0f, d, 8.0f);
                    if (startSeen)
                        arrowHead (g, line.getStart() + d * 8.0f, d * -1.0f, 8.0f);
                }
            }
            const auto r = h.box;
            const float corner = 13.0f;
            g.setColour (hot ? accent().interpolatedWith (juce::Colours::black, 0.45f) : juce::Colour (0xe0101014));
            g.fillRoundedRectangle (r, corner);
            g.setColour (hot ? juce::Colours::white : accent().interpolatedWith (juce::Colours::white, 0.25f));
            g.drawRoundedRectangle (r.reduced (0.7f), corner, hot ? 2.0f : 1.4f);
            const auto c = r.getCentre();
            if (h.axis.z > 0.5)
            {
                arrowHead (g, { c.x, r.getY() + 9.0f }, { 0.0f, -1.0f }, 5.0f);
                arrowHead (g, { c.x, r.getBottom() - 9.0f }, { 0.0f, 1.0f }, 5.0f);
            }
            else
            {
                // Na direção em que a linha corre na tela.
                auto d = camera.project (h.at + h.axis * 0.05) - camera.project (h.at - h.axis * 0.05);
                d /= juce::jmax (1.0e-4f, d.getDistanceFromOrigin()) * (d.x < 0.0f ? -1.0f : 1.0f);
                arrowHead (g, { r.getX() + 14.0f, c.y }, d * -1.0f, 6.0f);
                arrowHead (g, { r.getRight() - 14.0f, c.y }, d, 6.0f);
            }
            g.setColour (juce::Colours::white);
            g.setFont (skin::smallCaps (12.5f, 0.03f));
            const double size = GeometryParams::dimension (scene.p, static_cast<int> (i));
            g.drawText (names[i] + juce::String (size, size < 9.995 ? 2 : 1) + " m", r, juce::Justification::centred);
        }

        if (listenerIsYou())
        {
            const auto r = youTag();
            const bool hot = hover == Target::listener || dragging == Target::listener;
            g.setColour (hot ? accent().interpolatedWith (juce::Colours::black, 0.45f) : juce::Colour (0xe0101014));
            g.fillRoundedRectangle (r, 17.0f);
            g.setColour (juce::Colours::white);
            g.setFont (skin::smallCaps (12.0f, 0.06f));
            g.drawText ("YOU ARE HERE", r.withTrimmedLeft (38.0f), juce::Justification::centredLeft);
        }

        // Caixa e ouvinte: um botão de mover sobre cada um.
        for (auto t : { Target::source, Target::listener })
        {
            const auto c = badge (t);
            if (c.y < -500.0f)
                continue;
            const bool hot = hover == t || dragging == t;
            const float r = hot ? 16.0f : 14.0f;
            g.setColour (hot ? accent().interpolatedWith (juce::Colours::black, 0.35f) : juce::Colour (0xe0101014));
            g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
            g.setColour (hot ? juce::Colours::white : accent().interpolatedWith (juce::Colours::white, 0.25f));
            g.drawEllipse (c.x - r, c.y - r, 2 * r, 2 * r, 1.6f);
            for (const auto& d : { juce::Point<float> (1, 0), juce::Point<float> (-1, 0), juce::Point<float> (0, 1), juce::Point<float> (0, -1) })
            {
                g.drawLine ({ c, c + d * 5.0f }, 1.4f);
                arrowHead (g, c + d * 5.0f, d, 4.5f);
            }
        }
    }

    // Sala pequena: o ouvinte está no lugar da câmera. No lugar da figura, uma etiqueta que se arrasta.
    bool listenerIsYou() const { return photo::listenerVisibility (camera, scene.listener()) < 0.4f; }

    juce::Rectangle<float> youTag() const
    {
        const auto area = (getLocalBounds().withTrimmedRight (covered).withTrimmedBottom (184).toFloat() - offset()).reduced (12.0f, 0.0f);
        const auto c = camera.toCamera (scene.listener());
        const float across = static_cast<float> (juce::jlimit (-1.0, 1.0, c.x / juce::jmax (0.8, std::abs (c.z))));
        return juce::Rectangle<float> (156.0f, 34.0f).withCentre ({ area.getCentreX() + across * area.getWidth() * 0.35f, area.getBottom() - 19.0f }).constrainedWithin (area);
    }

    juce::Point<float> badge (Target t) const
    {
        if (t == Target::listener && listenerIsYou())
        {
            const auto r = youTag();
            return { r.getX() + 18.0f, r.getCentreY() };
        }
        const auto at = t == Target::source ? scene.source() : scene.listener();
        if (camera.depth (at) < 0.8)
            return { 0.0f, -1000.0f };
        const double ppm = camera.pixelsPerMetre (at);
        const double up = t == Target::source ? speakerSize (ppm) * 0.56 * ppm : 0.17 * juce::jmax (60.0, ppm);
        return camera.project (at).translated (0.0f, -static_cast<float> (up) - 20.0f);
    }

    // Ao passar o mouse: o que aquilo faz.
    void paintHoverLabel (juce::Graphics& g) const
    {
        if (hover == Target::none || selected != Target::none || bypassed)
            return;
        const auto text = isSurface (hover) ? (hover == Target::walls ? "Click to change wall material" : (hover == Target::floor ? "Click to change floor material" : (hasOpenSky (*arena) ? openSkyHint : "Click to change ceiling material")))
                        : (dimensionOf (hover) >= 0 ? "Drag to resize" : "Drag to move");
        const auto font = juce::Font (juce::FontOptions (skin::sans(), 14.0f, juce::Font::bold));
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 26.0f;
        const auto area = getLocalBounds().withTrimmedRight (covered).toFloat().withTrimmedTop (60.0f).withTrimmedBottom (90.0f).reduced (8.0f);
        auto r = juce::Rectangle<float> (mouse.x + 16.0f, mouse.y + 20.0f, w, 28.0f).constrainedWithin (area);
        const float planBottom = static_cast<float> (cornerWidth) + 78.0f;
        if (cornerWidth > 0 && r.getRight() > area.getRight() - static_cast<float> (cornerWidth) - 10.0f && r.getY() < planBottom)
            r.setY (juce::jmax (mouse.y + 20.0f, planBottom)); // não passa por baixo da planta
        g.setColour (juce::Colour (0xf0101014));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (accent());
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);
        g.setColour (juce::Colours::white);
        g.setFont (font);
        g.drawText (text, r, juce::Justification::centred);
    }

    //==============================================================================
    // Nome do lugar, entrando da esquerda depois da troca. As letras ficam prontas em imagem;
    // cada linha entra no seu tempo.
    void paintTitle (juce::Graphics& g)
    {
        const float left = 88.0f;
        const float free = static_cast<float> (getWidth() - covered - cornerWidth) - left - 40.0f;
        const bool behind = camera.depth (scene.source()) < 0.8;
        const double rt = scene.midRt60();
        const auto dot = juce::String::fromUTF8 ("   \xc2\xb7   ");
        const auto facts = (scene.p.freeze ? juce::String ("FROZEN") : "RT60 " + juce::String (rt, rt < 9.995 ? 2 : 1) + " s") + dot
                         + "SLOW MOTION 1/" + juce::String (SoundMotion::slowMotion (scene)) + (behind ? dot + "SPEAKER BEHIND YOU: OPEN PLAN" : juce::String());
        const auto key = facts + arena->key + juce::String (skinIndex) + juce::String (covered + cornerWidth) + (bypassed ? "b" : "") + juce::String (scale);
        if (key != titleKey)
        {
            titleKey = key;
            title = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((free + 76.0f) * scale)), juce::roundToInt (150.0 * scale), true, juce::SoftwareImageType());
            juce::Graphics t (title);
            t.addTransform (juce::AffineTransform::translation (16.0f - left, -72.0f).scaled (static_cast<float> (scale)));
            drawTitle (t, left, free, facts);
        }
        // Faixas: contador, nome, frase e números.
        const std::pair<float, float> strips[] { { 0.0f, 26.0f }, { 26.0f, 95.0f }, { 95.0f, 123.0f }, { 123.0f, 150.0f } };
        const double delays[] { 0.0, 0.06, 0.18, 0.3 };
        juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::scale (static_cast<float> (1.0 / scale)));
        const int x = juce::roundToInt ((left - 16.0f) * scale), y = juce::roundToInt (72.0 * scale);
        for (std::size_t i = 0; i < 4; ++i)
        {
            const auto t = static_cast<float> (juce::jlimit (0.0, 1.0, (titleAge - delays[i]) / 0.45));
            const float e = 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
            if (e <= 0.0f)
                continue;
            juce::Graphics::ScopedSaveState line (g);
            const int y0 = juce::roundToInt (strips[i].first * scale), y1 = juce::roundToInt (strips[i].second * scale);
            g.reduceClipRegion (0, y + y0, frame.getWidth(), y1 - y0);
            g.setOpacity (e);
            g.drawImageAt (title, x - juce::roundToInt ((i == 1 ? 90.0f : 45.0f) * (1.0f - e) * scale), y);
        }

        if (bypassed)
        {
            g.addTransform (juce::AffineTransform::scale (static_cast<float> (scale)));
            g.setColour (juce::Colours::white.withAlpha (0.75f));
            g.setFont (skin::smallCaps (22.0f, 0.4f));
            g.drawText ("BYPASSED", getLocalBounds().withTrimmedRight (covered).toFloat().withSizeKeepingCentre (400.0f, 40.0f), juce::Justification::centred);
        }
    }

    void drawTitle (juce::Graphics& g, float left, float free, const juce::String& facts) const
    {
        const float dim = bypassed ? 0.4f : 1.0f;
        g.setColour (accent().withAlpha (dim));
        g.fillRect (left, 86.0f, 34.0f, 3.0f);
        g.setFont (skin::smallCaps (13.0f, 0.22f));
        g.drawText (juce::String (arenaIndex + 1) + " / " + juce::String (arenaCount), juce::Rectangle<float> (left + 44.0f, 78.0f, 120.0f, 18.0f), juce::Justification::centredLeft);

        const auto name = skinIndex == skin::tweed ? juce::String (arena->name) : skin::upper (arena->name);
        auto font = skin::titleFont (skinIndex, 66.0f);
        if (skinIndex == skin::estudio)
            font.setExtraKerningFactor (0.05f);
        const float wide = juce::GlyphArrangement::getStringWidth (font, name);
        if (wide > free)
            font.setHeight (66.0f * free / wide);
        // Sombra larga e macia atrás das letras, para ler sobre qualquer lugar.
        const auto line = juce::Rectangle<float> (left - 3.0f, 98.0f, free + 60.0f, 68.0f);
        g.setFont (font);
        for (float d : { 5.0f, 3.5f, 2.0f })
        {
            g.setColour (juce::Colours::black.withAlpha (0.30f));
            g.drawText (name, line.translated (d * 0.7f, d), juce::Justification::centredLeft, false);
        }
        g.setColour (juce::Colours::white.withAlpha (dim));
        g.drawText (name, line, juce::Justification::centredLeft, false);

        const auto row = [&] (const juce::String& text, juce::Rectangle<float> r, juce::Colour c) {
            g.setColour (juce::Colours::black.withAlpha (0.7f));
            g.drawText (text, r.translated (1.0f, 1.5f), juce::Justification::centredLeft);
            g.setColour (c);
            g.drawText (text, r, juce::Justification::centredLeft);
        };
        g.setFont (juce::Font (juce::FontOptions (skin::sans(), 19.0f, juce::Font::plain)));
        row (arena->tagline, { left, 168.0f, free, 24.0f }, juce::Colours::white.withAlpha (0.9f * dim));
        g.setFont (skin::smallCaps (11.0f, 0.12f));
        row (facts, { left, 199.0f, free, 16.0f }, accent().interpolatedWith (juce::Colours::white, 0.35f).withAlpha (dim));
    }

    //==============================================================================
    Target hitTarget (juce::Point<float> m) const
    {
        if (arena == nullptr)
            return Target::none;
        const auto local = m - offset();
        const auto s = scene.source(), l = scene.listener();
        const auto near = [&] (Vec3 at, double halfWidth, double above, double below) {
            if (camera.depth (at) < 0.8)
                return false;
            const auto c = camera.project (at);
            const double ppm = camera.pixelsPerMetre (at);
            return std::abs (local.x - c.x) < juce::jmax (18.0, halfWidth * ppm) && local.y > c.y - juce::jmax (18.0, above * ppm) && local.y < c.y + juce::jmax (18.0, below * ppm);
        };
        const double box = camera.depth (s) < 0.8 ? 0.95 : speakerSize (camera.pixelsPerMetre (s));
        const bool onSource = near (s, box * 0.38, box * 0.55, box * 0.7), onListener = listenerIsYou() ? youTag().contains (local) : near (l, 0.24, 0.2, l.z);
        for (auto t : { Target::source, Target::listener })
            if (badge (t).getDistanceFrom (local) < 18.0f)
                return t;
        for (std::size_t i = 0; i < handles.size(); ++i)
            if (handles[i].box.expanded (5.0f).contains (local))
                return std::array<Target, 3> { Target::widthTag, Target::lengthTag, Target::heightTag }[i];
        if (onListener && (! onSource || camera.depth (l) <= camera.depth (s)))
            return Target::listener;
        if (onSource)
            return Target::source;
        for (const auto& f : faces())
            if (outline (f, camera.eye.y).contains (local))
                return f.target;
        return Target::none;
    }

    void setHover (Target t)
    {
        if (t != Target::none) // o rótulo acompanha o mouse
        {
            dirty = true;
            repaint();
        }
        if (t == hover)
            return;
        hover = t;
        const int dim = dimensionOf (t);
        setMouseCursor (t == Target::source || t == Target::listener ? juce::MouseCursor::DraggingHandCursor
                        : dim == GeometryParams::width ? juce::MouseCursor::LeftRightResizeCursor
                        : dim >= 0 ? juce::MouseCursor::UpDownResizeCursor
                        : isSurface (t) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        dirty = true;
        repaint();
    }

    RoomScene scene, wanted; // na tela e a pedida
    const Arena *arena = nullptr, *wantedArena = nullptr;
    juce::SharedResourcePointer<ArenaPainter> painter;
    std::shared_ptr<BackgroundJob> job;
    int jobIndex = 0, wantedIndex = 0, arrivalDirection = 0;
    double waiting = 0.0;
    int arenaIndex = 0, arenaCount = 1, skinIndex = skin::oficina, covered = 0, hidden = 0, cornerWidth = 0;
    GeometryParams geometry;
    SoundMotion motion;
    ArenaCamera camera;
    double lookYaw = 0.0, lookPitch = 0.0;
    juce::Point<float> lean, leanTarget;
    float stage = 0.0f; // 0 = luz da casa, 1 = luz das ondas

    juce::Image background, frame, glow, previous, slideCopy, title;
    juce::String titleKey;
    std::vector<int> blurLine;
    std::vector<juce::uint16> glowLine;
    double scale = 1.0, time = 0.0, sinceFrame = 0.0, sinceChange = 1.0, lastBackCost = 0.0, lastFrameCost = 0.0;
    bool dirty = true, draft = false, arriving = false, again = false, againMoving = false, blend = false, everDrawn = false, sounding = false, bypassed = false, editing = false;

    Transition transition = Transition::none;
    double transitionTime = 0.0, titleAge = 0.0;
    int slideDirection = 1;

    Target hover = Target::none, dragging = Target::none, pressed = Target::none, selected = Target::none;
    std::array<Handle, 3> handles;
    ListenerSprite listener;
    juce::Image sized;
    juce::Colour ambient { juce::Colours::grey }, figureLight;
    juce::Point<float> mouse;
    bool grabbedTag = false;
    juce::Point<float> grabOffset;
    juce::Point<double> dragAxis;
    double grabHeight = 0.0, yawAtDown = 0.0, pitchAtDown = 0.0;
    Params dragStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomView)
};
} // namespace sala
