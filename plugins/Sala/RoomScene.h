#pragma once

// Dados e geometria comuns à cena, à planta e aos gráficos da Sala.

#include <juce_audio_processors/juce_audio_processors.h>

#include "../../common/ui/Skin.h"
#include "Arena.h"
#include "RoomEngine.h"
#include "SalaDef.h"

namespace sala
{
// O que os desenhos precisam; recalculado só quando um parâmetro muda.
struct RoomScene
{
    Params p;      // as medidas desenhadas; na planta e nos gráficos, as próprias
    Params actual; // as que soam
    int focus = 0; // de que microfone são as reflexões
    std::vector<Reflection> reflections, shown;
    std::array<double, numBands> rt60 {};

    void update (const Params& params)
    {
        update (params, params);
    }
    void update (const Params& drawn, const Params& real)
    {
        p = drawn;
        actual = real;
        if (! micOn (p, focus))
            focus = 0;
        reflections = computeReflections (p, 3, focus);
        rt60 = computeRt60 (actual);

        // Na sala só entram as mais fortes de cada ordem, para as linhas não taparem o lugar.
        shown.clear();
        for (int order = 0; order <= 3; ++order)
        {
            std::vector<const Reflection*> same;
            for (const auto& r : reflections)
                if (r.order == order && ! (r.echo && order == 1)) // a margem devolve quase nada
                    same.push_back (&r);
            const auto most = juce::jmin (same.size(), static_cast<std::size_t> (order < 2 ? 6 : (order == 2 ? (p.openAir ? 3 : 6) : 3)));
            std::partial_sort (same.begin(), same.begin() + static_cast<std::ptrdiff_t> (most), same.end(), [] (const auto* a, const auto* b) { return a->gain > b->gain; });
            for (std::size_t i = 0; i < most; ++i)
                shown.push_back (*same[i]);
        }
    }

    double midRt60() const { return 0.5 * (rt60[2] + rt60[3]); }
    double volume() const { return static_cast<double> (p.width) * p.length * p.height; }
    double diagonal() const { return Vec3 { p.width, p.length, p.height }.length(); }
    // Atraso da reflexão em relação ao som direto, em segundos.
    double gapOf (const Reflection& r) const { return reflections.empty() ? 0.0 : juce::jmax (0.0, r.delay - reflections.front().delay); }
    // Ar livre: quando volta o eco mais forte, em segundos.
    double mainEcho() const
    {
        const Reflection* best = nullptr;
        for (const auto& r : reflections)
            if (r.echo && r.order == 2 && (best == nullptr || r.gain > best->gain))
                best = &r;
        return best == nullptr ? 0.0 : gapOf (*best);
    }
    double firstReflection() const { return reflections.size() < 2 ? 0.0 : gapOf (reflections[1]); }

    Vec3 source() const
    {
        const auto q = sourcePosition (p);
        return { q.x, q.y, q.z };
    }
    Vec3 mic (int i) const
    {
        const auto q = micPosition (p, i);
        return { q.x, q.y, q.z };
    }
    Vec3 ear() const { return mic (focus); }
    static Vec3 positionOf (const Reflection& r) { return { r.x, r.y, r.z }; }
    double pathLength (const Reflection& r) const { return (positionOf (r) - ear()).length(); }

    // Força da frente de onda depois das batidas, sem a perda por distância: 1 = parede perfeita.
    double strength (const Reflection& r) const
    {
        const auto& d = reflections.front();
        return juce::jlimit (0.0, 1.0, r.gain * juce::jmax (0.5, pathLength (r)) / juce::jmax (1.0e-9, d.gain * juce::jmax (0.5, pathLength (d))));
    }

    // Quanto a onda aparece no desenho: cada batida tira um pouco, sem sumir antes da hora.
    float waveLevel (const Reflection& r, float fade, float level) const
    {
        static constexpr float share[] { 1.0f, 0.95f, 0.80f, 0.66f };
        if (r.echo) // chega muito depois, quando a primeira onda já se foi
            return level * (r.order == 2 ? 0.75f : 0.5f);
        return fade * static_cast<float> (std::pow (strength (r), 0.45)) * share[juce::jlimit (0, 3, r.order)];
    }

    static double fold (double v, double size)
    {
        double m = std::fmod (v, 2.0 * size);
        if (m < 0.0)
            m += 2.0 * size;
        return m > size ? 2.0 * size - m : m;
    }
    Vec3 foldIntoRoom (Vec3 w) const { return { fold (w.x, p.width), fold (w.y, p.length), fold (w.z, p.height) }; }

    // Caminho da reflexão: a reta da fonte-imagem até o microfone, dobrada para dentro da sala.
    std::vector<Vec3> rayPoints (const Reflection& r, double fraction = 1.0) const
    {
        const auto a = positionOf (r), b = ear();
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
        addCuts (a.x, b.x, p.width);
        addCuts (a.y, b.y, p.length);
        addCuts (a.z, b.z, p.height);
        std::sort (cuts.begin(), cuts.end());
        std::vector<Vec3> points;
        for (double t : cuts)
            points.push_back (foldIntoRoom (a + (b - a) * t));
        return points;
    }
};

// A cor do som conta as batidas: o direto, a primeira reflexão, a segunda e assim por diante.
// Vale para a sala, a planta e o gráfico no tempo.
constexpr int lastBounce = 4;
inline juce::Colour bounceColour (int bounces)
{
    static const juce::uint32 colours[lastBounce + 1] { 0xfffff6e0, 0xffffd21f, 0xffff6b35, 0xfff03fa8, 0xff8f7bff };
    return juce::Colour (colours[juce::jlimit (0, lastBounce, bounces)]);
}
// No ar livre a ordem 1 é a margem; o primeiro eco das encostas também bateu uma vez só.
inline int bouncesOf (const Reflection& r) { return r.echo && r.order > 1 ? r.order - 1 : r.order; }

inline juce::Colour materialColour (int m)
{
    static const juce::uint32 colours[numMaterials] { 0xff8d9092, 0xffa8553f, 0xffb27a42, 0xff86c4d6, 0xffd3dcd8,
                                                      0xffcbbca3, 0xff80506a, 0xff9c2f3c, 0xff4b525c };
    return juce::Colour (colours[juce::jlimit (0, static_cast<int> (numMaterials) - 1, m)]);
}

// Um pulso de som andando em câmera lenta.
struct Pulse
{
    double age;
    float level;
};

// Os pulsos em andamento e a luz que eles deixam. Vale para a cena e para a planta.
class SoundMotion
{
public:
    static constexpr std::size_t maxPulses = 4;

    void ping (float level)
    {
        if (pulses.size() >= maxPulses)
            pulses.erase (pulses.begin());
        pulses.push_back ({ 0.0, juce::jlimit (0.25f, 1.0f, level) });
        hit = juce::jmax (hit, level);
    }

    // tailLevel é o RMS da cauda no motor. Devolve falso quando nada mais se move.
    bool tick (const RoomScene& scene, double seconds, float tailLevel)
    {
        for (auto& pulse : pulses)
        {
            // Cada chegada ao microfone o acende e, aos poucos, acende a cauda.
            const double before = radiusOf (scene, pulse);
            pulse.age += seconds;
            const double after = radiusOf (scene, pulse);
            for (const auto& r : scene.reflections)
            {
                const double d = scene.pathLength (r);
                if (d > before && d <= after)
                {
                    const auto force = static_cast<float> (scene.strength (r)) * pulse.level;
                    arrival = juce::jmin (1.0f, arrival + force * (r.order == 0 ? 0.9f : 0.35f));
                    pingTail = juce::jmin (0.7f, pingTail + force * 0.05f);
                }
            }
        }
        pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [&] (const Pulse& q) { return radiusOf (scene, q) > endRadius (scene); }), pulses.end());

        const auto dt = static_cast<float> (seconds);
        hit *= std::exp (-dt * 5.5f);
        arrival *= std::exp (-dt * 5.0f);
        pingTail *= std::exp (-dt / static_cast<float> (juce::jlimit (0.3, 2.0, scene.midRt60() * 0.6)));
        const float db = juce::Decibels::gainToDecibels (tailLevel, -100.0f);
        const float target = juce::jmax (pingTail, juce::jlimit (0.0f, 1.0f, (db + 62.0f) / 50.0f));
        tail += (target - tail) * (1.0f - std::exp (-dt * (target > tail ? 14.0f : 5.0f)));
        if (tail < 0.004f)
            tail = 0.0f;
        if (hit < 0.01f)
            hit = 0.0f;
        return ! pulses.empty() || tail > 0.0f || hit > 0.0f || arrival > 0.01f;
    }

    // Vezes mais lento que o real, para a onda levar cerca de 1,5 s para cruzar a sala.
    static int slowMotion (const RoomScene& scene)
    {
        const double wanted = 1.5 * speedOfSound / juce::jmax (1.0, scene.diagonal());
        int best = 10;
        for (int f : { 5, 10, 20, 50, 100, 200 })
            if (std::abs (std::log (f / wanted)) < std::abs (std::log (best / wanted)))
                best = f;
        return best;
    }
    static double radiusOf (const RoomScene& scene, const Pulse& q) { return q.age / slowMotion (scene) * speedOfSound; }
    static double endRadius (const RoomScene& scene)
    {
        double end = 2.4 * scene.diagonal();
        for (const auto& r : scene.shown)
            if (r.echo) // até o eco passar por quem ouve
                end = juce::jmax (end, scene.pathLength (r) + 0.6 * scene.diagonal());
        return end;
    }
    static float fadeOf (const RoomScene& scene, const Pulse& q)
    {
        const double t = radiusOf (scene, q) / endRadius (scene);
        return q.level * static_cast<float> (juce::jlimit (0.0, 1.0, 1.35 * std::exp (-1.6 * t) * (1.0 - t * t * t)));
    }

    // Tempo real (segundos desde o som direto no microfone) de cada pulso, com a força restante.
    std::vector<std::pair<double, float>> playheads (const RoomScene& scene) const
    {
        std::vector<std::pair<double, float>> out;
        if (scene.reflections.empty())
            return out;
        const double direct = scene.pathLength (scene.reflections.front());
        for (const auto& q : pulses)
            if (radiusOf (scene, q) >= direct)
                out.push_back ({ (radiusOf (scene, q) - direct) / speedOfSound, fadeOf (scene, q) });
        return out;
    }

    std::vector<Pulse> pulses;
    float tail = 0.0f, hit = 0.0f, arrival = 0.0f; // luz da cauda, do ataque e da chegada ao microfone

private:
    float pingTail = 0.0f;
};

// Trechos do círculo (cu, cv, r) dentro do retângulo 0..lenU x 0..lenV, com as pontas exatas.
// emit (ânguloInicial, ânguloFinal)
template <typename Emit>
void arcsInside (double cu, double cv, double r, double lenU, double lenV, Emit&& emit)
{
    const double pi = juce::MathConstants<double>::pi;
    std::array<double, 9> cuts {};
    std::size_t n = 0;
    cuts[n++] = -pi;
    for (double edge : { 0.0, lenU })
    {
        const double c = (edge - cu) / r;
        if (std::abs (c) < 1.0)
        {
            cuts[n++] = std::acos (c);
            cuts[n++] = -std::acos (c);
        }
    }
    for (double edge : { 0.0, lenV })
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
        if (a1 - a0 > 1.0e-5 && u >= 0.0 && u <= lenU && v >= 0.0 && v <= lenV)
            emit (a0, a1);
    }
}

// Os parâmetros de geometria, com gestos para o DAW gravar automação.
class GeometryParams
{
public:
    enum Id { width = 0, length, height, sourceX, sourceY, micX, micY, mic2X, mic2Y, mic3X, mic3Y, numIds };

    explicit GeometryParams (juce::AudioProcessorValueTreeState& state)
    {
        static const char* ids[numIds] { "width", "length", "height", "sourcex", "sourcey", "listenerx", "listenery", "mic2x", "mic2y", "mic3x", "mic3y" };
        for (std::size_t i = 0; i < attachments.size(); ++i)
        {
            const auto* param = state.getParameter (ids[i]);
            home[i] = param->convertFrom0to1 (param->getDefaultValue());
            attachments[i] = std::make_unique<juce::ParameterAttachment> (*state.getParameter (ids[i]), [] (float) {});
        }
    }

    void begin (int id) { at (id).beginGesture(); }
    void set (int id, double v) { at (id).setValueAsPartOfGesture (static_cast<float> (v)); }
    void end (int id) { at (id).endGesture(); }
    void restore (int id) { at (id).setValueAsCompleteGesture (home[static_cast<std::size_t> (id)]); }

    static double top (int id) { return id == width ? 40.0 : (id == length ? 60.0 : 20.0); }
    static double dimension (const Params& p, int id) { return id == width ? p.width : (id == length ? p.length : p.height); }

    // Posição em metros, do par que começa em "first" (sourceX, micX, mic2X ou mic3X); o motor também não deixa chegar a menos de 20 cm da parede.
    void place (int first, const Params& p, double x, double y)
    {
        set (first, juce::jlimit (0.2, p.width - 0.2, x) / p.width);
        set (first + 1, juce::jlimit (0.2, p.length - 0.2, y) / p.length);
    }

private:
    juce::ParameterAttachment& at (int id) { return *attachments[static_cast<std::size_t> (id)]; }
    std::array<std::unique_ptr<juce::ParameterAttachment>, numIds> attachments;
    std::array<float, numIds> home {};
};
} // namespace sala
