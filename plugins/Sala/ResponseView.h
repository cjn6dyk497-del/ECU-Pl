#pragma once

// Gráficos da Sala: resposta no tempo (direto, reflexões, cauda, repetições) e reverberação por banda.

#include "RoomScene.h"

namespace sala
{
struct PlotColours
{
    juce::Colour screen, grid, text, bright, accent;

    static PlotColours forSkin (int s)
    {
        const auto& p = skin::palette (s);
        const juce::uint32 screens[skin::numSkins] { 0xff12100e, 0xff0d0f11, 0xff17100d };
        return { juce::Colour (screens[juce::jlimit (0, skin::numSkins - 1, s)]), juce::Colours::white.withAlpha (0.08f),
                 juce::Colour (0xffa79c8e), juce::Colour (0xfff2ebdf), p.accent };
    }

    static juce::Colour direct() { return bounceColour (0); }
    static juce::Colour early() { return juce::Colour (0xff7fd8ff); }
    static juce::Colour tail() { return juce::Colour (0xff5b8fd6); }
    static juce::Colour echo() { return juce::Colour (0xff5fd9a5); }
};

//==============================================================================
// Eixo do tempo comprimido: as reflexões (milissegundos) e a cauda (segundos) cabem juntas.
class ResponseView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ResponseView()
    {
        setOpaque (true);
        setTooltip ("What reaches the listener over time: direct sound, reflections coloured by how many times they bounced, tail and delay repeats.");
    }

    void setSkin (int s)
    {
        skinIndex = s;
        repaint();
    }

    void setScene (const RoomScene& s)
    {
        scene = s;
        const double rt = scene.midRt60();
        double end = scene.p.preDelay * 0.001 + rt;
        if (scene.p.delayOn && scene.p.delayLevel > -35.9f)
            end = juce::jmax (end, SalaDef::delaySeconds (scene.p) * 3.3);
        for (const auto& r : scene.reflections)
            if (r.echo && r.gain > 0.01)
                end = juce::jmax (end, scene.p.preDelay * 0.001 + scene.gapOf (r));
        topDb = juce::jmax (6.0, scene.p.late > -35.9f ? tailStartDb (scene.p) + scene.p.late + 2.0 : 0.0);
        span = juce::jlimit (0.3, 30.0, end * 1.1);
        repaint();
    }

    void setPlayheads (std::vector<std::pair<double, float>> heads)
    {
        if (heads.empty() && playheads.empty())
            return;
        playheads = std::move (heads);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = PlotColours::forSkin (skinIndex);
        g.fillAll (c.screen);
        auto area = getLocalBounds().toFloat();
        plot = area.withTrimmedLeft (44).withTrimmedRight (16).withTrimmedTop (30).withTrimmedBottom (22);

        paintLegend (g, c);

        // Grades.
        g.setFont (skin::smallCaps (10.0f, 0.02f));
        for (int db : { 0, -20, -40, -60 })
        {
            const float y = yOf (db);
            g.setColour (c.grid);
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
            g.setColour (c.text);
            g.drawText (db == 0 ? juce::String ("0 dB") : juce::String (db), juce::Rectangle<float> (plot.getX() - 42.0f, y - 7.0f, 36.0f, 14.0f), juce::Justification::centredRight);
        }
        float lastLabel = -100.0f;
        for (double t : { 0.0, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0 })
        {
            const float x = xOf (t);
            if (t > span)
                break;
            g.setColour (c.grid);
            g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
            if (x - lastLabel < 46.0f || x > plot.getRight() - 12.0f)
                continue;
            lastLabel = x;
            g.setColour (c.text);
            const auto text = t < 1.0 ? juce::String (juce::roundToInt (t * 1000.0)) + (t > 0.0 ? " ms" : "") : juce::String (juce::roundToInt (t)) + " s";
            g.drawText (text, juce::Rectangle<float> (x - 30.0f, plot.getBottom() + 4.0f, 60.0f, 14.0f), juce::Justification::centred);
        }

        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (plot.expanded (3.0f, 4.0f).toNearestInt());
        const auto& p = scene.p;
        const double pre = p.preDelay * 0.001;

        if (p.late > -35.9f)
            paintTail (g, pre);
        for (const auto& r : scene.reflections)
        {
            const float fader = r.echo ? p.late : p.early;
            if (r.order == 0 || fader < -35.9f)
                continue;
            const double t = pre + scene.gapOf (r);
            bar (g, t, 20.0 * std::log10 (juce::jmax (1.0e-6, r.gain)) + fader,
                 bounceColour (bouncesOf (r)).withMultipliedAlpha (r.order < 3 || r.echo ? 1.0f : 0.8f), r.order == 1 ? 2.4f : 1.5f, heat (t));
        }
        if (p.delayOn && p.delayLevel > -35.9f)
        {
            const double step = SalaDef::delaySeconds (p), loss = 20.0 * std::log10 (juce::jmax (0.001, p.feedback * 0.01));
            for (int n = 1; n < 200; ++n)
            {
                const double level = p.delayLevel + (n - 1) * loss;
                if (level < -62.0 || step * n > span)
                    break;
                bar (g, step * n, level, PlotColours::echo().withMultipliedAlpha (p.pingPong && n % 2 == 0 ? 0.6f : 1.0f), 3.2f, 0.0f);
            }
        }
        bar (g, 0.0, 0.0, PlotColours::direct(), 3.2f, heat (0.0));

        for (const auto& [t, a] : playheads)
        {
            const float x = xOf (t);
            g.setColour (juce::Colours::white.withAlpha (0.55f * a));
            g.drawLine (x, plot.getY(), x, plot.getBottom(), 1.4f);
        }
    }

private:
    float xOf (double t) const
    {
        constexpr double knee = 0.02; // até ~20 ms quase linear, depois logarítmico
        return plot.getX() + plot.getWidth() * static_cast<float> (std::log1p (juce::jmax (0.0, t) / knee) / std::log1p (span / knee));
    }
    float yOf (double db) const { return plot.getY() + plot.getHeight() * static_cast<float> (juce::jlimit (0.0, 1.0, (topDb - db) / (topDb + 60.0))); }

    // Quanto a barra está sendo "tocada" pelo pulso em câmera lenta.
    float heat (double t) const
    {
        float h = 0.0f;
        const float x = xOf (t);
        for (const auto& [head, a] : playheads)
        {
            const float d = xOf (head) - x;
            if (d >= 0.0f && d < 40.0f)
                h = juce::jmax (h, a * (1.0f - d / 40.0f));
        }
        return h;
    }

    void bar (juce::Graphics& g, double t, double db, juce::Colour colour, float width, float hot) const
    {
        if (db < -60.0)
            return;
        const float x = xOf (t), y = yOf (db);
        if (hot > 0.02f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f * hot));
            g.fillRect (juce::Rectangle<float> (x - width * 1.6f, y - 2.0f, width * 3.2f, plot.getBottom() - y + 2.0f));
        }
        g.setColour (colour.interpolatedWith (juce::Colours::white, 0.7f * hot));
        g.fillRect (juce::Rectangle<float> (x - width * 0.5f, y, width, plot.getBottom() - y));
        g.fillEllipse (x - width * 0.9f, y - width * 0.9f, width * 1.8f, width * 1.8f);
    }

    void paintTail (juce::Graphics& g, double pre) const
    {
        const auto& p = scene.p;
        const double rt = juce::jmax (0.02, scene.midRt60());
        const double start = tailStartDb (p) + p.late;
        const double rise = juce::jmax (0.003, scene.reflections.empty() ? 0.01 : scene.gapOf (scene.reflections[juce::jmin<std::size_t> (6, scene.reflections.size() - 1)]));
        const double end = p.freeze ? span : juce::jlimit (pre, span, pre + juce::jmax (0.0, start + 60.0) / 60.0 * rt);
        juce::Path line;
        for (int i = 0; i <= 120; ++i)
        {
            const double x = i / 120.0;
            const double t = pre + (end - pre) * x * x;
            const double u = t - pre;
            const double fall = p.freeze ? 0.0 : 60.0 * u / rt;
            const double fadeIn = 20.0 * std::log10 (juce::jmax (1.0e-4, 1.0 - std::exp (-3.0 * u / rise)));
            const juce::Point<float> pt (xOf (t), yOf (start - fall + fadeIn));
            if (i == 0)
                line.startNewSubPath (pt);
            else
                line.lineTo (pt);
        }
        auto fill = line;
        fill.lineTo (xOf (end), plot.getBottom());
        fill.lineTo (xOf (pre), plot.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (PlotColours::tail().withAlpha (0.55f), 0.0f, plot.getY(), PlotColours::tail().withAlpha (0.10f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (PlotColours::tail().brighter (0.3f));
        g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
    }

    // Título e legenda na mesma linha; se a letra do sistema for larga, o título encurta.
    void paintLegend (juce::Graphics& g, const PlotColours& c) const
    {
        std::vector<std::pair<const char*, juce::Colour>> items { { "DIRECT", PlotColours::direct() }, { "1", bounceColour (1) }, { "2", bounceColour (2) }, { "3", bounceColour (3) }, { "TAIL", PlotColours::tail() } };
        if (scene.p.delayOn)
            items.push_back ({ "DELAY", PlotColours::echo() });
        const auto font = skin::smallCaps (10.0f, 0.1f);
        const auto titleFont = skin::smallCaps (10.5f, 0.2f);
        const auto count = static_cast<float> (items.size());
        float words = 0.0f, gap = 0.0f;
        for (const auto& item : items)
            words += juce::GlyphArrangement::getStringWidth (font, item.first);
        for (const char* title : { "TIME RESPONSE", "TIME", "" })
        {
            const float used = *title != 0 ? juce::GlyphArrangement::getStringWidth (titleFont, title) + 12.0f : 0.0f;
            gap = juce::jmin (32.0f, (static_cast<float> (getWidth()) - 30.0f - used - words) / count);
            if (gap < 22.0f && *title != 0)
                continue;
            g.setColour (c.text);
            g.setFont (titleFont);
            g.drawText (title, 14, 8, 200, 14, juce::Justification::centredLeft);
            break;
        }
        g.setFont (font);
        float x = static_cast<float> (getWidth()) - 16.0f + gap - 14.0f - words - gap * count;
        for (const auto& [name, colour] : items)
        {
            g.setColour (colour);
            g.fillRoundedRectangle (x, 11.0f, 9.0f, 9.0f, 2.0f);
            g.setColour (c.text);
            g.drawText (name, juce::Rectangle<float> (x + 14.0f, 8.0f, 80.0f, 15.0f), juce::Justification::centredLeft);
            x += gap + juce::GlyphArrangement::getStringWidth (font, name);
        }
    }

    RoomScene scene;
    double span = 1.0, topDb = 6.0;
    juce::Rectangle<float> plot;
    std::vector<std::pair<double, float>> playheads;
    int skinIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResponseView)
};

//==============================================================================
// Tempo de queda de 125 Hz a 4 kHz.
class BandView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    BandView()
    {
        setOpaque (true);
        setTooltip ("Reverb time (RT60) per band: how long each range takes to fall by 60 dB in this room.");
    }

    void setSkin (int s)
    {
        skinIndex = s;
        repaint();
    }

    void setScene (const RoomScene& s)
    {
        rt60 = s.rt60;
        frozen = s.p.freeze;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = PlotColours::forSkin (skinIndex);
        g.fillAll (c.screen);
        auto area = getLocalBounds().toFloat();
        g.setColour (c.text);
        g.setFont (skin::smallCaps (10.5f, 0.2f));
        g.drawText ("RT60 BY BAND", 14, 8, 180, 14, juce::Justification::centredLeft);
        g.drawText (frozen ? "FROZEN" : "SECONDS", getWidth() - 114, 8, 100, 14, juce::Justification::centredRight);

        const auto plot = area.withTrimmedLeft (14).withTrimmedRight (14).withTrimmedTop (44).withTrimmedBottom (22);
        const double top = juce::jmax (0.05, *std::max_element (rt60.begin(), rt60.end()));
        static const char* names[numBands] { "125", "250", "500", "1k", "2k", "4k" };
        const float cell = plot.getWidth() / static_cast<float> (numBands);
        for (int b = 0; b < numBands; ++b)
        {
            const double t = rt60[static_cast<std::size_t> (b)];
            auto column = juce::Rectangle<float> (plot.getX() + cell * static_cast<float> (b), plot.getY(), cell, plot.getHeight());
            const float h = juce::jmax (2.0f, plot.getHeight() * static_cast<float> (t / top));
            const auto r = column.withSizeKeepingCentre (cell * 0.56f, plot.getHeight()).withTrimmedTop (plot.getHeight() - h);
            const auto colour = c.accent.interpolatedWith (PlotColours::early(), static_cast<float> (b) / (numBands - 1));
            g.setGradientFill (juce::ColourGradient (colour, 0.0f, plot.getY(), colour.withMultipliedBrightness (0.45f), 0.0f, plot.getBottom(), false));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (c.bright);
            g.setFont (skin::smallCaps (11.0f, 0.0f));
            g.drawText (juce::String (t, t < 9.995 ? 2 : 1), juce::Rectangle<float> (column.getX(), r.getY() - 16.0f, cell, 14.0f), juce::Justification::centred);
            g.setColour (c.text);
            g.setFont (skin::smallCaps (10.0f, 0.02f));
            g.drawText (names[b], juce::Rectangle<float> (column.getX(), plot.getBottom() + 4.0f, cell, 14.0f), juce::Justification::centred);
        }
    }

private:
    std::array<double, numBands> rt60 {};
    bool frozen = false;
    int skinIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandView)
};
} // namespace sala
