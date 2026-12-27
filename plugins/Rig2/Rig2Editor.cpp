#include "Rig2Editor.h"

#include "Rig2Presets.h"
#include "Rig2Widgets.h"

using namespace rig2::ui;
namespace art = rig2::art;

namespace
{
constexpr int W = Rig2Editor::logicalWidth, H = Rig2Editor::logicalHeight;
constexpr int headerH = 50, sceneH = 454, stripH = 56, deckH = H - headerH - sceneH - stripH;
enum Page { compPage = 0, pedalPage, ampPage, cabPage, roomPage, boardPage };

const juce::Identifier pageProperty { "page" };
const juce::Identifier hintProperty { "hintSeen" };

constexpr std::array<const char*, 5> headHints { "Warm, mid-forward", "Big, bright cleans", "Crunch with bite", "Tight high gain", "Touch-sensitive" };
constexpr std::array<const char*, 5> cabHints { "Closed, full mids", "Closed, deep lows", "Open and airy", "Small and woody", "Fast and bright" };
constexpr std::array<const char*, 4> micHints { "Punchy, up front", "Dark and smooth", "Detailed", "Warm and open" };

const juce::StringArray& voicingsOf (int unit)
{
    static const auto lists = [] {
        std::array<juce::StringArray, rig2::numUnits> out;
        for (std::size_t u = 0; u < out.size(); ++u)
            if (const auto& spec = rig2::unitInfo()[u].specs->front(); juce::String (spec.id) == "mode")
                out[u] = spec.choiceList();
        return out;
    }();
    return lists[static_cast<std::size_t> (unit)];
}

// Uma frase para cada versão, na mesma ordem da lista.
const char* voicingHint (int unit, int mode)
{
    static const std::map<int, std::array<const char*, 6>> hints {
        { rig2::comp, { "Slow and musical", "Fast, grabs every note", "Squash and sustain", "Gentle tube glue", "Only stops the peaks", "" } },
        { rig2::fuzz, { "Aggressive, cuts through", "Round and warm", "Octave up, ripped", "Huge, endless sustain", "Chokes when you stop", "Thin and nasal, 1960s" } },
        { rig2::drive, { "Almost transparent", "Mid push, singing", "More gain, thicker", "Drive with clean behind", "Small amp turned up", "Clean volume push" } },
        { rig2::doubler, { "Studio double", "Wider and looser", "Moves like a chorus", "Very close, subtle", "Two sloppy players", "Second one comes late" } },
        { rig2::echo, { "Warm, gets darker", "Dark and soft", "Clean repeats", "Jumps left and right", "Three tape heads", "Plays backwards" } },
        { rig2::spring, { "Short and bright", "Classic tank", "Long and dark", "Big splashy drip", "Deep and slow", "Loose, rattling tank" } },
        { rig2::dist, { "Tight and direct", "Sharp, cuts the mix", "Thick lows, soft top", "Low and high, no mids", "Amp on ten", "Wave folds, metallic" } },
        { rig2::mod, { "Two voices, wide", "Thick, string machine", "Jet sweep", "Swirling notches", "Pitch wobble", "Spinning speaker" } },
        { rig2::trem, { "Soft old amp pulse", "Dirty tube pulse", "Lows and highs swap", "On and off", "Left to right", "Swells, then cuts" } },
        { rig2::wah, { "Opens when you dig in", "Closes when you dig in", "Moves by itself", "Parked wah", "Says vowels", "Synth bass filter" } },
        { rig2::octave, { "One octave down", "One and two down", "Old fuzz octave up", "Down and up, chords ok", "A fifth up, chords ok", "Twelve-string" } },
        { rig2::ambience, { "Dense and bright", "Big and smooth", "Tail climbs an octave", "Notes fade in, no pick", "Full, then cuts", "Almost never ends" } },
    };
    const auto it = hints.find (unit);
    return it != hints.end() ? it->second[static_cast<std::size_t> (juce::jlimit (0, 5, mode))] : "";
}

const art::Piece* pieceOf (int unit)
{
    const juce::String key (rig2::unitInfo()[static_cast<std::size_t> (unit)].key);
    for (const auto& p : art::pedalPieces)
        if (key == p.key)
            return &p;
    return nullptr;
}

// Cor das letras impressas em cada pedal.
juce::Colour inkOf (int unit)
{
    switch (unit)
    {
        case rig2::fuzz: return juce::Colour (0xff1c130a);
        case rig2::doubler: return juce::Colour (0xffe4eee6);
        case rig2::echo: return juce::Colour (0xff2c2118);
        case rig2::spring: return juce::Colour (0xfff6ead6);
        case rig2::trem: return juce::Colour (0xff10201a);
        case rig2::octave: return juce::Colour (0xff17161a);
        case rig2::ambience: return juce::Colour (0xff0c1c2c);
        case rig2::mod: return juce::Colour (0xffeef2f6);
        default: return juce::Colour (0xfff0e6cf);
    }
}

// Quantos parâmetros vêm antes dos botões: a versão e, em alguns, o andamento.
std::size_t knobsStart (int unit) { return juce::String ((*rig2::unitInfo()[static_cast<std::size_t> (unit)].specs)[1].id) == "sync" ? 2 : 1; }
int pageOf (int unit) { return unit == rig2::comp ? compPage : (unit == rig2::amp ? ampPage : pedalPage); }

void brushed (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom)
{
    g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bottom, 0.0f, r.getBottom(), false));
    g.fillRect (r);
    juce::Random rnd (5);
    for (float y = r.getY(); y < r.getBottom(); y += 1.5f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.010f + rnd.nextFloat() * 0.020f));
        g.drawHorizontalLine (static_cast<int> (y), r.getX(), r.getRight());
    }
}

void tweedCloth (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base)
{
    juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (r.toNearestInt());
    g.fillAll (base);
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 5.0f)
    {
        g.setColour (juce::Colour (0x33704a1e));
        g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.6f);
        g.setColour (juce::Colour (0x18ffffff));
        g.drawLine (x + 2.5f, r.getBottom(), x + 2.5f + r.getHeight(), r.getY(), 1.0f);
    }
}

// Superfícies de cada layout: madeira de oficina, aço de rack ou tecido de combo.
void surface (juce::Graphics& g, juce::Rectangle<float> r, int s, bool bar)
{
    if (s == estudio)
        brushed (g, r, juce::Colour (bar ? 0xff33363a : 0xff24262a), juce::Colour (bar ? 0xff1b1d1f : 0xff131416));
    else if (s == oficina)
    {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (r.toNearestInt());
        paintWood (g, r.expanded (14.0f, 10.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (bar ? 0.62f : 0.34f), 0.0f, r.getY(), juce::Colours::black.withAlpha (bar ? 0.74f : 0.58f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
    }
    else if (bar)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a1d18), 0.0f, r.getY(), juce::Colour (0xff1d0f0c), 0.0f, r.getBottom(), false));
        g.fillRect (r);
    }
    else
    {
        tweedCloth (g, r, juce::Colour (0xffbd9c62));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.18f), 0.0f, r.getY(), juce::Colours::black.withAlpha (0.42f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
    }
    g.setColour ((s == estudio ? juce::Colours::white : gold).withAlpha (0.30f));
    g.fillRect (r.withHeight (1.0f));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (r.withTop (r.getBottom() - 1.5f));
}

void sharp (juce::Graphics& g)
{
    g.setOpacity (1.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
}

//==============================================================================
// Tudo o que decide o desenho da cena.
struct Stage
{
    int place = 0, head = 0, cab = 0, mic = 0;
    float position = 0.3f, distance = 4.0f;
    bool cabOn = true, ampOn = true, compOn = false;
    rig2::Chain board; // os pedais montados, na ordem do sinal
    std::array<bool, rig2::numUnits> lit {};

    bool operator== (const Stage& o) const
    {
        return place == o.place && head == o.head && cab == o.cab && mic == o.mic && position == o.position && distance == o.distance
               && cabOn == o.cabOn && ampOn == o.ampOn && compOn == o.compOn && board == o.board && lit == o.lit;
    }

    static Stage read (const juce::AudioProcessorValueTreeState& s, const rig2::Chain& chain)
    {
        Stage t;
        t.place = choiceOf (s, "room_place");
        t.head = choiceOf (s, "amp_head");
        t.cab = choiceOf (s, "amp_cab");
        t.mic = choiceOf (s, "amp_mic");
        t.position = valueOf (s, "amp_micpos") * 0.01f;
        t.distance = valueOf (s, "amp_micdist");
        t.cabOn = isOn (s, "amp_cabon");
        t.ampOn = isOn (s, "amp_on");
        t.compOn = isOn (s, "punho_on");
        for (int u : chain)
            if (rig2::isPedal (u))
            {
                t.board.push_back (u);
                t.lit[static_cast<std::size_t> (u)] = isOn (s, rig2::onId (u));
            }
        return t;
    }
};

const art::SceneInfo* sceneOf (int place)
{
    const juce::String key (rig2::places()[static_cast<std::size_t> (juce::jlimit (0, 3, place))].key);
    for (const auto& s : art::scenes)
        if (key == s.key)
            return &s;
    return nullptr;
}

// Onde o microfone da foto vai parar: anda pelo cone (posição) e se afasta da caixa (distância).
struct MicPose
{
    juce::Rectangle<float> area;
    juce::Point<float> foot;
    float footRadius = 0.0f;
};
MicPose micPose (const art::SceneInfo& info, const Stage& t)
{
    static constexpr float coneX[] { -0.176f, -0.176f, -0.17f, 0.0f, -0.145f }, coneZ = 0.5f;
    static constexpr float startY[] { -0.045f, -0.080f, -0.080f, -0.080f };
    static constexpr float footX[] { 0.262f, 0.0f, 0.0f, 0.0f }, footY[] { -0.507f, -0.080f, -0.170f, -0.190f };
    const auto m = static_cast<std::size_t> (t.mic);
    const art::Projection see (info.camera, static_cast<float> (sceneH));
    const float away = juce::jlimit (0.0f, 0.55f, (t.distance - 1.0f) * 0.01f), dx = coneX[t.cab] + 0.176f + 0.12f * t.position;
    float k0 = 1.0f, k1 = 1.0f;
    const auto p0 = see (-0.176f, startY[m], coneZ, &k0), p1 = see (-0.176f + dx, startY[m] - away, coneZ, &k1);
    const float scale = k1 / k0;
    const auto box = art::rect (info.mics[m]);
    MicPose pose;
    pose.area = { p1.x + (box.getX() - p0.x) * scale, p1.y + (box.getY() - p0.y) * scale, box.getWidth() * scale, box.getHeight() * scale };
    float k2 = 1.0f;
    pose.foot = see (-0.176f + dx + footX[m], footY[m] - away, 0.0f, &k2);
    pose.footRadius = 0.115f * k2;
    return pose;
}

// A pedaleira da foto tem oito lugares; menos pedais ficam no meio.
int firstSlot (int pedals) { return (rig2::maxPedals - pedals) / 2; }

// O recorte de um lugar na foto, entre as duas divisas (que seguem a perspectiva).
juce::Path slotShape (const art::Board& b, int slot)
{
    const float top = b.region.y, bottom = b.region.y + b.region.h;
    const auto edge = [&] (int i, float y) {
        const auto& front = b.edges[static_cast<std::size_t> (2 * i)];
        const auto& back = b.edges[static_cast<std::size_t> (2 * i + 1)];
        return juce::Point<float> (front.x + (back.x - front.x) * (y - front.y) / (back.y - front.y), y);
    };
    juce::Path p;
    p.startNewSubPath (edge (slot, top));
    p.lineTo (edge (slot + 1, top));
    p.lineTo (edge (slot + 1, bottom));
    p.lineTo (edge (slot, bottom));
    p.closeSubPath();
    return p;
}

// Onde clicar: o corpo do pedal naquele lugar.
juce::Rectangle<float> slotArea (const art::Board& b, int slot)
{
    const auto i = static_cast<std::size_t> (2 * slot);
    const auto &front = b.feet[i], &back = b.feet[i + 1];
    const float w = std::abs (b.edges[i + 2].x - b.edges[i].x) * 0.94f;
    return juce::Rectangle<float> (w, front.y - back.y + 6.0f).withCentre ({ 0.5f * (front.x + back.x), 0.5f * (front.y + back.y) });
}

void paintStage (juce::Graphics& g, art::Store& store, const Stage& t)
{
    const auto* info = sceneOf (t.place);
    if (info == nullptr)
    {
        g.fillAll (juce::Colour (0xff15151a));
        return;
    }
    const juce::String key (info->key);
    const juce::Rectangle<float> all (0.0f, 0.0f, 1280.0f, static_cast<float> (sceneH));
    sharp (g);
    g.drawImage (store.photo (key), all);

    // O que está desligado: a mesma foto, com as luzes apagadas.
    const auto patch = [&] (const juce::String& name, const art::Box& whole, juce::Rectangle<float> part) {
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (part.getSmallestIntegerContainer());
        sharp (g);
        g.drawImage (store.photo (name), art::rect (whole));
    };
    if (! t.compOn)
        patch (key + "_rack_off", info->rackOff, art::rect (info->rackOff));
    for (int i = 0; i < static_cast<int> (t.board.size()); ++i)
    {
        const int unit = t.board[static_cast<std::size_t> (i)], slot = firstSlot (static_cast<int> (t.board.size())) + i;
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (slotShape (info->board, slot));
        sharp (g);
        g.drawImage (store.photo (key + "_placa_" + rig2::unitInfo()[static_cast<std::size_t> (unit)].key), art::rect (info->board.region));
        if (! t.lit[static_cast<std::size_t> (unit)])
        {
            const auto* piece = pieceOf (unit);
            const auto s = static_cast<std::size_t> (2 * slot);
            const auto& at = info->board.lights[s + (piece != nullptr && piece->width > 0.11f ? 1 : 0)];
            const float metre = std::abs (info->board.edges[s + 2].x - info->board.edges[s].x) / 0.110f;
            const auto lamp = juce::Rectangle<float> (0.0115f * metre, 0.0095f * metre).withCentre (juce::Point<float> (at.x, at.y));
            g.setColour (juce::Colour (0xff8d8780)); // aro de metal
            g.fillEllipse (lamp);
            g.setColour (juce::Colour (0xff4d1f1b)); // lente vermelha apagada
            g.fillEllipse (lamp.reduced (0.0017f * metre));
        }
    }

    const auto layer = [&] (const juce::String& name, juce::Rectangle<float> to, float shade) {
        const auto& image = store.cutout (name);
        if (! image.isValid())
            return;
        sharp (g);
        g.drawImage (image, to);
        if (shade > 0.0f) // desligado: mais escuro
        {
            g.setColour (juce::Colours::black.withAlpha (shade));
            g.drawImage (image, to, juce::RectanglePlacement::stretchToFit, true);
        }
    };
    const auto cab = static_cast<std::size_t> (t.cab), head = static_cast<std::size_t> (t.head), mic = static_cast<std::size_t> (t.mic);
    layer (key + "_caixa_" + art::cabKeys[cab], art::rect (info->cabs[cab]), t.cabOn && t.ampOn ? 0.0f : 0.40f);
    layer (key + "_cabeca_" + art::headKeys[head], art::rect (info->heads[head]), t.ampOn ? 0.0f : 0.50f);
    if (t.cabOn)
    {
        const auto pose = micPose (*info, t);
        const auto shadow = juce::Rectangle<float> (3.4f * pose.footRadius, 1.5f * pose.footRadius).withCentre (pose.foot);
        juce::ColourGradient soft (juce::Colours::black.withAlpha (0.55f), 0.0f, 0.0f, juce::Colours::transparentBlack, 1.0f, 0.0f, true);
        juce::Graphics::ScopedSaveState saved (g);
        g.addTransform (juce::AffineTransform::scale (shadow.getWidth() * 0.5f, shadow.getHeight() * 0.5f).translated (shadow.getCentre()));
        g.setGradientFill (soft);
        g.fillEllipse (-1.0f, -1.0f, 2.0f, 2.0f);
    }
    if (t.cabOn)
        layer (key + "_mic_" + art::micKeys[mic], micPose (*info, t).area, 0.0f);
}

//==============================================================================
// Componente pintado por uma função, para fundos que ficam guardados como imagem.
class Canvas final : public juce::Component
{
public:
    std::function<void (juce::Graphics&)> painter;
    void paint (juce::Graphics& g) override
    {
        if (painter != nullptr)
            painter (g);
    }
};

//==============================================================================
// A corrente de sinal: clique escolhe, a luz liga e desliga, arrastar muda a ordem.
class Chain final : public juce::Component, public juce::TooltipClient
{
public:
    Chain (Rig2Processor& p, const Look& l) : processor (p), look (l) { setTitle ("Signal chain"); }

    std::function<void (int unit, bool cabHalf)> onPick; // unit = numUnits: a sala
    std::function<void()> onAdd;
    int page = ampPage, focus = -1;

    void refresh()
    {
        const auto now = processor.getChain();
        std::array<bool, rig2::numUnits + 1> lights {};
        for (int u = 0; u < rig2::numUnits; ++u)
            lights[static_cast<std::size_t> (u)] = isOn (processor.state, rig2::onId (u));
        lights.back() = isOn (processor.state, "room_on");
        if ((dragging < 0 && now != order) || lights != on)
        {
            if (dragging < 0)
                order = now;
            on = lights;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const float mid = static_cast<float> (getHeight()) * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.6f)); // cabo
        g.drawLine (0.0f, mid + 1.5f, static_cast<float> (getWidth()), mid + 1.5f, 5.0f);
        g.setColour (look.accent.withAlpha (0.75f));
        g.drawLine (0.0f, mid, static_cast<float> (getWidth()), mid, 2.0f);
        for (int i = 0; i < size(); ++i)
            if (order[static_cast<std::size_t> (i)] != dragging)
                paintUnit (g, order[static_cast<std::size_t> (i)], slot (i));
        paintPlus (g);
        paintUnit (g, rig2::numUnits, roomSlot());
        if (dragging >= 0)
            paintUnit (g, dragging, slot (indexOf (dragging)).withX (dragX - grab).constrainedWithin (getLocalBounds().toFloat()));
    }

    juce::String getTooltip() override
    {
        const auto hit = at (getMouseXYRelative().toFloat());
        if (hit.unit == plus)
            return "Add or remove pedals";
        if (hit.unit < 0)
            return {};
        if (hit.light)
            return "Turns it on or off";
        if (hit.unit == rig2::numUnits)
            return "The room around the amp. Click to open";
        return juce::String (rig2::unitInfo()[static_cast<std::size_t> (hit.unit)].role) + ". Click to open, drag to change the order";
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto hit = at (e.position);
        setMouseCursor (hit.unit != -1 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        const int id = hit.unit == plus ? plusHover : hit.unit * 4 + (hit.cab ? 1 : 0) + (hit.light ? 2 : 0);
        if (id != hover)
        {
            hover = id;
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override
    {
        hover = -4;
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override { pressed = at (e.position); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressed.unit < 0 || pressed.unit >= rig2::numUnits || (dragging < 0 && e.getDistanceFromDragStart() < 6))
            return;
        if (dragging < 0)
        {
            dragging = pressed.unit;
            grab = e.getMouseDownPosition().toFloat().x - slot (indexOf (dragging)).getX();
        }
        dragX = e.position.x;
        // Passou do meio do vizinho: troca de lugar com ele.
        const float centre = dragX - grab + 0.5f * widthOf (dragging);
        for (int i = indexOf (dragging); i > 0 && centre < slot (i - 1).getCentreX(); i = indexOf (dragging))
            std::swap (order[static_cast<std::size_t> (i)], order[static_cast<std::size_t> (i - 1)]);
        for (int i = indexOf (dragging); i < size() - 1 && centre > slot (i + 1).getCentreX(); i = indexOf (dragging))
            std::swap (order[static_cast<std::size_t> (i)], order[static_cast<std::size_t> (i + 1)]);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragging >= 0)
        {
            processor.setChain (order);
            dragging = -1;
            repaint();
        }
        else if (pressed.unit == plus)
        {
            if (onAdd != nullptr)
                onAdd();
        }
        else if (pressed.unit >= 0)
        {
            const auto id = pressed.unit == rig2::numUnits ? juce::String ("room_on") : rig2::onId (pressed.unit);
            if (pressed.light)
                setValue (processor.state, id, isOn (processor.state, id) ? 0.0f : 1.0f);
            else if (onPick != nullptr)
                onPick (pressed.unit, pressed.cab);
        }
        pressed = {};
    }

    juce::Rectangle<float> areaOf (int unit) const { return unit == rig2::numUnits ? roomSlot() : (rig2::contains (order, unit) ? slot (indexOf (unit)) : juce::Rectangle<float>()); } // testes

private:
    struct Hit { int unit = -1; bool cab = false, light = false; };
    static constexpr int plus = -2, plusHover = 999;
    static constexpr float gap = 6.0f, plusW = 32.0f, roomPart = 1.38f, ampPart = 2.12f;

    int size() const { return static_cast<int> (order.size()); }
    // Quanto mais pedais, mais estreitas as peças; abaixo de um tamanho, só o nome.
    float single() const
    {
        const float parts = static_cast<float> (size() - 1) + ampPart + roomPart, gaps = gap * static_cast<float> (size() + 1);
        return juce::jmin (104.0f, (static_cast<float> (getWidth()) - 12.0f - plusW - gaps) / parts);
    }
    bool compact() const { return single() < 88.0f; }
    float lightW() const { return compact() ? 19.0f : 25.0f; }
    float widthOf (int unit) const { return single() * (unit == rig2::amp ? ampPart : 1.0f); }
    juce::Rectangle<float> cell (float x, float w) const { return { x, 6.0f, w, static_cast<float> (getHeight()) - 12.0f }; }
    juce::Rectangle<float> slot (int index) const
    {
        float x = 6.0f;
        for (int i = 0; i < index; ++i)
            x += widthOf (order[static_cast<std::size_t> (i)]) + gap;
        return cell (x, widthOf (order[static_cast<std::size_t> (index)]));
    }
    juce::Rectangle<float> plusSlot() const { return cell (slot (size() - 1).getRight() + gap, plusW); }
    juce::Rectangle<float> roomSlot() const { return cell (plusSlot().getRight() + gap, single() * roomPart); }
    int indexOf (int unit) const { return static_cast<int> (std::find (order.begin(), order.end(), unit) - order.begin()); }

    Hit at (juce::Point<float> p) const
    {
        if (plusSlot().contains (p))
            return { plus, false, false };
        for (int u = 0; u <= rig2::numUnits; ++u)
        {
            const auto r = areaOf (u);
            if (r.contains (p))
                return { u, u == rig2::amp && p.x > r.getCentreX(), p.x < r.getX() + lightW() };
        }
        return {};
    }

    void paintPlus (juce::Graphics& g)
    {
        const auto r = plusSlot();
        const bool chosen = page == boardPage, over = hover == plusHover;
        const float corner = look.corner (r.getHeight());
        g.setColour (juce::Colour (0xff171412).interpolatedWith (look.accent, chosen ? 0.34f : (over ? 0.2f : 0.0f)));
        g.fillRoundedRectangle (r, corner);
        g.setColour (look.accent.withAlpha (chosen || over ? 1.0f : 0.65f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, chosen ? 1.8f : 1.2f);
        const auto c = r.getCentre();
        g.drawLine (c.x - 6.0f, c.y, c.x + 6.0f, c.y, 2.2f);
        g.drawLine (c.x, c.y - 6.0f, c.x, c.y + 6.0f, 2.2f);
    }

    void paintUnit (juce::Graphics& g, int unit, juce::Rectangle<float> r)
    {
        const bool small = compact();
        const bool lit = on[static_cast<std::size_t> (unit)], room = unit == rig2::numUnits;
        const auto name = [&] { return room ? juce::String ("Room") : (unit == rig2::amp ? juce::String (rig2::headNames[static_cast<std::size_t> (choiceOf (processor.state, "amp_head"))]) : utf8 (rig2::unitInfo()[static_cast<std::size_t> (unit)].name)); }();
        const auto role = room ? juce::String (rig2::places()[static_cast<std::size_t> (choiceOf (processor.state, "room_place"))].name)
                               : (unit == rig2::amp ? juce::String ("Amp head") : juce::String (rig2::unitInfo()[static_cast<std::size_t> (unit)].role));
        const auto part = [&] (juce::Rectangle<float> b, bool chosen, bool over, const juce::String& title, const juce::String& sub, bool light) {
            const float corner = look.corner (b.getHeight());
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (b.translated (0.0f, 2.0f), corner);
            const auto fill = juce::Colour (0xff211d1a).interpolatedWith (look.accent, chosen ? 0.34f : (over ? 0.14f : 0.0f));
            g.setGradientFill (juce::ColourGradient (fill.brighter (0.12f), 0.0f, b.getY(), fill.darker (0.25f), 0.0f, b.getBottom(), false));
            g.fillRoundedRectangle (b, corner);
            g.setColour (chosen ? look.accent.brighter (0.2f) : juce::Colours::white.withAlpha (over ? 0.5f : 0.18f));
            g.drawRoundedRectangle (b.reduced (0.5f), corner, chosen ? 1.8f : 1.0f);
            auto text = b.reduced (light ? 0.0f : (small ? 6.0f : 9.0f), 5.0f).withTrimmedRight (light ? 5.0f : 0.0f);
            if (light)
            {
                const auto dot = juce::Rectangle<float> (small ? 7.0f : 9.0f, small ? 7.0f : 9.0f).withCentre ({ b.getX() + 0.52f * lightW(), b.getCentreY() });
                if (lit)
                {
                    g.setColour (juce::Colour (0xffff4a2a).withAlpha (0.35f));
                    g.fillEllipse (dot.expanded (4.0f));
                }
                g.setColour (lit ? juce::Colour (0xffff6a48) : juce::Colour (0xff3a2320));
                g.fillEllipse (dot);
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.drawEllipse (dot, 1.0f);
                text = text.withTrimmedLeft (lightW());
            }
            g.setColour (juce::Colours::white.withAlpha (lit ? 1.0f : 0.62f));
            g.setFont (words (small ? 12.5f : 14.0f));
            if (small)
            {
                g.drawFittedText (title, text.toNearestInt(), juce::Justification::centredLeft, 2, 0.75f);
                return;
            }
            g.drawFittedText (title, text.withHeight (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (juce::Colours::white.withAlpha (lit ? 0.75f : 0.48f));
            g.setFont (words (11.0f, false));
            g.drawFittedText (sub, text.withTop (text.getBottom() - 15.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        };
        const int over = hover >= 0 && hover != plusHover ? hover / 4 : -1;
        if (unit != rig2::amp)
        {
            const bool chosen = room ? page == roomPage : (unit == rig2::comp ? page == compPage : page == pedalPage && focus == unit);
            part (r, chosen, over == unit, name, role, true);
            return;
        }
        part (r.withWidth (0.5f * (r.getWidth() - 3.0f)), page == ampPage, over == unit && (hover % 2) == 0, name, role, true);
        part (r.withTrimmedLeft (0.5f * (r.getWidth() + 3.0f)), page == cabPage, over == unit && (hover % 2) == 1,
              rig2::cabNames[static_cast<std::size_t> (choiceOf (processor.state, "amp_cab"))], juce::String (rig2::micNames[static_cast<std::size_t> (choiceOf (processor.state, "amp_mic"))]) + " mic", false);
    }

    Rig2Processor& processor;
    const Look& look;
    rig2::Chain order = rig2::defaultChain();
    std::array<bool, rig2::numUnits + 1> on {};
    Hit pressed;
    int hover = -4, dragging = -1;
    float dragX = 0.0f, grab = 0.0f;
};

//==============================================================================
// O alto-falante visto de frente: arrastar o microfone para o lado muda a posição; para cima e para baixo, a distância.
class MicPad final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MicPad (juce::AudioProcessorValueTreeState& s) : state (s)
    {
        setTitle ("Microphone placement");
        setTooltip ("Drag sideways: from the bright centre to the dark edge. Drag down: further from the speaker");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (const char* id : { "amp_micpos", "amp_micdist" })
            state.getParameter (id)->beginChangeGesture();
        startX = state.getParameter ("amp_micpos")->getValue();
        startY = state.getParameter ("amp_micdist")->getValue();
        const float x = (e.position.x - centre().x) / reach; // clicou longe do microfone: ele vai até lá
        if (std::abs (x - startX) > 0.25f)
            startX = juce::jlimit (0.0f, 1.0f, x);
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto d = e.getOffsetFromDragStart().toFloat();
        state.getParameter ("amp_micpos")->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startX + d.x / reach));
        state.getParameter ("amp_micdist")->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, startY + d.y / 160.0f));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        for (const char* id : { "amp_micpos", "amp_micdist" })
            state.getParameter (id)->endChangeGesture();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const bool on = isOn (state, "amp_cabon");
        juce::Path shape;
        shape.addRoundedRectangle (r, 8.0f);
        juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (shape);
        g.fillAll (juce::Colour (0xff0c0b0a));
        if (const auto& cone = images->photo ("cone"); cone.isValid())
        {
            // A foto cobre 400 x 360 mm; aqui, 1000 pontos por metro.
            sharp (g);
            g.drawImage (cone, juce::Rectangle<float> (400.0f, 360.0f).withCentre (r.getCentre()).withX (r.getX()));
        }
        const auto c = centre();
        const float position = valueOf (state, "amp_micpos") * 0.01f, far = state.getParameter ("amp_micdist")->getValue();
        const juce::Point<float> tip (c.x + position * reach, c.y);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (r.withHeight (24.0f));
        g.fillRect (r.withTop (r.getBottom() - 24.0f));
        g.setColour (gold.withAlpha (0.9f));
        g.drawLine (c.x, c.y, c.x + reach, c.y, 1.5f);
        for (int i = 0; i <= 4; ++i)
            g.drawLine (c.x + reach * static_cast<float> (i) / 4.0f, c.y - 5.0f, c.x + reach * static_cast<float> (i) / 4.0f, c.y + 5.0f, 1.5f);

        const float size = 0.72f + 0.75f * far;
        if (on)
        {
            juce::ColourGradient soft (juce::Colours::black.withAlpha (0.55f - 0.35f * far), tip.x, tip.y, juce::Colours::transparentBlack, tip.x + 40.0f + 50.0f * far, tip.y, true); // sombra no cone
            g.setGradientFill (soft);
            g.fillRect (r);
            const auto& mic = images->cutout ("mic_" + juce::String (art::micKeys[static_cast<std::size_t> (choiceOf (state, "amp_mic"))]));
            sharp (g);
            if (mic.isValid())
                g.drawImage (mic, juce::Rectangle<float> (200.0f * size, 280.0f * size).withCentre (tip));
        }
        else
        {
            g.fillAll (juce::Colours::black.withAlpha (0.6f));
            g.setColour (juce::Colours::white);
            g.setFont (words (15.0f));
            g.drawText ("Cabinet off", r, juce::Justification::centred);
        }
        g.setColour (juce::Colours::white);
        g.setFont (smallCaps (11.0f, 0.05f));
        g.drawText ("DRAG THE MICROPHONE", r.withHeight (24.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft);
        g.drawText (juce::String (valueOf (state, "amp_micdist"), 1) + " CM", r.withHeight (24.0f).reduced (10.0f, 0.0f), juce::Justification::centredRight);
        const auto bottom = r.withTop (r.getBottom() - 24.0f);
        g.drawText ("CENTRE: BRIGHT", bottom.withLeft (c.x - 60.0f).withWidth (110.0f), juce::Justification::centredLeft);
        g.drawText ("EDGE: DARK", bottom.reduced (10.0f, 0.0f), juce::Justification::centredRight);
    }

private:
    static constexpr float reach = 126.0f; // da ponta do domo até a borda do cone
    juce::Point<float> centre() const { return { 200.0f, static_cast<float> (getHeight()) * 0.5f }; }
    juce::AudioProcessorValueTreeState& state;
    Images images;
    float startX = 0.0f, startY = 0.0f;
};

class PresetButton final : public juce::Button
{
public:
    explicit PresetButton (const Look& l) : juce::Button ("Preset"), look (l) { setTooltip ("Choose a preset"); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float corner = look.corner (r.getHeight());
        g.setColour (juce::Colours::black.withAlpha (over ? 0.65f : 0.45f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (look.accent.withAlpha (over ? 0.95f : 0.55f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        juce::Path arrow;
        arrow.addTriangle (r.getRight() - 18.0f, r.getCentreY() - 2.0f, r.getRight() - 10.0f, r.getCentreY() - 2.0f, r.getRight() - 14.0f, r.getCentreY() + 3.0f);
        g.setColour (look.accent);
        g.fillPath (arrow);
        g.setFont (words (14.0f));
        g.drawFittedText (getButtonText(), getLocalBounds().withTrimmedLeft (12).withTrimmedRight (26), juce::Justification::centred, 1, 0.8f);
    }

private:
    const Look& look;
};
} // namespace

juce::String rig2::ui::tipFor (const juce::String& id)
{
    static const std::map<juce::String, const char*> tips {
        { "input", "How hard the guitar hits the chain" },
        { "gate", "Noise gate: closes when you stop playing. 0 is off" },
        { "output", "Final level" },
        { "room_mix", "How much of the room you hear" },
        { "room_distance", "How far the room microphones are from the amp" },
        { "room_decay", "Makes the room ring longer or shorter" },
        { "room_tone", "Brightness of the room" },
        { "amp_gain", "Tube drive" },
        { "amp_bass", "Lows" },
        { "amp_mid", "Middle" },
        { "amp_treble", "Highs" },
        { "amp_presence", "Bite at the very top, from the power amp" },
        { "amp_master", "How hard the power tubes work" },
        { "amp_level", "Clean volume of the amp" },
        { "amp_micpos", "From the bright centre of the speaker to the dark edge" },
        { "amp_micdist", "Close is full and direct, far is thinner and more open" },
        { "punho_sustain", "How much the sound is squeezed" },
        { "punho_attack", "How fast it grabs the pick. Higher is faster" },
        { "punho_release", "How fast it lets go. Higher is faster" },
        { "punho_blend", "Mixes the untouched sound back in" },
        { "punho_level", "Level after the compressor" },
        { "faisca_fuzz", "Amount of fuzz" },
        { "faisca_tone", "Brightness" },
        { "faisca_starve", "A dying battery: gated and broken" },
        { "faisca_level", "Level of the pedal" },
        { "brasa_drive", "Amount of drive" },
        { "brasa_tight", "Cuts lows before the drive, for a tighter sound" },
        { "brasa_tone", "Brightness" },
        { "brasa_level", "Level of the pedal" },
        { "dobra_detune", "Pitch difference between the two sides" },
        { "dobra_delay", "How late the double comes in" },
        { "dobra_motion", "Slow drift, like a second player" },
        { "dobra_width", "Stereo width" },
        { "dobra_lowcut", "Removes lows from the double" },
        { "dobra_highcut", "Removes highs from the double" },
        { "dobra_mix", "Amount of the double" },
        { "dobra_output", "Level of the pedal" },
        { "eco_time", "Time between repeats, when Sync is Free" },
        { "eco_feedback", "How many repeats" },
        { "eco_mix", "Level of the repeats" },
        { "eco_tone", "Brightness of the repeats" },
        { "eco_mod", "Wobble in the repeats" },
        { "eco_output", "Level of the pedal" },
        { "mola_mix", "Amount of spring reverb" },
        { "mola_decay", "How long the springs ring" },
        { "mola_tone", "Brightness" },
        { "mola_drip", "The splash of the springs" },
        { "mola_output", "Level of the pedal" },
        { "coice_drive", "Amount of distortion" },
        { "coice_body", "Low end" },
        { "coice_tone", "Brightness" },
        { "coice_level", "Level of the pedal" },
        { "onda_rate", "How fast it moves" },
        { "onda_depth", "How far it moves" },
        { "onda_feedback", "Stronger colour in Chorus, Flanger and Phaser" },
        { "onda_tone", "Brightness of the effect" },
        { "onda_mix", "Amount of the effect" },
        { "onda_output", "Level of the pedal" },
        { "pulso_rate", "Speed of the pulse, when Sync is Free" },
        { "pulso_depth", "How deep the volume drops" },
        { "pulso_shape", "From round to square. In Chopper and Ramp, how short it is" },
        { "pulso_level", "Level of the pedal" },
        { "goela_sens", "How easily your picking moves the filter. In Auto, the speed" },
        { "goela_range", "Where the filter starts, from low to high" },
        { "goela_peak", "How sharp and vocal it is" },
        { "goela_mix", "Mixes the untouched sound back in" },
        { "goela_level", "Level of the pedal" },
        { "oitava_voice", "Level of the new notes" },
        { "oitava_dry", "Level of your guitar" },
        { "oitava_tone", "Brightness of the new notes" },
        { "oitava_level", "Level of the pedal" },
        { "nuvem_mix", "Amount of reverb" },
        { "nuvem_decay", "How long it lasts" },
        { "nuvem_tone", "Brightness of the tail" },
        { "nuvem_mod", "Slow movement in the tail" },
        { "nuvem_pre", "Silence before the reverb starts" },
        { "nuvem_output", "Level of the pedal" },
    };
    const auto it = tips.find (id);
    jassert (it != tips.end());
    return it != tips.end() ? it->second : "";
}

//==============================================================================
class Rig2Editor::Content final : public juce::Component
{
public:
    explicit Content (Rig2Processor& p) : processor (p), state (p.state), chain (p, look), presetButton (look)
    {
        setLookAndFeel (&lookAndFeel);
        for (auto* c : { &stageView, &header, &bar, &backdrop })
        {
            c->setBufferedToImage (true);
            addAndMakeVisible (*c);
        }
        stageView.setInterceptsMouseClicks (false, false);
        backdrop.setInterceptsMouseClicks (false, false);
        bar.setInterceptsMouseClicks (false, false);
        header.setInterceptsMouseClicks (false, false);
        stageView.painter = [this] (juce::Graphics& g) { paintScene (g); };
        header.painter = [this] (juce::Graphics& g) { paintHeader (g); };
        bar.painter = [this] (juce::Graphics& g) { surface (g, bar.getLocalBounds().toFloat(), look.skinIndex, true); };
        backdrop.painter = [this] (juce::Graphics& g) { paintDeck (g); };
        addAndMakeVisible (sceneSpots);
        addAndMakeVisible (chain);
        addAndMakeVisible (deck);
        addAndMakeVisible (meters);
        for (auto* c : { &sceneSpots, &deck })
            c->setInterceptsMouseClicks (false, true);
        meters.setInterceptsMouseClicks (false, false);
        meters.painter = [this] (juce::Graphics& g) { paintMeters (g); };
        chain.onPick = [this] (int unit, bool cabHalf) {
            if (unit == rig2::numUnits)
                show (roomPage, -1);
            else
                show (unit == rig2::amp && cabHalf ? static_cast<int> (cabPage) : pageOf (unit), unit);
        };

        chain.onAdd = [this] { show (boardPage, -1); };

        buildHeader();
        for (auto* k : { &inputKnob, &gateKnob, &outputKnob })
            addAndMakeVisible (*k);

        page = juce::jlimit (0, 5, static_cast<int> (state.state.getProperty (pageProperty, static_cast<int> (ampPage))));
        focus = -1;
        keepFocus();
        setSize (W, H);
        poll (0.0);
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void poll (double seconds)
    {
        const auto now = Stage::read (state, processor.getChain());
        keepFocus();
        const auto discrete = discreteValues();
        const bool newSkin = loadSkin (state) != look.skinIndex || first;
        // Trocas grandes esperam o botão do mouse subir: ninguém perde o controle que está segurando.
        if (newSkin || ((discrete != lastDiscrete || page != shownPage || focus != shownFocus) && ! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()))
        {
            lastDiscrete = discrete;
            shownPage = page;
            shownFocus = focus;
            if (newSkin)
                applySkin();
            look.accent = look.skinIndex == estudio ? juce::Colour (0xffffb347) : (look.skinIndex == tweed ? juce::Colour (0xffe9c46a) : juce::Colour (0xffe2b65c));
            buildDeck();
            first = false;
        }
        if (! (now == stage) || ! stageReady)
        {
            const bool moved = now.place != stage.place || ! stageReady;
            stage = now;
            stageReady = true;
            if (moved && sceneOf (stage.place) != nullptr)
                images->keepOnlyPlace (sceneOf (stage.place)->key);
            placeSpots();
            stageView.repaint();
            if (pad != nullptr)
                pad->repaint();
        }
        chain.page = page;
        chain.focus = focus;
        chain.refresh();

        const auto name = state.state.getProperty (presets::nameProperty, rig2::factoryPresets().front().values.name).toString();
        if (name != presetButton.getButtonText())
            presetButton.setButtonText (name);
        const bool bypassed = isOn (state, "bypass"), mono = isOn (state, "output_mode");
        if (bypassButton.getToggleState() != bypassed)
            bypassButton.setToggleState (bypassed, juce::dontSendNotification);
        if (monoButton.getToggleState() != mono)
            monoButton.setToggleState (mono, juce::dontSendNotification);
        stageView.setAlpha (bypassed ? 0.45f : 1.0f);

        needle.setReduction (isOn (state, "punho_on") ? processor.reductionDb() : 0.0f, seconds);
        const auto fall = static_cast<float> (std::exp (-seconds * 4.5));
        const float in = juce::jmax (processor.takeInputPeak(), inLevel * fall), out = juce::jmax (processor.takeOutputPeak(), outLevel * fall);
        const bool closed = processor.gateGain() < 0.5f && valueOf (state, "gate") > 0.0f;
        if (juce::jmax (in, out, juce::jmax (inLevel, outLevel)) > 5.0e-4f || closed != gateClosed)
            meters.repaint();
        gateClosed = closed;
        inLevel = in;
        outLevel = out;
    }

    // Na página dos pedais sempre há um escolhido, e ele está na pedaleira.
    void keepFocus()
    {
        const auto now = processor.getChain();
        if (page != pedalPage)
            focus = -1;
        else if (focus < 0 || ! rig2::contains (now, focus))
        {
            focus = -1;
            for (int u : now)
                if (rig2::isPedal (u) && (focus < 0 || (isOn (state, rig2::onId (u)) && ! isOn (state, rig2::onId (focus)))))
                    focus = u;
        }
    }

    void show (int newPage, int unit)
    {
        page = newPage;
        focus = page == pedalPage ? unit : -1;
        keepFocus();
        state.state.setProperty (pageProperty, page, nullptr);
        state.state.setProperty (hintProperty, true, nullptr);
        stageView.repaint();
    }

    void resized() override
    {
        header.setBounds (0, 0, W, headerH);
        stageView.setBounds (0, headerH, W, sceneH);
        sceneSpots.setBounds (stageView.getBounds());
        bar.setBounds (0, headerH + sceneH, W, stripH);
        chain.setBounds (142, headerH + sceneH, 1046, stripH);
        backdrop.setBounds (0, H - deckH, W, deckH);
        deck.setBounds (backdrop.getBounds());
        const float y = static_cast<float> (headerH + sceneH) + 20.0f;
        inputKnob.place ({ 42.0f, y }, 12.5f, 24.0f, 58.0f);
        gateKnob.place ({ 104.0f, y }, 12.5f, 24.0f, 58.0f);
        outputKnob.place ({ 1236.0f, y }, 12.5f, 24.0f, 66.0f);

        previousPreset.setBounds (246, 10, 30, 30);
        presetButton.setBounds (280, 10, 280, 30);
        nextPreset.setBounds (564, 10, 30, 30);
        layoutBox.setBounds (640, 10, 128, 30);
        monoButton.setBounds (782, 10, 74, 30);
        bypassButton.setBounds (864, 10, 92, 30);
        meters.setBounds (976, 6, 290, 38);
    }

private:
    //==========================================================================
    void buildHeader()
    {
        for (auto* b : { &previousPreset, &nextPreset, &monoButton, &bypassButton })
            addAndMakeVisible (*b);
        addAndMakeVisible (presetButton);
        addAndMakeVisible (layoutBox);
        previousPreset.text = juce::String::fromUTF8 ("\xe2\x80\xb9");
        nextPreset.text = juce::String::fromUTF8 ("\xe2\x80\xba");
        previousPreset.setTooltip ("Previous preset");
        nextPreset.setTooltip ("Next preset");
        previousPreset.fontSize = nextPreset.fontSize = 20.0f;
        for (auto* b : { &previousPreset, &nextPreset, &monoButton, &bypassButton })
            b->centred = true;
        previousPreset.onClick = [this] { stepPreset (-1); };
        nextPreset.onClick = [this] { stepPreset (1); };
        presetButton.onClick = [this] { showPresets(); };
        for (int s = 0; s < numSkins; ++s)
            layoutBox.addItem (skinName (s), s + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.setTooltip ("Look of the window");
        layoutBox.onChange = [this] { storeSkin (state, layoutBox.getSelectedId() - 1); };
        monoButton.setTooltip ("Sends the same sound to both sides");
        monoButton.onClick = [this] { setValue (state, "output_mode", isOn (state, "output_mode") ? 0.0f : 1.0f); };
        bypassButton.setTooltip ("Passes the untouched guitar through");
        bypassButton.onClick = [this] { setValue (state, "bypass", isOn (state, "bypass") ? 0.0f : 1.0f); };
    }

    void applySkin()
    {
        look.skinIndex = loadSkin (state);
        lookAndFeel.setSkin (look.skinIndex);
        styleLayoutBox (layoutBox, look.skinIndex);
        layoutBox.setSelectedId (look.skinIndex + 1, juce::dontSendNotification);
        const auto ink = palette (look.skinIndex).text;
        for (auto* k : { &inputKnob, &gateKnob, &outputKnob })
            k->ink = ink;
        header.repaint();
        bar.repaint();
        stageView.repaint();
        sendLookAndFeelChange();
        repaint();
    }

    int currentPreset() const
    {
        const auto name = state.state.getProperty (presets::nameProperty).toString();
        const auto& list = rig2::factoryPresets();
        for (std::size_t i = 0; i < list.size(); ++i)
            if (name == utf8 (list[i].values.name))
                return static_cast<int> (i);
        return 0;
    }
    void load (int index)
    {
        const auto& list = rig2::factoryPresets();
        rig2::applyPreset (state, list[static_cast<std::size_t> (index)], [this] (const juce::String& order) { processor.setChain (Rig2Processor::chainFromString (order)); });
    }
    void stepPreset (int d)
    {
        const int n = static_cast<int> (rig2::factoryPresets().size());
        load ((currentPreset() + d + n) % n);
    }
    void showPresets()
    {
        juce::PopupMenu menu;
        const auto& list = rig2::factoryPresets();
        const int now = currentPreset();
        juce::String category;
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            if (category != list[i].values.category)
                menu.addSectionHeader (category = list[i].values.category);
            menu.addItem (static_cast<int> (i) + 1, utf8 (list[i].values.name), true, static_cast<int> (i) == now);
        }
        menu.setLookAndFeel (&lookAndFeel);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withParentComponent (this).withMaximumNumColumns (2).withMinimumNumColumns (2),
                            [safe = juce::Component::SafePointer<Content> (this)] (int r) {
                                if (safe != nullptr && r > 0)
                                    safe->load (r - 1);
                            });
    }

    //==========================================================================
    void placeSpots()
    {
        spots.clear();
        const auto* info = sceneOf (stage.place);
        const auto add = [this] (const juce::String& name, const juce::String& tip, juce::Rectangle<float> r, std::function<void()> click) {
            auto s = std::make_unique<HotSpot> (name, tip, std::move (click));
            s->look = &look;
            s->tag = true;
            s->setBounds (r.toNearestInt().getIntersection (sceneSpots.getLocalBounds()));
            sceneSpots.addAndMakeVisible (*s);
            spots.push_back (std::move (s));
        };
        if (info != nullptr)
        {
            const auto cab = static_cast<std::size_t> (stage.cab), head = static_cast<std::size_t> (stage.head);
            add (juce::String (rig2::cabNames[cab]) + " cabinet", "Click to choose the cabinet and the microphone", art::rect (info->cabs[cab]).reduced (4.0f), [this] { show (cabPage, rig2::amp); });
            add (juce::String (rig2::headNames[head]) + " head", "Click to choose the head and set the amp", art::rect (info->heads[head]).reduced (4.0f), [this] { show (ampPage, rig2::amp); });
            if (stage.cabOn)
            {
                auto r = micPose (*info, stage).area;
                r = stage.mic == 0 ? r.withHeight (r.getHeight() * 0.42f).withWidth (r.getWidth() * 0.62f) : r.withSizeKeepingCentre (juce::jmax (30.0f, r.getWidth() * 0.5f), r.getHeight());
                add (juce::String (rig2::micNames[static_cast<std::size_t> (stage.mic)]) + " mic", "Click to choose and move the microphone", r, [this] { show (cabPage, rig2::amp); });
            }
            add ("Grip compressor", "Click to open the compressor", art::rect (info->rack), [this] { show (compPage, rig2::comp); });
            const int pedals = static_cast<int> (stage.board.size()), first = firstSlot (pedals);
            for (int slot = 0; slot < rig2::maxPedals; ++slot)
            {
                const auto area = slotArea (info->board, slot);
                if (slot < first || slot >= first + pedals)
                {
                    add ("Add a pedal", "An empty place on the board. Click to add a pedal", area, [this] { show (boardPage, -1); });
                    continue;
                }
                const int unit = stage.board[static_cast<std::size_t> (slot - first)];
                const auto& u = rig2::unitInfo()[static_cast<std::size_t> (unit)];
                add (utf8 (u.name), utf8 (u.name) + ", " + juce::String (u.role).toLowerCase() + ". Click to open", area, [this, unit] { show (pedalPage, unit); });
            }
        }
        for (int d : { -1, 1 })
        {
            auto arrow = std::make_unique<Option> (look, d < 0 ? "Previous place" : "Next place", juce::String(), nullptr);
            arrow->text = juce::String::fromUTF8 (d < 0 ? "\xe2\x80\xb9" : "\xe2\x80\xba");
            arrow->fontSize = 30.0f;
            arrow->centred = true;
            arrow->setTooltip (d < 0 ? "Previous place" : "Next place");
            arrow->setBounds (d < 0 ? 14 : W - 48, sceneH / 2 - 34, 34, 68);
            arrow->onClick = [this, d] {
                const int n = static_cast<int> (rig2::places().size());
                setValue (state, "room_place", static_cast<float> ((choiceOf (state, "room_place") + d + n) % n));
            };
            sceneSpots.addAndMakeVisible (*arrow);
            arrows[d < 0 ? 0 : 1] = std::move (arrow);
        }
    }

    void paintScene (juce::Graphics& g)
    {
        paintStage (g, images.get(), stage);
        const auto& place = rig2::places()[static_cast<std::size_t> (stage.place)];
        const auto area = stageView.getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.72f), 0.0f, area.getBottom(), juce::Colours::transparentBlack, 0.0f, area.getBottom() - 120.0f, false));
        g.fillRect (area.withTop (area.getBottom() - 120.0f));
        g.setColour (juce::Colours::white);
        g.setFont (titleFont (look.skinIndex, 30.0f));
        g.drawText (place.name, juce::Rectangle<float> (24.0f, area.getBottom() - 66.0f, 380.0f, 34.0f), juce::Justification::centredLeft);
        g.setFont (words (14.0f, true));
        g.setColour (juce::Colour (place.accent).interpolatedWith (juce::Colours::white, 0.72f));
        g.drawText (place.tagline, juce::Rectangle<float> (24.0f, area.getBottom() - 34.0f, 380.0f, 20.0f), juce::Justification::centredLeft);
        if (! static_cast<bool> (state.state.getProperty (hintProperty, false)))
        {
            const auto r = juce::Rectangle<float> (300.0f, 30.0f).withPosition (area.getRight() - 326.0f, area.getBottom() - 46.0f);
            g.setColour (juce::Colours::black.withAlpha (0.66f));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (juce::Colours::white);
            g.setFont (words (14.0f));
            g.drawText ("Click any piece of gear to open it", r, juce::Justification::centred);
        }
    }

    void paintHeader (juce::Graphics& g)
    {
        surface (g, header.getLocalBounds().toFloat(), look.skinIndex, true);
        g.setColour (palette (look.skinIndex).text);
        g.setFont (titleFont (look.skinIndex, 27.0f));
        g.drawText (look.skinIndex == estudio ? "RIG 2" : "Rig 2", 22, 0, 110, headerH, juce::Justification::centredLeft);
        g.setColour (palette (look.skinIndex).dim);
        g.setFont (words (12.0f, false));
        g.drawText ("Amp, cab and room", 118, 2, 120, headerH, juce::Justification::centredLeft);
    }

    void paintMeters (juce::Graphics& g)
    {
        const auto one = [&] (const char* name, float level, float y) {
            const float db = juce::Decibels::gainToDecibels (level, -60.0f), full = 204.0f;
            g.setColour (palette (look.skinIndex).dim);
            g.setFont (smallCaps (10.0f, 0.06f));
            g.drawText (name, juce::Rectangle<float> (0.0f, y - 5.0f, 26.0f, 14.0f), juce::Justification::centredLeft);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRoundedRectangle (28.0f, y, full, 5.0f, 2.5f);
            const float w = full * juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
            if (w > 1.0f)
            {
                juce::ColourGradient c (juce::Colour (0xff6fcf7a), 28.0f, 0.0f, juce::Colour (0xffff5a3c), 28.0f + full, 0.0f, false);
                c.addColour (0.75, juce::Colour (0xffe9c84a));
                g.setGradientFill (c);
                g.fillRoundedRectangle (28.0f, y, w, 5.0f, 2.5f);
            }
            g.setColour (palette (look.skinIndex).text);
            g.setFont (words (11.0f, false));
            g.drawText (db <= -59.0f ? juce::String ("-inf") : juce::String (db, 1), juce::Rectangle<float> (236.0f, y - 5.0f, 50.0f, 14.0f), juce::Justification::centredLeft);
        };
        one ("IN", inLevel, 10.0f);
        one ("OUT", outLevel, 25.0f);
        if (gateClosed)
        {
            g.setColour (juce::Colour (0xffff6a48));
            g.setFont (smallCaps (9.0f, 0.06f));
            g.drawText ("GATE", juce::Rectangle<float> (258.0f, 5.0f, 32.0f, 14.0f), juce::Justification::centredRight);
        }
    }

    //==========================================================================
    // Parte de baixo. Cada página monta os controles e deixa em "drawings" o que o fundo desenha.
    std::vector<int> discreteValues() const
    {
        std::vector<int> v;
        for (int u = 0; u < rig2::numUnits; ++u)
        {
            v.push_back (choiceOf (state, rig2::onId (u)));
            if (! voicingsOf (u).isEmpty())
                v.push_back (choiceOf (state, rig2::paramId (u, "mode")));
        }
        for (const char* id : { "amp_head", "amp_channel", "amp_cabon", "amp_cab", "amp_mic", "eco_sync", "pulso_sync", "room_on", "room_place" })
            v.push_back (choiceOf (state, id));
        for (int u : processor.getChain())
            v.push_back (u);
        return v;
    }

    Knob& addKnob (const juce::String& id, const juce::String& label, int style)
    {
        auto k = std::make_unique<Knob> (state, id, label, style);
        deck.addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
        return *knobs.back();
    }
    HotSpot& addSpot (const juce::String& name, const juce::String& tip, juce::Rectangle<float> r, std::function<void()> click)
    {
        auto s = std::make_unique<HotSpot> (name, tip, std::move (click));
        s->look = &look;
        s->setBounds (r.toNearestInt());
        deck.addAndMakeVisible (*s);
        buttons.push_back (std::move (s));
        return static_cast<HotSpot&> (*buttons.back());
    }
    Option& addOption (const juce::String& name, const juce::String& hint, juce::Rectangle<int> r, bool chosen, std::function<void()> click)
    {
        auto o = std::make_unique<Option> (look, name, hint, std::move (click));
        o->setToggleState (chosen, juce::dontSendNotification);
        o->setBounds (r);
        deck.addAndMakeVisible (*o);
        buttons.push_back (std::move (o));
        return static_cast<Option&> (*buttons.back());
    }
    void addSwitch (const juce::String& name, const juce::String& id, juce::Rectangle<int> r, const juce::String& tip)
    {
        const bool on = isOn (state, id);
        auto& o = addOption (name + (on ? " on" : " off"), {}, r, on, [this, id] { flip (id); });
        o.light = true;
        o.setTooltip (tip);
    }
    void flip (const juce::String& id) { setValue (state, id, isOn (state, id) ? 0.0f : 1.0f); }
    void choose (const juce::String& id, int i) { setValue (state, id, static_cast<float> (i)); }
    void caption (const juce::String& text, juce::Rectangle<float> r)
    {
        drawings.push_back ([this, text, r] (juce::Graphics& g) {
            g.setColour (look.skinIndex == tweed ? juce::Colour (0xfffff4dc) : palette (look.skinIndex).text);
            g.setFont (smallCaps (11.5f, 0.10f));
            g.drawText (upper (text), r, juce::Justification::centredLeft);
        });
    }

    void buildDeck()
    {
        // Quem usa o teclado continua no mesmo controle depois da troca.
        juce::String focused;
        if (auto* f = juce::Component::getCurrentlyFocusedComponent(); f != nullptr && deck.isParentOf (f))
            focused = f->getTitle();
        drawings.clear();
        knobs.clear();
        buttons.clear();
        pad.reset();
        needle.setVisible (false);
        switch (page)
        {
            case compPage: buildComp(); break;
            case pedalPage: buildPedals(); break;
            case boardPage: buildBoard(); break;
            case cabPage: buildCab(); break;
            case roomPage: buildRoom(); break;
            default: buildAmp(); break;
        }
        backdrop.repaint();
        if (focused.isNotEmpty())
            for (auto* c : deck.getChildren())
                if (c->getTitle() == focused && isShowing())
                    c->grabKeyboardFocus();
    }

    void paintDeck (juce::Graphics& g)
    {
        surface (g, backdrop.getLocalBounds().toFloat(), look.skinIndex, false);
        for (const auto& d : drawings)
        {
            juce::Graphics::ScopedSaveState saved (g);
            d (g);
        }
    }

    // Uma foto com sombra embaixo.
    void drawPiece (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Rectangle<float> body, float shade)
    {
        juce::Path p;
        p.addRoundedRectangle (body, 10.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.65f), 18, { 0, 7 }).drawForPath (g, p);
        const auto& image = images->cutout (name);
        sharp (g);
        if (image.isValid())
            g.drawImage (image, r);
        if (shade > 0.0f && image.isValid())
        {
            g.setColour (juce::Colours::black.withAlpha (shade));
            g.drawImage (image, r, juce::RectanglePlacement::stretchToFit, true);
        }
    }

    void buildAmp()
    {
        const int head = choiceOf (state, "amp_head"), channel = choiceOf (state, "amp_channel");
        const bool on = isOn (state, "amp_on");
        caption ("Head", { 20.0f, 7.0f, 180.0f, 16.0f });
        for (int i = 0; i < rig2::numHeads; ++i)
            addOption (rig2::headNames[static_cast<std::size_t> (i)], headHints[static_cast<std::size_t> (i)], { 18, 26 + i * 40, 196, 37 }, i == head, [this, i] { choose ("amp_head", i); }).fontSize = 13.0f;
        caption ("Channel", { 20.0f, 229.0f, 180.0f, 16.0f });
        static constexpr const char* channels[] { "Clean", "Crunch", "Lead" };
        for (int i = 0; i < 3; ++i)
        {
            auto& o = addOption (channels[i], {}, { 18 + i * 66, 247, 64, 29 }, i == channel, [this, i] { choose ("amp_channel", i); });
            o.centred = true;
            o.fontSize = 13.0f;
        }
        addSwitch ("Amp", "amp_on", { 18, 282, 196, 29 }, "Turns the head and the cabinet on or off");

        const auto& piece = art::headPieces[static_cast<std::size_t> (head)];
        static constexpr float s = 1444.0f;
        const float knobY = piece.knobs[0].y, h = piece.height * s, y0 = knobY < 0.15f ? 4.0f : static_cast<float> (deckH) - 6.0f - h, x0 = 228.0f;
        const juce::String name = "head_" + juce::String (art::headKeys[static_cast<std::size_t> (head)]);
        drawings.push_back ([this, name, x0, y0, h, w = piece.width * s, knobY, channel, on] (juce::Graphics& g) {
            const juce::Rectangle<float> r (x0, y0, w, h);
            drawPiece (g, name, r, r.reduced (26.0f).withTop (y0 + 40.0f).withBottom (y0 + h - 22.0f), 0.0f);
            if (channel != 1) // a chavinha, virada
            {
                sharp (g);
                g.drawImage (images->photo (name + (channel == 0 ? "_clean" : "_lead")), { x0 + 0.117f * s, y0 + (knobY - 0.010f) * s, 0.026f * s, 0.022f * s });
            }
            if (! on)
            {
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.drawImage (images->cutout (name), r, juce::RectanglePlacement::stretchToFit, true);
            }
        });
        static constexpr const char* ids[] { "amp_gain", "amp_bass", "amp_mid", "amp_treble", "amp_presence", "amp_master", "amp_level" };
        static constexpr const char* labels[] { "Gain", "Bass", "Middle", "Treble", "Presence", "Master", "Level" };
        for (std::size_t i = 0; i < static_cast<std::size_t> (juce::jmin (7, piece.numKnobs)); ++i)
        {
            auto& k = addKnob (ids[i], labels[i], piece.knobs[i].style);
            k.plate = juce::Colour (0xe6120f0d);
            k.fontSize = 11.5f;
            k.place ({ x0 + piece.knobs[i].x * s, y0 + piece.knobs[i].y * s }, piece.knobs[i].radius * s, 0.0320f * s, 80.0f);
        }
        addSpot ("Channel switch", "Changes the channel", juce::Rectangle<float> (40.0f, 40.0f).withCentre ({ x0 + 0.130f * s, y0 + knobY * s }), [this, channel] { choose ("amp_channel", (channel + 1) % 3); }).round = true;
    }

    void buildComp()
    {
        const bool on = isOn (state, "punho_on");
        const auto& piece = art::compPiece;
        static constexpr float s = 2430.0f;
        const float w = piece.width * s, h = piece.height * s, x0 = 0.5f * (static_cast<float> (W) - w), y0 = 12.0f, middle = y0 + h - (0.003f + 0.044f) * s;
        drawings.push_back ([this, on, r = juce::Rectangle<float> (x0, y0, w, h)] (juce::Graphics& g) { drawPiece (g, on ? "punho" : "punho_off", r, r.reduced (12.0f), on ? 0.0f : 0.25f); });
        static constexpr const char* ids[] { "punho_sustain", "punho_attack", "punho_release", "punho_blend", "punho_level" };
        static constexpr const char* labels[] { "Sustain", "Attack", "Release", "Blend", "Level" };
        for (std::size_t i = 0; i < static_cast<std::size_t> (juce::jmin (5, piece.numKnobs)); ++i)
        {
            auto& k = addKnob (ids[i], labels[i], piece.knobs[i].style);
            k.plate = juce::Colour (0xff29313c);
            k.fontSize = 12.5f;
            k.place ({ x0 + piece.knobs[i].x * s, y0 + piece.knobs[i].y * s }, piece.knobs[i].radius * s, 0.0335f * s, 92.0f);
        }
        needle.pointsPerMetre = s;
        needle.setBounds (juce::Rectangle<float> (0.088f * s, 0.062f * s).withCentre ({ x0 + (0.245f - 0.062f) * s, middle }).toNearestInt());
        deck.addAndMakeVisible (needle);
        addSpot ("Compressor switch", "Turns the compressor on or off", juce::Rectangle<float> (46.0f, 46.0f).withCentre ({ x0 + (0.245f - 0.150f) * s, middle + 0.024f * s }), [this] { flip ("punho_on"); }).round = true;

        const int mode = choiceOf (state, "punho_mode");
        const auto& names = voicingsOf (rig2::comp);
        for (int i = 0; i < names.size(); ++i)
            addOption (names[i], voicingHint (rig2::comp, i), { 27 + i * 206, deckH - 62, 198, 46 }, i == mode, [this, i] { choose ("punho_mode", i); });
        addSwitch ("Compressor", "punho_on", { 27 + 5 * 206, deckH - 62, 196, 46 }, "Turns the compressor on or off");
    }

    void setBoard (int unit, bool wanted)
    {
        auto now = processor.getChain();
        if (rig2::contains (now, unit) == wanted || (wanted && rig2::numPedals (now) >= rig2::maxPedals))
            return;
        if (wanted)
        {
            now = rig2::withPedal (now, unit);
            setValue (state, rig2::onId (unit), 1.0f);
        }
        else
            now.erase (std::find (now.begin(), now.end(), unit));
        processor.setChain (now);
    }

    // Menu de um parâmetro de opções, com a explicação ao lado do nome.
    void showChoices (juce::Component& target, const juce::String& id, const juce::StringArray& names, std::function<juce::String (int)> hint)
    {
        juce::PopupMenu menu;
        for (int i = 0; i < names.size(); ++i)
        {
            juce::PopupMenu::Item item (names[i]);
            item.itemID = i + 1;
            item.isTicked = i == choiceOf (state, id);
            item.shortcutKeyDescription = hint (i);
            menu.addItem (std::move (item));
        }
        menu.setLookAndFeel (&lookAndFeel);
        const juce::Component::SafePointer<Content> safe (this); // fora da captura: o compilador do Windows exige
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withParentComponent (this), [safe, id] (int v) {
            if (auto* self = safe.getComponent(); self != nullptr && v > 0)
                self->choose (id, v - 1);
        });
    }

    void buildPedals()
    {
        static constexpr float s = 1900.0f, y0 = 1.0f, overlap = 0.012f * s;
        rig2::Chain pedals;
        float total = overlap;
        for (int u : processor.getChain())
            if (rig2::isPedal (u) && pieceOf (u) != nullptr)
            {
                pedals.push_back (u);
                total += pieceOf (u)->width * s - overlap;
            }
        if (pedals.empty())
        {
            drawings.push_back ([this] (juce::Graphics& g) {
                g.setColour (look.skinIndex == tweed ? juce::Colour (0xfffff4dc) : palette (look.skinIndex).text);
                g.setFont (words (18.0f));
                g.drawText ("The pedalboard is empty", juce::Rectangle<float> (0.0f, 100.0f, static_cast<float> (W), 30.0f), juce::Justification::centred);
            });
            auto& o = addOption ("Add pedals", {}, { W / 2 - 90, 146, 180, 42 }, true, [this] { show (boardPage, -1); });
            o.centred = true;
            return;
        }

        // Quando não cabem todos, a vista acompanha o pedal escolhido.
        const float space = static_cast<float> (W);
        float x = 0.5f * (space - total);
        if (total > space - 20.0f)
        {
            float before = 0.0f;
            for (int u : pedals)
            {
                if (u == focus)
                    break;
                before += pieceOf (u)->width * s - overlap;
            }
            const float half = focus >= 0 ? 0.5f * pieceOf (focus)->width * s : 0.0f;
            x = juce::jlimit (space - total - 46.0f, 46.0f, 0.5f * space - before - half);
            const auto at = static_cast<int> (std::find (pedals.begin(), pedals.end(), focus) - pedals.begin());
            for (int d : { -1, 1 })
            {
                const int next = at + d;
                if (next < 0 || next >= static_cast<int> (pedals.size()))
                    continue;
                auto& o = addOption (d < 0 ? "Previous pedal" : "Next pedal", {}, { d < 0 ? 6 : W - 38, 110, 32, 70 }, false, [this, unit = pedals[static_cast<std::size_t> (next)]] { focus = unit; });
                o.text = juce::String::fromUTF8 (d < 0 ? "\xe2\x80\xb9" : "\xe2\x80\xba");
                o.fontSize = 28.0f;
                o.centred = true;
                o.setAlwaysOnTop (true);
                o.setTooltip (d < 0 ? "Previous pedal" : "Next pedal");
            }
        }

        for (int unit : pedals)
        {
            const auto& piece = *pieceOf (unit);
            const float left = x;
            x += piece.width * s - overlap;
            if (left + piece.width * s < 30.0f || left > space - 30.0f)
                continue;
            const auto& info = rig2::unitInfo()[static_cast<std::size_t> (unit)];
            const juce::String prefix = juce::String (info.key) + "_", image = "pedal_" + juce::String (info.key);
            const juce::Rectangle<float> r (left, y0, piece.width * s, piece.height * s);
            const bool on = isOn (state, rig2::onId (unit)), chosen = focus == unit;
            const int mode = choiceOf (state, prefix + "mode");
            const float side = piece.width < 0.11f ? 0.0235f : 0.031f, footY = y0 + 0.1255f * s; // luz e chavinha, dos dois lados da chave de pé
            const auto ink = inkOf (unit);
            const bool synced = knobsStart (unit) == 2;
            const juce::String syncId = prefix + "sync", sync = synced ? (*info.specs)[1].choiceList()[choiceOf (state, syncId)] : juce::String();

            drawings.push_back ([=] (juce::Graphics& g) {
                const auto body = r.reduced (0.016f * s, 0.0f).withTop (y0 + 0.018f * s).withBottom (r.getBottom() - 0.006f * s);
                if (chosen)
                {
                    g.setColour (look.accent.withAlpha (0.95f));
                    g.drawRoundedRectangle (body.expanded (4.0f), 15.0f, 2.2f);
                }
                drawPiece (g, image, r, body, 0.0f);
                const auto part = [&] (const char* which, float cx) {
                    sharp (g);
                    g.drawImage (images->photo (image + which), juce::Rectangle<float> (0.017f * s, 0.017f * s).withCentre ({ r.getCentreX() + cx * s, footY }));
                };
                if (! on)
                    part ("_off", -side);
                if (mode % 3 != 1)
                    part (mode % 3 == 0 ? "_left" : "_right", side);
                if (sync.isNotEmpty())
                {
                    g.setColour (ink);
                    g.setFont (smallCaps (9.5f, 0.02f));
                    g.drawFittedText (upper (sync == "Free" ? juce::String ("Sync") : sync), juce::Rectangle<float> (54.0f, 13.0f).withCentre ({ r.getCentreX() - side * s, footY + 0.0125f * s }).toNearestInt(), juce::Justification::centred, 1, 0.7f);
                }
            });

            const auto& specs = *info.specs;
            const auto skip = knobsStart (unit);
            for (std::size_t i = 0; i < static_cast<std::size_t> (piece.numKnobs) && i + skip < specs.size(); ++i)
            {
                const auto& place = piece.knobs[i];
                auto& k = addKnob (prefix + specs[i + skip].id, utf8 (specs[i + skip].label), place.style);
                k.ink = ink;
                k.fontSize = piece.numKnobs > 6 ? 8.2f : 9.8f;
                k.place ({ r.getX() + place.x * s, y0 + place.y * s }, place.radius * s, (place.radius + 0.0047f) * s, piece.numKnobs > 6 ? 40.0f : (piece.numKnobs > 4 ? 56.0f : 64.0f));
            }
            const auto name = utf8 (info.name);
            addSpot (name + " footswitch", "Turns " + name + " on or off", juce::Rectangle<float> (50.0f, 50.0f).withCentre ({ r.getCentreX(), footY }), [this, unit] { focus = unit; flip (rig2::onId (unit)); }).round = true;
            const auto& voicings = voicingsOf (unit);
            addSpot (name + " voicing", "Next version of this pedal", juce::Rectangle<float> (34.0f, 34.0f).withCentre ({ r.getCentreX() + side * s, footY }),
                     [this, unit, id = prefix + "mode", mode, count = voicings.size()] { focus = unit; choose (id, (mode + 1) % count); }).round = true;
            if (synced)
            {
                auto& spot = addSpot (name + " sync", "Locks it to the song tempo", juce::Rectangle<float> (44.0f, 42.0f).withCentre ({ r.getCentreX() - side * s, footY + 7.0f }), nullptr);
                spot.onClick = [this, target = &spot, syncId, list = (*info.specs)[1].choiceList()] { showChoices (*target, syncId, list, [] (int) { return juce::String(); }); };
            }
            // Embaixo do pedal: a versão e o botão de tirar da pedaleira.
            const auto row = juce::Rectangle<float> (r.getX() + 0.016f * s, static_cast<float> (deckH) - 36.0f, r.getWidth() - 0.032f * s, 28.0f).toNearestInt();
            auto& version = addOption (name + " version", {}, row.withTrimmedRight (32), false, nullptr);
            version.text = voicings[mode];
            version.arrow = version.centred = true;
            version.fontSize = 13.0f;
            version.setTooltip (juce::String (voicingHint (unit, mode)) + ". Click to see every version");
            version.onClick = [this, target = &version, unit, id = prefix + "mode"] { showChoices (*target, id, voicingsOf (unit), [unit] (int i) { return juce::String (voicingHint (unit, i)); }); };
            auto& off = addOption ("Remove " + name, {}, row.withTrimmedLeft (row.getWidth() - 28), false, [this, unit] { setBoard (unit, false); });
            off.text = juce::String::fromUTF8 ("\xc3\x97");
            off.centred = true;
            off.fontSize = 17.0f;
            off.setTooltip ("Takes " + name + " off the board. Its settings are kept");
        }
    }

    // Todos os pedais lado a lado: clicar põe na pedaleira ou tira.
    void buildBoard()
    {
        const auto now = processor.getChain();
        const int count = rig2::numPedals (now);
        const bool full = count >= rig2::maxPedals;
        drawings.push_back ([this, count, full] (juce::Graphics& g) {
            const auto ink = look.skinIndex == tweed ? juce::Colour (0xfffff4dc) : palette (look.skinIndex).text;
            g.setColour (ink);
            g.setFont (words (17.0f));
            g.drawText ("Your pedalboard: " + juce::String (count) + " of " + juce::String (rig2::maxPedals), juce::Rectangle<float> (22.0f, 10.0f, 320.0f, 24.0f), juce::Justification::centredLeft);
            g.setFont (words (14.0f, false));
            g.drawText (full ? "The board is full. Click a lit pedal to take it off and make room" : "Click a pedal to put it on the board, or a lit one to take it off",
                        juce::Rectangle<float> (300.0f, 10.0f, 958.0f, 24.0f), juce::Justification::centredRight);
            g.setFont (words (13.5f, false));
            g.drawFittedText ("To change the order, drag the pieces in the bar above.\n\nEvery pedal has six versions. Click the piece in the bar to open it.", { 18 + 5 * 208 + 8, 178, 190, 128 }, juce::Justification::centredLeft, 7, 0.9f);
        });
        int i = 0;
        for (int unit : rig2::defaultOrder())
        {
            if (! rig2::isPedal (unit))
                continue;
            const auto& info = rig2::unitInfo()[static_cast<std::size_t> (unit)];
            const bool here = rig2::contains (now, unit);
            auto& o = addOption (utf8 (info.name), info.role, { 18 + (i % 6) * 208, 42 + (i / 6) * 135, 203, 130 }, here, [this, unit, here] { setBoard (unit, ! here); });
            o.image = pedalPicture (unit);
            o.imageWidth = 84.0f;
            o.fontSize = 16.0f;
            o.setEnabled (here || ! full);
            o.setAlpha (here || ! full ? 1.0f : 0.5f);
            o.setTooltip (utf8 (info.name) + (here ? ": click to take it off the board" : (full ? ": the board is full" : ": click to put it on the board")) + ". Versions: " + voicingsOf (unit).joinIntoString (", "));
            ++i;
        }
    }

    // O pedal inteiro, com os botões no lugar de fábrica, para a lista.
    juce::Image pedalPicture (int unit)
    {
        auto& kept = pedalPictures[unit];
        const auto* piece = pieceOf (unit);
        if (kept.isValid() || piece == nullptr)
            return kept;
        static constexpr float s = 1500.0f, width = 0.104f; // corta a sobra dos lados
        const auto& info = rig2::unitInfo()[static_cast<std::size_t> (unit)];
        kept = juce::Image (juce::Image::ARGB, juce::roundToInt (width * s), juce::roundToInt (piece->height * s), true, juce::SoftwareImageType());
        juce::Graphics g (kept);
        g.addTransform (juce::AffineTransform::translation (0.5f * (width - piece->width) * s, 0.0f));
        sharp (g);
        const auto image = images->cutout ("pedal_" + juce::String (info.key));
        if (image.isValid())
            g.drawImage (image.rescaled (juce::roundToInt (piece->width * s), kept.getHeight(), juce::Graphics::highResamplingQuality), 0, 0, juce::roundToInt (piece->width * s), kept.getHeight(), 0, 0, juce::roundToInt (piece->width * s), kept.getHeight());
        const auto skip = knobsStart (unit);
        for (std::size_t i = 0; i < static_cast<std::size_t> (piece->numKnobs) && i + skip < info.specs->size(); ++i)
        {
            const auto& k = piece->knobs[i];
            art::drawKnob (g, images.get(), k.style, { k.x * s, k.y * s }, k.radius * s, state.getParameter (rig2::paramId (unit, (*info.specs)[i + skip].id))->getDefaultValue());
        }
        return kept;
    }

    void buildCab()
    {
        const int cab = choiceOf (state, "amp_cab"), mic = choiceOf (state, "amp_mic");
        for (int i = 0; i < rig2::numCabs; ++i)
        {
            const auto u = static_cast<std::size_t> (i);
            addOption (rig2::cabNames[u], cabHints[u], { 18, 12 + i * 60, 244, 56 }, i == cab, [this, i] { choose ("amp_cab", i); }).image = images->cutout ("cab_" + juce::String (art::cabKeys[u]));
        }
        pad = std::make_unique<MicPad> (state);
        pad->setBounds (276, 12, 400, 296);
        deck.addAndMakeVisible (*pad);
        for (int i = 0; i < rig2::numCloseMics; ++i)
        {
            const auto u = static_cast<std::size_t> (i);
            auto& o = addOption (rig2::micNames[u], micHints[u], { 690 + (i % 2) * 150, 12 + (i / 2) * 150, 144, 146 }, i == mic, [this, i] { choose ("amp_mic", i); });
            o.layout = Option::card;
            const auto& photo = images->cutout ("mic_" + juce::String (art::micKeys[u]));
            if (photo.isValid()) // a parte de cima, onde está o microfone
                o.image = photo.getClippedImage ({ photo.getWidth() / 6, photo.getHeight() / 10, photo.getWidth() * 2 / 3, photo.getHeight() * 7 / 10 });
        }
        auto& a = addKnob ("amp_micpos", "Position", art::copo);
        auto& b = addKnob ("amp_micdist", "Distance", art::copo);
        for (auto* k : { &a, &b })
        {
            k->plate = juce::Colour (0xb3000000);
            k->fontSize = 12.0f;
        }
        a.place ({ 1066.0f, 72.0f }, 32.0f, 58.0f, 110.0f);
        b.place ({ 1190.0f, 72.0f }, 32.0f, 58.0f, 110.0f);
        addSwitch ("Cabinet", "amp_cabon", { 1008, 190, 240, 40 }, "Turn it off to use your own cabinet (IR) plugin after this one");
        drawings.push_back ([this] (juce::Graphics& g) {
            g.setColour (look.skinIndex == tweed ? juce::Colour (0xfffff4dc) : palette (look.skinIndex).text);
            g.setFont (words (12.5f, false));
            g.drawFittedText ("Turn the cabinet off to use your own cabinet (IR) plugin after this one.", { 1010, 240, 236, 40 }, juce::Justification::topLeft, 2, 0.9f);
        });
    }

    void buildRoom()
    {
        const int now = choiceOf (state, "room_place");
        for (int i = 0; i < static_cast<int> (rig2::places().size()); ++i)
        {
            const auto& p = rig2::places()[static_cast<std::size_t> (i)];
            auto& o = addOption (p.name, p.tagline, { 18 + (i % 2) * 300, 12 + (i / 2) * 150, 290, 144 }, i == now, [this, i] { choose ("room_place", i); });
            o.layout = Option::picture;
            if (const auto* info = sceneOf (i))
                o.image = thumbnail (info->key);
        }
        static constexpr const char* ids[] { "room_mix", "room_distance", "room_decay", "room_tone" };
        static constexpr const char* labels[] { "Mix", "Distance", "Decay", "Tone" };
        for (int i = 0; i < 4; ++i)
        {
            auto& k = addKnob (ids[i], labels[i], art::copo);
            k.plate = juce::Colour (0xb3000000);
            k.fontSize = 13.0f;
            k.place ({ 720.0f + static_cast<float> (i) * 150.0f, 98.0f }, 40.0f, 72.0f, 120.0f);
        }
        addSwitch ("Room", "room_on", { 650, 222, 180, 44 }, "Turns the room microphones on or off");
        drawings.push_back ([this] (juce::Graphics& g) {
            g.setColour (look.skinIndex == tweed ? juce::Colour (0xfffff4dc) : palette (look.skinIndex).text);
            g.setFont (words (13.5f, false));
            g.drawFittedText ("The room is calculated from its real size and materials, with a pair of microphones in front of the amp.", { 850, 218, 400, 52 }, juce::Justification::centredLeft, 3, 0.9f);
        });
    }

    juce::Image thumbnail (const juce::String& key)
    {
        auto& kept = thumbnails[key];
        if (! kept.isValid())
        {
            const bool here = sceneOf (stage.place) != nullptr && key == sceneOf (stage.place)->key;
            Stage model; // o lugar montado, com o equipamento de fábrica
            for (int u : rig2::defaultChain())
                if (rig2::isPedal (u))
                {
                    model.board.push_back (u);
                    model.lit[static_cast<std::size_t> (u)] = true;
                }
            for (int i = 0; i < 4; ++i)
                if (const auto* info = sceneOf (i); info != nullptr && key == info->key)
                    model.place = i;
            kept = juce::Image (juce::Image::RGB, 640, sceneH / 2, true, juce::SoftwareImageType());
            juce::Graphics g (kept);
            g.addTransform (juce::AffineTransform::scale (0.5f));
            paintStage (g, images.get(), model);
            if (! here && sceneOf (stage.place) != nullptr)
                images->keepOnlyPlace (sceneOf (stage.place)->key);
        }
        return kept;
    }

    //==========================================================================
    Rig2Processor& processor;
    juce::AudioProcessorValueTreeState& state;
    Images images;
    Look look;
    SkinLookAndFeel lookAndFeel;

    Canvas stageView, header, bar, backdrop, meters;
    juce::Component sceneSpots, deck;
    Chain chain;
    std::vector<std::unique_ptr<HotSpot>> spots;
    std::array<std::unique_ptr<Option>, 2> arrows;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<juce::Button>> buttons;
    std::vector<std::function<void (juce::Graphics&)>> drawings;
    std::unique_ptr<MicPad> pad;
    Needle needle;
    std::map<juce::String, juce::Image> thumbnails;
    std::map<int, juce::Image> pedalPictures;

    Knob inputKnob { state, "input", "Input", art::torneado }, gateKnob { state, "gate", "Gate", art::torneado }, outputKnob { state, "output", "Output", art::torneado };
    Option previousPreset { look, "Previous preset", {}, nullptr }, nextPreset { look, "Next preset", {}, nullptr }, monoButton { look, "Mono", {}, nullptr }, bypassButton { look, "Bypass", {}, nullptr };
    PresetButton presetButton;
    juce::ComboBox layoutBox;

    Stage stage;
    std::vector<int> lastDiscrete;
    bool first = true, stageReady = false, gateClosed = false;
    int page = ampPage, focus = -1, shownPage = -1, shownFocus = -1;
    float inLevel = 0.0f, outLevel = 0.0f;
    juce::TooltipWindow tooltips { this, 600 };
};

//==============================================================================
Rig2Editor::Rig2Editor (Rig2Processor& p)
    : AudioProcessorEditor (p), content (std::make_unique<Content> (p))
{
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (logicalWidth * 6 / 10, logicalHeight * 6 / 10, logicalWidth * 3 / 2, logicalHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (logicalWidth) / logicalHeight);
    setSize (logicalWidth * 85 / 100, logicalHeight * 85 / 100);
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

Rig2Editor::~Rig2Editor() = default;

void Rig2Editor::resized()
{
    content->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (logicalWidth)));
}

void Rig2Editor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    content->poll (juce::jlimit (0.0, 0.1, (now - lastTick) * 0.001));
    lastTick = now;
}

juce::AudioProcessorEditor* Rig2Processor::createEditor() { return new Rig2Editor (*this); }
