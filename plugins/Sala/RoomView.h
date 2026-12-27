#pragma once

// A cena: o cenário visto de dentro, com o som desenhado sobre ele.
// Fundo fotográfico pintado por ArenaPainter e guardado em imagem; a cada quadro entram a exposição, a poeira no ar,
// as ondas com brilho aditivo e os objetos renderizados: a fonte do som e a cabeça que ouve. As ondas saem de
// computeReflections(), a mesma conta que alimenta o som.

#include "ArenaPainter.h"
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
        const auto drawn = photo::staged (a, s.p, getWidth(), getHeight(), hidden);
        const bool newArena = wantedArena != &a, moved = needsBackground (drawn, wanted.p, ! movingMic() && ! photo::has (a));
        wanted.update (drawn, s.p);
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
            restage();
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

    // O que soa na sala: o desenho da fonte (ver sources). O anterior fica até o novo abrir.
    void setSource (const char* key)
    {
        if (juce::String (key) != sourceKey)
        {
            sourceKey = key;
            sourceReady = false;
        }
    }
    const juce::String& currentSource() const { return sourceKey; }
    bool isSourceReady() const { return sourceReady && micsReady(); }
    std::function<void (juce::Point<int>)> onSource;   // clique na fonte, sem arrastar
    std::function<void (int, juce::Point<int>)> onMic; // e num microfone (0, 1 ou 2)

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
        fetchObjects();
        sourceProp.tick (seconds);
        for (auto& m : micProps)
            m.tick (seconds);
        if (arena != nullptr)
            placeHandles(); // o mouse precisa delas mesmo antes do próximo quadro
        if (draft && ! ordered() && sinceChange > 0.18)
            order (false); // sossegou: agora o definitivo
        const auto k = static_cast<float> (1.0 - std::exp (-seconds * 3.0));
        stage += ((motion.pulses.empty() ? 0.0f : 1.0f) - stage) * k;
        lean += (leanTarget - lean) * k;

        // Em silêncio o lugar só respira: menos quadros, menos CPU.
        const bool lively = sounding || transition != Transition::none || titleAge < 1.2 || ordered() || sourceProp.isTurning() || std::any_of (micProps.begin(), micProps.end(), [] (const auto& m) { return m.isTurning(); }) || dragging != Target::none || lean.getDistanceFrom (leanTarget) > 0.4f || (stage > 0.02f && stage < 0.98f);
        sinceFrame += seconds;
        if (lively || sinceFrame > 0.062)
        {
            sinceFrame = 0.0;
            dirty = true;
            repaint (getLocalBounds().withTrimmedRight (covered));
        }
    }

    bool isAnimating() const { return sounding; }
    bool isReady() const { return background.isValid() && ! ordered() && ! draft && isSourceReady(); } // fundo definitivo na tela
    bool isChanging() const { return transition != Transition::none; }
    const SoundMotion& sound() const { return motion; }
    const ArenaCamera& currentCamera() const { return camera; }
    bool showsDraft() const { return draft; }
    double backgroundCost() const { return lastBackCost; } // ms
    double frameCost() const { return lastFrameCost; }     // ms

    juce::Point<float> sourcePoint() const { return sourceProp.body().getCentre() + offset(); }
    juce::Point<float> micPoint (int i) const { return micProps[static_cast<std::size_t> (i)].body().getCentre() + offset(); }
    juce::Point<float> micBadge (int i) const { return badge (micTarget (i)) + offset(); }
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
        {
            restage();
            order (background.isValid());
        }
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
        dragStart = scene;
        yawAtDown = lookYaw;
        pitchAtDown = lookPitch;
        if (isObject (dragging))
        {
            // Arrasta no plano da altura em que o objeto foi pego, sempre abaixo dos olhos.
            const auto at = placeOf (dragging);
            const double fromFloor = (camera.project ({ at.x, at.y, 0.0 }) + offset() - e.position).y / camera.pixelsPerMetre (at);
            grabHeight = juce::jlimit (0.0, juce::jmax (0.0, camera.eye.z - 0.6), fromFloor);
            grabOffset = camera.project ({ at.x, at.y, grabHeight }) + offset() - e.position;
            const int first = firstOf (dragging);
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
        if (isObject (dragging))
        {
            Vec3 w = camera.unproject (e.position + grabOffset - offset(), grabHeight);
            if (photo::has (*arena))
            {
                const auto f = photo::Stage (*arena, scene.p, getWidth(), getHeight(), hidden).fractions (w.x, w.y);
                w = { f.x * scene.actual.width, f.y * scene.actual.length, 0.0 };
            }
            else
                w.y = juce::jmin (camera.eye.y - 1.1, w.y); // nada passa por cima da câmera
            geometry.place (firstOf (dragging), scene.actual, w.x, w.y);
        }
        else if (const int dim = dimensionOf (dragging); dim >= 0)
        {
            const double start = GeometryParams::dimension (dragStart.actual, dim), drawn = GeometryParams::dimension (dragStart.p, dim);
            geometry.set (dim, juce::jlimit (2.0, GeometryParams::top (dim), start + start / drawn * (delta.x * dragAxis.x + delta.y * dragAxis.y)));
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
        if (isObject (was))
        {
            const int first = firstOf (was);
            geometry.end (first);
            geometry.end (first + 1);
            if (! e.mouseWasDraggedSinceMouseDown())
            {
                if (was == Target::source && onSource != nullptr)
                    onSource (e.position.roundToInt());
                if (micOf (was) >= 0 && onMic != nullptr)
                    onMic (micOf (was), e.position.roundToInt());
            }
            if (was == Target::mic1 && ! photo::has (*wantedArena)) // só agora a câmera segue o microfone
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
        if (isObject (t))
        {
            geometry.restore (firstOf (t));
            geometry.restore (firstOf (t) + 1);
        }
    }

private:
    enum class Target { none, source, mic1, mic2, mic3, widthTag, lengthTag, heightTag, walls, floor, ceiling };
    static constexpr std::array<Target, 3> surfaces { Target::walls, Target::floor, Target::ceiling };
    static bool isSurface (Target t) { return t == Target::walls || t == Target::floor || t == Target::ceiling; }
    static int micOf (Target t) { return t == Target::mic1 ? 0 : (t == Target::mic2 ? 1 : (t == Target::mic3 ? 2 : -1)); }
    static Target micTarget (int i) { return i == 0 ? Target::mic1 : (i == 1 ? Target::mic2 : Target::mic3); }
    static bool isObject (Target t) { return t == Target::source || micOf (t) >= 0; }
    static int firstOf (Target t) { return t == Target::source ? static_cast<int> (GeometryParams::sourceX) : GeometryParams::micX + 2 * micOf (t); }
    Vec3 placeOf (Target t) const { return t == Target::source ? scene.source() : scene.mic (micOf (t)); }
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
    bool ordered() const { return job != nullptr || again; }

    double bestScale (double physical) const
    {
        const double cap = std::sqrt (1.3e6 / juce::jmax (1.0, static_cast<double> (getWidth()) * getHeight()));
        return juce::jmax (0.5, juce::jmin (physical, cap));
    }

    // O que se vê mudou de largura: quem estava na beirada acompanha.
    void restage() { wanted.update (photo::staged (*wantedArena, wanted.actual, getWidth(), getHeight(), hidden), wanted.actual); }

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
        job->actual = wanted.actual;
        job->screen = getLocalBounds().toFloat();
        photo::aim (job->camera, *wantedArena, wanted.p, job->screen, lookYaw, lookPitch, hidden);
        job->overscan = overscan;
        job->scale = scale;
        job->quality = moving && lastBackCost > 40.0 ? 0.4 : 1.0;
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
            draft = ready->quality < 1.0;
            if (! draft)
                lastBackCost = ready->cost;
            scene.update (ready->p, ready->actual);
            if (! needsBackground (wanted.p, ready->p, ! movingMic() && ! photo::has (*wantedArena)))
                scene = wanted;
            dirty = true;
        }
        if (again)
        {
            again = false;
            order (againMoving);
        }
    }
    bool movingMic() const { return dragging == Target::mic1; }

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
        const float exposure = bypassed ? 0.38f : 1.0f - 0.12f * stage + 0.05f * motion.tail + 0.05f * motion.hit - 0.5f * static_cast<float> (waiting);
        light::drawShifted (frame, background, (overscan - shift.x) * scale, (overscan - shift.y) * scale, exposure);

        const auto camera2d = juce::AffineTransform::translation (shift).scaled (static_cast<float> (scale));
        const bool settled = transition != Transition::slide;
        {
            juce::Graphics g (frame);
            g.addTransform (camera2d);
            const auto view = camera.view (scene.p, getLocalBounds().toFloat().expanded (overscan), time, motion.tail, motion.hit);
            if (! bypassed)
                photo::paintLive (g, view, *arena);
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
            light::addGlow (frame, glow, 0.6f, glowLine);
        }

        juce::Graphics g (frame);
        g.addTransform (camera2d);
        placeHandles();
        if (! bypassed)
            paintSurfaces (g);
        if (! bypassed)
            paintWaves (g, false);
        paintRays (g);
        // De longe para perto.
        std::vector<Target> objects { Target::source };
        for (int i = 0; i < maxMics; ++i)
            if (micOn (scene.p, i))
                objects.push_back (micTarget (i));
        std::stable_sort (objects.begin(), objects.end(), [this] (Target a, Target b) { return camera.depth (placeOf (a)) > camera.depth (placeOf (b)); });
        for (auto t : objects)
            paintObject (g, propOf (t), placeOf (t), 1.0f, hover == t || dragging == t);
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
        return bounceColour (order);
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
        spot (scene.source(), 1.2, waveColour (0), 0.45f * kick());
        spot (scene.ear(), 0.7, waveColour (1), 0.22f * motion.arrival);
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
                if (r.order != 1 || r.echo)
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
            for (const auto& r : scene.shown)
            {
                const float a = scene.waveLevel (r, fade, pulse.level);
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
                        if (scene.p.openAir && f.target != Target::floor)
                            continue; // ar livre: só o chão
                        if (height < -1.0e-6 || height >= radius)
                            continue; // a imagem do outro lado deixa o mesmo rastro nesta superfície
                        addArc (path, f, d.dot (f.u), d.dot (f.v), std::sqrt (radius * radius - height * height));
                    }
                    if (path.isEmpty())
                        continue;
                    const float level = a * (ripple == 0 ? 1.0f : 0.34f / static_cast<float> (ripple));
                    const float width = soft ? (r.order == 0 ? 8.0f : 5.0f) : (r.order == 0 ? 2.4f : (r.order == 1 ? 2.1f : 1.7f)) - 0.7f * static_cast<float> (ripple);
                    g.setColour (waveColour (bouncesOf (r)).withAlpha (juce::jmin (1.0f, level * (soft ? 0.55f : 0.85f))));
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
        const bool handling = isObject (dragging) || isObject (hover);
        const float base = handling ? 0.55f : (editing ? 0.22f : 0.0f);
        for (const auto& r : scene.shown)
        {
            if (r.echo) // o caminho sai da sala
                continue;
            const auto level = static_cast<float> (scene.strength (r));
            if (base > 0.0f && r.order < 2)
            {
                const auto points = scene.rayPoints (r);
                for (std::size_t i = 1; i < points.size(); ++i)
                {
                    g.setColour (waveColour (static_cast<int> (i) - 1).withAlpha (base * (r.order == 0 ? 1.0f : 0.25f + 0.6f * level))); // muda de cor a cada batida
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
            // O pedaço de som que vai chegar ao microfone.
            for (const auto& q : motion.pulses)
            {
                const double t = SoundMotion::radiusOf (scene, q) / juce::jmax (0.01, scene.pathLength (r));
                if (t >= 1.0)
                    continue;
                const auto way = scene.rayPoints (r, juce::jmax (1.0e-6, t));
                const auto at = way.back();
                const auto colour = waveColour (static_cast<int> (way.size()) - 2);
                if (! camera.inFront (at))
                    continue;
                const auto c = camera.project (at);
                const float a = juce::jlimit (0.0f, 1.0f, (0.3f + 0.7f * level) * q.level), size = r.order == 0 ? 4.0f : 2.8f;
                g.setColour (colour.withAlpha (a * 0.45f));
                g.fillEllipse (c.x - size * 2.2f, c.y - size * 2.2f, size * 4.4f, size * 4.4f);
                g.setColour (colour.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (a));
                g.fillEllipse (c.x - size, c.y - size, 2 * size, 2 * size);
            }
        }
    }

    //==============================================================================
    // Objetos
    void fetchObjects()
    {
        if (! sourceReady && sourceKey.isNotEmpty())
            if (auto sheet = painter->object (sourceKey.toRawUTF8()))
            {
                sourceProp.setSheet (std::move (sheet));
                sourceReady = dirty = true;
            }
        for (int i = 0; i < maxMics; ++i)
        {
            auto& shown = micShown[static_cast<std::size_t> (i)];
            const int model = micOn (scene.p, i) ? micModelOf (scene.p, i) : -1;
            if (shown == model)
                continue;
            std::shared_ptr<const sprite::Sheet> sheet;
            if (model >= 0 && (sheet = painter->object (micInfo (model).key)) == nullptr)
                continue; // o anterior fica até este abrir
            micProps[static_cast<std::size_t> (i)].setSheet (std::move (sheet));
            shown = model;
            dirty = true;
        }
    }
    bool micsReady() const
    {
        for (int i = 0; i < maxMics; ++i)
            if (micShown[static_cast<std::size_t> (i)] != (micOn (scene.p, i) ? micModelOf (scene.p, i) : -1))
                return false;
        return true;
    }

    // Tamanho real, com um máximo para não tapar a sala. A fonte olha para o microfone 1; o par
    // do disco olha para a frente da sala e os outros microfones, para a fonte.
    void placeObjects()
    {
        const auto src = scene.source();
        const auto toward = [] (Vec3 d, Vec3 otherwise) { return d.length() < 0.05 ? otherwise : d; };
        const auto room = static_cast<float> (getWidth() - covered);
        sourceProp.place (camera, src, toward (scene.mic (0) - src, { 0, 1, 0 }), room * 0.5f);
        for (int i = 0; i < maxMics; ++i)
        {
            const auto at = scene.mic (i);
            micProps[static_cast<std::size_t> (i)].place (camera, at, micModelOf (scene.p, i) == discPair ? Vec3 { 0, -1, 0 } : toward (src - at, { 0, -1, 0 }), room * 0.35f);
        }
    }

    // Quanto o piso devolve do que está em pé sobre ele.
    float floorMirror() const
    {
        switch (scene.p.floor)
        {
            case glass: return 0.34f;
            case tile: return 0.24f;
            case wood: return 0.14f;
            case concrete: return 0.10f;
            default: return 0.0f;
        }
    }

    void paintObject (juce::Graphics& g, sprite::Prop& prop, Vec3 at, float opacity, bool hot)
    {
        const auto light = sprite::lightingAt (*arena, scene.p, { at.x, at.y, 0.0 }) * (bypassed ? 0.12f : 1.0f);
        prop.paint (g, light, static_cast<float> (scale), opacity, floorMirror(), hot ? accent().interpolatedWith (juce::Colours::white, 0.4f).withAlpha (0.14f) : juce::Colour());
    }

    sprite::Prop& propOf (Target t) { return t == Target::source ? sourceProp : micProps[static_cast<std::size_t> (micOf (t))]; }
    const sprite::Prop& propOf (Target t) const { return t == Target::source ? sourceProp : micProps[static_cast<std::size_t> (micOf (t))]; }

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
            case Target::none: case Target::source: case Target::mic1: case Target::mic2: case Target::mic3:
            case Target::walls: case Target::floor: case Target::ceiling: break;
        }
        return -1;
    }

    // As linhas ficam na profundidade em que a sala tem um bom tamanho na tela; cada alça procura
    // na sua linha um lugar que não cubra a fonte, um microfone nem outra alça.
    void placeHandles()
    {
        placeObjects();
        const double W = scene.p.width, L = scene.p.length, H = scene.p.height;
        const double near = camera.eye.y - 1.2, slice = juce::jlimit (0.0, juce::jmin (L, near), camera.eye.y - camera.focal * W / 600.0);
        const double deep = juce::jmin (L, near);
        const std::array<double, 3> kept { handles[0].place, handles[1].place, handles[2].place };
        handles[GeometryParams::width] = { { 0, slice, 0 }, { W, slice, 0 }, {}, { 1, 0, 0 }, {}, kept[0] };
        handles[GeometryParams::length] = { { W, 0, 0 }, { W, deep, 0 }, {}, { 0, 1, 0 }, {}, kept[1] };
        handles[GeometryParams::height] = { { 0, slice, 0 }, { 0, slice, H }, {}, { 0, 0, 1 }, {}, kept[2] };

        std::vector<juce::Rectangle<float>> busy { sourceProp.body() };
        for (const auto& m : micProps)
            busy.push_back (m.body());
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
                for (std::size_t b = 0; b < busy.size(); ++b) // sobre outro botão é pior que sobre um objeto
                {
                    const auto both = busy[b].getIntersection (r.expanded (6.0f));
                    cost += both.getWidth() * both.getHeight() * (b > micProps.size() ? 5.0f : 1.0f);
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
        const auto free = getLocalBounds().withTrimmedRight (covered).toFloat().withTrimmedTop (cornerWidth > 0 ? 274.0f : 244.0f).withTrimmedBottom (180.0f) - offset();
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
            const double size = GeometryParams::dimension (scene.actual, static_cast<int> (i));
            g.drawText (names[i] + juce::String (size, size < 9.995 ? 2 : 1) + " m", r, juce::Justification::centred);
        }

        // Fonte e microfones: um botão de mover sobre cada um.
        const bool several = micCount (scene.p) > 1;
        for (auto t : { Target::source, Target::mic1, Target::mic2, Target::mic3 })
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
            if (several && micOf (t) >= 0) // qual é qual
            {
                const auto tag = juce::Rectangle<float> (15.0f, 15.0f).withCentre (c.translated (r, -r * 0.7f));
                g.setColour (accent());
                g.fillEllipse (tag);
                g.setColour (juce::Colour (0xff101014));
                g.setFont (juce::Font (juce::FontOptions (skin::sans(), 11.0f, juce::Font::bold)));
                g.drawText (juce::String (micOf (t) + 1), tag, juce::Justification::centred, false);
            }
        }
    }

    juce::Point<float> badge (Target t) const
    {
        const auto body = propOf (t).body();
        if (body.isEmpty())
            return { 0.0f, -1000.0f };
        // Acima do objeto; objeto alto, por cima dele mesmo, sem entrar no título.
        return { body.getCentreX(), juce::jmax (body.getY() - 20.0f, 246.0f) };
    }

    // Ao passar o mouse: o que aquilo faz.
    void paintHoverLabel (juce::Graphics& g) const
    {
        if (hover == Target::none || selected != Target::none || bypassed)
            return;
        const auto text = isSurface (hover) ? (hover == Target::walls ? "Click to change wall material" : (hover == Target::floor ? "Click to change floor material" : (skyHint (*arena, scene.actual) != nullptr ? skyHint (*arena, scene.actual) : "Click to change ceiling material")))
                        : (dimensionOf (hover) >= 0 ? "Drag to resize" : "Drag to move, click to change");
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
        const double rt = scene.midRt60(), echoAfter = scene.actual.openAir ? realEcho() : 0.0;
        const auto dot = juce::String::fromUTF8 ("   \xc2\xb7   ");
        const auto facts = (scene.p.freeze ? juce::String ("FROZEN") : (scene.actual.openAir ? "ECHO AFTER " + juce::String (echoAfter, 2) : "RT60 " + juce::String (rt, rt < 9.995 ? 2 : 1)) + " s") + dot
                         + "SLOW MOTION 1/" + juce::String (SoundMotion::slowMotion (scene));
        const auto key = facts + arena->key + juce::String (skinIndex) + juce::String (covered + cornerWidth) + (bypassed ? "b" : "") + juce::String (scale);
        if (key != titleKey)
        {
            titleKey = key;
            title = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((free + 76.0f) * scale)), juce::roundToInt (170.0 * scale), true, juce::SoftwareImageType());
            juce::Graphics t (title);
            t.addTransform (juce::AffineTransform::translation (16.0f - left, -72.0f).scaled (static_cast<float> (scale)));
            drawTitle (t, left, free, facts);
        }
        // Faixas: contador, nome, frase e números.
        const std::pair<float, float> strips[] { { 0.0f, 26.0f }, { 26.0f, 95.0f }, { 95.0f, 123.0f }, { 123.0f, 170.0f } };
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

    double realEcho() const
    {
        RoomScene real;
        real.update (scene.actual);
        return real.mainEcho();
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

        // Quantas vezes o som já bateu, por cor.
        float x = left;
        const auto key = [&] (const juce::String& text, int bounces) {
            g.setColour (juce::Colours::black.withAlpha (0.55f * dim));
            g.fillEllipse (x - 1.0f, 222.0f, 12.0f, 12.0f);
            g.setColour (waveColour (bounces).withAlpha (dim));
            g.fillEllipse (x + 0.5f, 223.5f, 9.0f, 9.0f);
            row (text, { x + 15.0f, 220.0f, 90.0f, 16.0f }, juce::Colours::white.withAlpha (0.85f * dim));
            x += 15.0f + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 16.0f;
        };
        key ("DIRECT", 0);
        key ("1 BOUNCE", 1);
        key ("2", 2);
        key ("3", 3);
    }

    //==============================================================================
    Target hitTarget (juce::Point<float> m) const
    {
        if (arena == nullptr)
            return Target::none;
        const auto local = m - offset();
        const std::array<Target, 4> objects { Target::source, Target::mic1, Target::mic2, Target::mic3 };
        for (auto t : objects)
            if (badge (t).getDistanceFrom (local) < 18.0f)
                return t;
        for (std::size_t i = 0; i < handles.size(); ++i)
            if (handles[i].box.expanded (5.0f).contains (local))
                return std::array<Target, 3> { Target::widthTag, Target::lengthTag, Target::heightTag }[i];
        auto nearest = Target::none;
        for (auto t : objects)
            if (propOf (t).body().contains (local) && (nearest == Target::none || camera.depth (placeOf (t)) <= camera.depth (placeOf (nearest))))
                nearest = t;
        if (nearest != Target::none)
            return nearest;
        for (const auto& f : faces())
            if (outline (f, camera.eye.y).contains (local))
                return f.target;
        return Target::none;
    }

    // Os raios são os do microfone em que se mexe; sem nenhum, os do principal.
    void look (int mic)
    {
        const int now = juce::jmax (0, mic);
        for (auto* s : { &scene, &wanted })
            if (s->focus != now)
            {
                s->focus = now;
                s->update (s->p, s->actual);
            }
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
        look (micOf (dragging == Target::none ? t : dragging));
        const int dim = dimensionOf (t);
        setMouseCursor (isObject (t) ? juce::MouseCursor::DraggingHandCursor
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
    sprite::Prop sourceProp;
    std::array<sprite::Prop, maxMics> micProps;
    std::array<int, maxMics> micShown { -1, -1, -1 };
    juce::String sourceKey;
    bool sourceReady = false;
    juce::Point<float> mouse;
    juce::Point<float> grabOffset;
    juce::Point<double> dragAxis;
    double grabHeight = 0.0, yawAtDown = 0.0, pitchAtDown = 0.0;
    RoomScene dragStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RoomView)
};
} // namespace sala
