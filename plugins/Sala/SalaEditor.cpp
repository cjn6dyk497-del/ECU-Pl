#include "SalaEditor.h"

#include "ResponseView.h"
#include "RoomView.h"
#include "SalaPresets.h"

#include <map>

using namespace skin;

namespace
{
constexpr int W = SalaEditor::logicalWidth;
constexpr int H = SalaEditor::logicalHeight;
constexpr int headerH = 64;
constexpr int roomPanelW = 270;

const juce::Colour tweedCream { 0xffefe4cc };
const juce::Colour tweedInk { 0xff2a1c15 };
const juce::Colour gold { 0xffd8c38a };

juce::String volumeText (double v)
{
    return (v < 99.95 ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + juce::String::fromUTF8 (" m\xc2\xb3");
}

enum Panel { roomPanel = 0, reverbPanel, delayPanel, outputPanel, numPanels };
const char* panelTitle (int p)
{
    static const char* names[numPanels] { "Room", "Reverb", "Delay", "Output" };
    return names[p];
}

const char* tooltipFor (const juce::String& id)
{
    static const std::map<juce::String, const char*> tips {
        { "width", "Room width, left to right" },
        { "length", "Room length, front to back" },
        { "height", "Ceiling height" },
        { "walls", "What the walls are made of: hard materials ring longer" },
        { "floor", "What the floor is made of" },
        { "ceiling", "What the ceiling is made of" },
        { "decay", "Stretches or shortens the natural reverb time" },
        { "damping", "How fast the highs die away (50 % = natural)" },
        { "diffusion", "Low: separate echoes. High: a smooth tail" },
        { "predelay", "Silence between the direct sound and the room" },
        { "early", "Level of the first reflections" },
        { "late", "Level of the reverb tail" },
        { "motion", "Slow movement inside the tail" },
        { "freeze", "Holds the current tail forever" },
        { "delayon", "Turns the delay on" },
        { "delaysync", "Locks the delay to the song tempo" },
        { "delaytime", "Time between repeats when Sync is Free" },
        { "feedback", "How many times the echo repeats" },
        { "delaytone", "Brightness of the repeats" },
        { "pingpong", "Repeats alternate between left and right" },
        { "delaylevel", "Level of the repeats" },
        { "delaytoroom", "How much of the delay is played into the room" },
        { "lowcut", "Removes lows from the effect only" },
        { "highcut", "Removes highs from the effect only" },
        { "stereo", "Stereo width of the effect" },
        { "mix", "Balance between the dry sound and the effect" },
        { "output", "Final level" },
    };
    const auto it = tips.find (id);
    return it == tips.end() ? "" : it->second;
}

// Botão do preset: parece a caixa de Layout, mas abre um menu por categoria.
class PresetButton final : public juce::Button
{
public:
    PresetButton() : juce::Button ("Preset") {}
    int skinIndex = 0;

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto& p = palette (skinIndex);
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        const float corner = skinIndex == tweed ? r.getHeight() * 0.5f : 3.0f;
        g.setColour (skinIndex == estudio ? juce::Colour (0xff0a0a0a) : p.header.brighter (over ? 0.16f : 0.08f));
        g.fillRoundedRectangle (r, corner);
        g.setColour (p.accent.withAlpha (over ? 0.9f : 0.6f));
        g.drawRoundedRectangle (r, corner, 1.0f);
        juce::Path arrow;
        const float ax = r.getRight() - 14.0f, ay = r.getCentreY();
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (p.accent);
        g.fillPath (arrow);
        g.setFont (smallCaps (13.0f, 0.03f));
        g.drawFittedText (getButtonText(), getLocalBounds().withTrimmedLeft (12).withTrimmedRight (26), juce::Justification::centred, 1, 0.8f);
    }
};

void drawScrew (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour base)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.5f), c.x - r, c.y - r, base.darker (0.5f), c.x + r, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour (base.darker (0.8f));
    g.drawLine (c.x - r * 0.7f, c.y - r * 0.2f, c.x + r * 0.7f, c.y + r * 0.2f, 1.0f);
}

void drawSpeckles (juce::Graphics& g, juce::Rectangle<float> r, int seed, float size)
{
    juce::Random rnd (seed * 7919 + 13);
    const int count = static_cast<int> (r.getWidth() * r.getHeight() / 140.0f);
    for (int i = 0; i < count; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * (r.getWidth() - size), y = r.getY() + rnd.nextFloat() * (r.getHeight() - size);
        const float s = size * (0.3f + 0.7f * rnd.nextFloat());
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.035f + rnd.nextFloat() * 0.03f));
        g.fillEllipse (x, y, s, s * 0.8f);
    }
}
} // namespace

//==============================================================================
class SalaEditor::Content final : public juce::Component
{
public:
    explicit Content (SalaProcessor& p) : processor (p), room (p.state)
    {
        setLookAndFeel (&lookAndFeel);
        addAndMakeVisible (room);
        addAndMakeVisible (response);
        addAndMakeVisible (bands);
        readouts.owner = this;
        readouts.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (readouts);

        addKnobs (roomPanel, { "width", "length", "height" });
        addKnobs (reverbPanel, { "decay", "damping", "diffusion", "predelay", "early", "late", "motion" });
        addKnobs (delayPanel, { "delaytime", "feedback", "delaytone", "delaylevel", "delaytoroom" });
        addKnobs (outputPanel, { "lowcut", "highcut", "stereo", "mix", "output" });
        setupSizeKnob();

        for (auto* id : { "walls", "floor", "ceiling", "delaysync" })
        {
            auto c = std::make_unique<Choice>();
            c->id = id;
            c->panel = c->id == "delaysync" ? delayPanel : roomPanel;
            auto* param = processor.state.getParameter (id);
            c->box.addItemList (param->getAllValueStrings(), 1);
            c->box.setTitle (param->getName (64));
            c->box.setTooltip (tooltipFor (id));
            c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.state, id, c->box);
            addAndMakeVisible (c->box);
            choices.push_back (std::move (c));
        }

        setupToggle (freeze, "freeze", "Freeze");
        setupToggle (delayOn, "delayon", "On");
        setupToggle (pingPong, "pingpong", "Ping-pong");
        setupToggle (bypass, "bypass", "Bypass");
        bypass.getProperties().set ("kind", "chip");
        bypass.setTooltip ("Passes the dry sound through");

        for (auto* b : { &pingButton, &view3d, &viewPlan })
        {
            b->getProperties().set ("kind", "pill");
            addAndMakeVisible (*b);
        }
        pingButton.setTooltip ("Sends a pulse through the drawing, without sound");
        pingButton.onClick = [this] { room.ping(); };
        view3d.setTooltip ("Perspective view");
        viewPlan.setTooltip ("View from above");
        view3d.onClick = [this] { room.setPlan (false); updateViewButtons(); };
        viewPlan.onClick = [this] { room.setPlan (true); updateViewButtons(); };

        for (auto* b : { &previousPreset, &nextPreset })
        {
            b->getProperties().set ("kind", "arrow");
            addAndMakeVisible (*b);
        }
        previousPreset.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9"));
        nextPreset.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xba"));
        previousPreset.setTitle ("Previous preset");
        nextPreset.setTitle ("Next preset");
        previousPreset.setTooltip ("Previous preset");
        nextPreset.setTooltip ("Next preset");
        previousPreset.onClick = [this] { stepPreset (-1); };
        nextPreset.onClick = [this] { stepPreset (1); };
        presetButton.setTooltip ("Choose a preset. An asterisk means it was changed");
        presetButton.onClick = [this] { showPresetMenu(); };
        addAndMakeVisible (presetButton);

        for (int s = 0; s < numSkins; ++s)
            layoutBox.addItem (utf8 (skinName (s)), s + 1);
        layoutBox.setTitle ("Layout");
        layoutBox.setTooltip ("Look of the window");
        layoutBox.onChange = [this] {
            storeSkin (processor.state, layoutBox.getSelectedId() - 1);
            applySkin();
        };
        addAndMakeVisible (layoutBox);

        lastOnsets = processor.telemetry().onsets.load();
        setSize (W, H);
        applySkin();
        updateViewButtons();
        poll (0.0);
    }

    ~Content() override { setLookAndFeel (nullptr); }

    void poll (double seconds)
    {
        if (loadSkin (processor.state) != skinIndex)
            applySkin();

        // Só refaz a conta da sala quando algum valor muda.
        const auto p = processor.params();
        const auto name = processor.state.state.getProperty (presets::nameProperty).toString();
        std::array<float, SalaDef::numParams + 1> now {};
        for (std::size_t i = 0; i < SalaDef::numParams; ++i)
            now[i] = processor.state.getRawParameterValue (SalaDef::specs()[i].id)->load();
        now.back() = static_cast<float> (p.bpm);
        if (now != snapshot || name != presetName || ! ready)
        {
            snapshot = now;
            presetName = name;
            ready = true;
            sceneChanged (p);
        }

        const auto& t = processor.telemetry();
        const unsigned onsets = t.onsets.load();
        sinceOnset += seconds;
        if (onsets != lastOnsets && sinceOnset > 0.28)
        {
            const float db = juce::Decibels::gainToDecibels (t.onsetLevel.load(), -80.0f);
            room.ping (juce::jmap (juce::jlimit (-46.0f, -8.0f, db), -46.0f, -8.0f, 0.4f, 1.0f));
            sinceOnset = 0.0;
        }
        lastOnsets = onsets;
        room.setBypassed (bypass.getToggleState());
        room.tick (seconds, bypass.getToggleState() ? 0.0f : t.late.load());
        response.setPlayheads (room.playheads());

        // Subida instantânea, queda suave.
        const auto fall = static_cast<float> (std::exp (-seconds * 4.5));
        const float in = juce::jmax (processor.takeInputPeak(), inLevel * fall), out = juce::jmax (processor.takeOutputPeak(), outLevel * fall);
        if (juce::jmax (in, out, juce::jmax (inLevel, outLevel)) > 5.0e-4f)
            repaint (meterArea);
        inLevel = in;
        outLevel = out;
    }

    //==============================================================================
    void resized() override
    {
        layoutBox.setBounds (W - 190, 18, 160, 28);
        meterArea = { W - 470, 8, 200, headerH - 16 };
        bypass.setBounds (W - 578, 18, 92, 28);
        previousPreset.setBounds (366, 20, 24, 24);
        presetButton.setBounds (396, 18, 252, 28);
        nextPreset.setBounds (654, 20, 24, 24);

        const bool mirrored = skinIndex == tweed; // no Tweed o painel da sala fica à esquerda
        const int margin = mirrored ? 34 : 20;
        auto r = juce::Rectangle<int> (margin, headerH + (mirrored ? 18 : 12), W - 2 * margin, H - headerH - (mirrored ? 32 : 26));
        auto controls = r.removeFromBottom (166);
        cabinet = r;
        r.removeFromBottom (mirrored ? 24 : 12);
        cabinet = r.expanded (14, 10);

        auto side = mirrored ? r.removeFromLeft (roomPanelW) : r.removeFromRight (roomPanelW);
        if (mirrored)
            r.removeFromLeft (12);
        else
            r.removeFromRight (12);
        constexpr int graphH = 136;
        response.setBounds (r.removeFromBottom (graphH));
        r.removeFromBottom (12);
        room.setBounds (r);
        bands.setBounds (side.removeFromBottom (graphH));
        side.removeFromBottom (12);
        areas[roomPanel] = side;

        controlsArea = controls;
        if (skinIndex == oficina)
            controls.reduce (12, 9);
        constexpr int gap = 12;
        const int cell = (controls.getWidth() - 2 * gap) / 17;
        areas[reverbPanel] = controls.removeFromLeft (cell * 7);
        controls.removeFromLeft (gap);
        areas[outputPanel] = controls.removeFromRight (cell * 5);
        controls.removeFromRight (gap);
        areas[delayPanel] = controls;

        readouts.setBounds (room.getBounds());
        auto top = room.getBounds().reduced (12).removeFromTop (24);
        pingButton.setBounds (top.removeFromRight (64));
        top.removeFromRight (10);
        viewPlan.setBounds (top.removeFromRight (56));
        top.removeFromRight (2);
        view3d.setBounds (top.removeFromRight (44));

        for (int p : { reverbPanel, delayPanel, outputPanel })
            layoutKnobRow (p, area (p).reduced (6, 0).withTrimmedTop (titleH() + 8).withTrimmedBottom (8));
        auto title = areas[reverbPanel].withHeight (titleH()).reduced (12, 0);
        freeze.setBounds (title.removeFromRight (74).withSizeKeepingCentre (74, 22));
        title = areas[delayPanel].withHeight (titleH()).reduced (12, 0);
        pingPong.setBounds (title.removeFromRight (84).withSizeKeepingCentre (84, 22));
        title.removeFromRight (8);
        choice ("delaysync").box.setBounds (title.removeFromRight (104).withSizeKeepingCentre (104, 22));
        title.removeFromRight (8);
        delayOn.setBounds (title.removeFromRight (42).withSizeKeepingCentre (42, 22));

        layoutRoomPanel();
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = palette (skinIndex);
        g.fillAll (p.background);
        if (skinIndex == tweed)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2820), W * 0.5f, 0.0f, p.background, W * 0.5f, H * 0.7f, true));
            g.fillAll();
        }
        paintHeader (g);
        if (skinIndex == oficina)
            paintWood (g, controlsArea.toFloat());
        if (skinIndex == tweed)
            paintTweedCabinet (g);
        for (int i = 0; i < numPanels; ++i)
            paintPanel (g, i);
        paintRoomPanelDetails (g);

        // Moldura das telas.
        for (const auto& r : { room.getBounds(), response.getBounds(), bands.getBounds() })
        {
            g.setColour (juce::Colours::black);
            g.drawRect (r.expanded (2), 2);
            g.setColour ((skinIndex == oficina ? gold : juce::Colours::white).withAlpha (skinIndex == oficina ? 0.45f : 0.12f));
            g.drawRect (r.expanded (3), 1);
        }
    }

private:
    struct Knob
    {
        juce::String id;
        int panel = 0;
        juce::Slider slider;
        juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::String id;
        int panel = 0;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    struct Toggle final : juce::TextButton
    {
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    };

    // Números sobre a sala. Não recebe o mouse.
    struct Readouts final : juce::Component
    {
        Content* owner = nullptr;
        void paint (juce::Graphics& g) override { owner->paintReadouts (g, getLocalBounds()); }
    };

    juce::Rectangle<int> area (int panel) const { return areas[static_cast<std::size_t> (panel)]; }
    int titleH() const { return skinIndex == tweed ? 32 : 36; }

    //==============================================================================
    void styleKnob (Knob& k, const juce::String& label)
    {
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        k.name.setText (upper (label), juce::dontSendNotification);
        for (auto* l : { &k.name, &k.value })
        {
            l->setJustificationType (juce::Justification::centred);
            l->setBorderSize ({ 0, 0, 0, 0 });
            l->setMinimumHorizontalScale (0.8f);
            addAndMakeVisible (*l);
        }
        k.name.setInterceptsMouseClicks (false, false);
        k.name.setFont (smallCaps (10.5f, 0.06f));
        k.value.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 11.0f, juce::Font::plain)));
        addAndMakeVisible (k.slider);
    }

    void addKnobs (int panel, std::initializer_list<const char*> ids)
    {
        for (auto* id : ids)
        {
            auto k = std::make_unique<Knob>();
            k->id = id;
            k->panel = panel;
            const auto spec = std::find_if (SalaDef::specs().begin(), SalaDef::specs().end(), [&] (const ParamSpec& s) { return k->id == s.id; });
            styleKnob (*k, utf8 (spec->label));
            k->slider.setTitle (utf8 (spec->name));
            k->slider.setTooltip (tooltipFor (k->id));
            k->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.state, id, k->slider);
            k->value.setEditable (false, true); // duplo clique para digitar
            k->value.onTextChange = [this, raw = k.get()] {
                raw->slider.setValue (raw->slider.getValueFromText (raw->value.getText()));
                refreshValues();
            };
            knobs.push_back (std::move (k));
        }
    }

    // Size não é parâmetro: escala as três dimensões juntas, mantendo a proporção.
    void setupSizeKnob()
    {
        styleKnob (size, "Size");
        size.panel = roomPanel;
        size.slider.setTitle ("Room Size");
        size.slider.setTooltip ("Scales width, length and height together");
        juce::NormalisableRange<double> range (8.0, 48000.0);
        range.setSkewForCentre (std::sqrt (8.0 * 48000.0));
        size.slider.setNormalisableRange (range);
        static const char* ids[] { "width", "length", "height" };
        for (std::size_t i = 0; i < 3; ++i)
            dimensions[i] = std::make_unique<juce::ParameterAttachment> (*processor.state.getParameter (ids[i]), [] (float) {});
        size.slider.onDragStart = [this] {
            sizing = true;
            sizeBase = processor.params();
            for (auto& d : dimensions)
                d->beginGesture();
        };
        size.slider.onDragEnd = [this] {
            for (auto& d : dimensions)
                d->endGesture();
            sizing = false;
        };
        size.slider.onValueChange = [this] {
            const auto base = sizing ? sizeBase : processor.params();
            const double dims[] { base.width, base.length, base.height }, top[] { 40.0, 60.0, 20.0 };
            double k = std::cbrt (size.slider.getValue() / (dims[0] * dims[1] * dims[2]));
            for (std::size_t i = 0; i < 3; ++i)
                k = juce::jmin (k, top[i] / dims[i]);
            for (std::size_t i = 0; i < 3; ++i)
                k = juce::jmax (k, 2.0 / dims[i]);
            for (std::size_t i = 0; i < 3; ++i)
            {
                const auto v = static_cast<float> (juce::jlimit (2.0, top[i], dims[i] * k));
                if (sizing)
                    dimensions[i]->setValueAsPartOfGesture (v);
                else
                    dimensions[i]->setValueAsCompleteGesture (v);
            }
        };
    }

    void setupToggle (Toggle& b, const char* id, const juce::String& text)
    {
        b.setButtonText (text);
        b.setTitle (processor.state.getParameter (id)->getName (64));
        b.setClickingTogglesState (true);
        b.getProperties().set ("kind", "pill");
        b.setTooltip (tooltipFor (id));
        b.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (processor.state, id, b);
        addAndMakeVisible (b);
    }

    Choice& choice (const juce::String& id)
    {
        for (auto& c : choices)
            if (c->id == id)
                return *c;
        jassertfalse;
        return *choices.front();
    }

    //==============================================================================
    void sceneChanged (const sala::Params& p)
    {
        scene.update (p);
        room.setScene (scene);
        response.setScene (scene);
        bands.setScene (scene);
        if (! sizing)
            size.slider.setValue (scene.volume(), juce::dontSendNotification);
        refreshValues();

        const auto* preset = currentPreset();
        presetButton.setButtonText ((preset != nullptr ? utf8 (preset->name) : presetName) + (preset != nullptr && isModified (*preset) ? " *" : ""));
        readouts.repaint();
        repaint (areas[roomPanel]);
    }

    void refreshValues()
    {
        for (auto& k : knobs)
        {
            auto text = k->slider.getTextFromValue (k->slider.getValue());
            const bool level = k->id == "early" || k->id == "late" || k->id == "delaylevel";
            if (level && k->slider.getValue() <= -35.95)
                text = "Off";
            if (k->id == "delaytime")
            {
                const bool synced = scene.p.delaySync != 0;
                if (synced)
                    text = juce::String (juce::roundToInt (SalaDef::delaySeconds (scene.p) * 1000.0)) + " ms";
                k->slider.setAlpha (synced ? 0.45f : 1.0f);
            }
            if (! k->value.isBeingEdited())
                k->value.setText (text, juce::dontSendNotification);
        }
        const double v = scene.volume();
        size.value.setText (volumeText (v), juce::dontSendNotification);
    }

    //==============================================================================
    const FactoryPreset* currentPreset() const
    {
        return presetName.isEmpty() ? &sala::factoryPresets().front() : sala::findPreset (presetName);
    }

    bool isModified (const FactoryPreset& preset) const
    {
        for (const auto& s : SalaDef::specs())
        {
            auto* param = processor.state.getParameter (s.id);
            float wanted = param->getDefaultValue();
            for (const auto& [key, value] : preset.values)
                if (juce::String (key) == s.id)
                    wanted = param->convertTo0to1 (value);
            if (std::abs (param->getValue() - wanted) > 1.0e-3f)
                return true;
        }
        return false;
    }

    void loadPreset (const FactoryPreset& preset)
    {
        presets::apply (processor.state, preset);
        poll (0.0);
        room.ping (0.9f); // mostra logo como a sala nova responde
    }

    void stepPreset (int direction)
    {
        const auto& list = sala::factoryPresets();
        const auto* now = currentPreset();
        const int count = static_cast<int> (list.size());
        const int index = now == nullptr ? 0 : static_cast<int> (now - list.data());
        loadPreset (list[static_cast<std::size_t> ((index + direction + count) % count)]);
    }

    void showPresetMenu()
    {
        const auto& list = sala::factoryPresets();
        const auto* now = currentPreset();
        juce::PopupMenu menu;
        menu.setLookAndFeel (&lookAndFeel);
        for (std::size_t i = 0; i < list.size();)
        {
            const juce::String category (list[i].category);
            juce::PopupMenu sub;
            bool holdsCurrent = false;
            for (; i < list.size() && category == list[i].category; ++i)
            {
                holdsCurrent = holdsCurrent || &list[i] == now;
                sub.addItem (static_cast<int> (i) + 1, utf8 (list[i].name), true, &list[i] == now);
            }
            menu.addSubMenu (category, sub, true, nullptr, holdsCurrent);
        }
        juce::Component::SafePointer<Content> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton).withMinimumWidth (presetButton.getWidth()),
                            [safe] (int result) {
                                if (safe != nullptr && result > 0)
                                    safe->loadPreset (sala::factoryPresets()[static_cast<std::size_t> (result - 1)]);
                            });
    }

    void updateViewButtons()
    {
        view3d.setToggleState (! room.isPlan(), juce::dontSendNotification);
        viewPlan.setToggleState (room.isPlan(), juce::dontSendNotification);
    }

    //==============================================================================
    juce::Colour bodyColour (int panel) const
    {
        if (skinIndex == estudio)
            return juce::Colour (0xff2a2c2e);
        if (skinIndex == tweed)
            return tweedCream;
        const auto& c = palette (oficina).pedal;
        return panel == roomPanel ? juce::Colour (0xff1a1714)
                                  : (panel == reverbPanel ? c[3].darker (0.35f) : (panel == delayPanel ? c[4] : c[5].darker (0.12f)));
    }

    juce::Colour bandColour (int panel) const // faixa do título no Tweed
    {
        const auto& c = palette (tweed).pedal;
        return panel == roomPanel ? c[1] : (panel == reverbPanel ? c[3] : (panel == delayPanel ? c[4] : c[5]));
    }

    juce::Colour inkColour (int panel) const
    {
        return skinIndex == estudio ? palette (estudio).text : (skinIndex == tweed ? tweedInk : inkFor (bodyColour (panel)));
    }

    void applySkin()
    {
        skinIndex = loadSkin (processor.state);
        const auto& p = palette (skinIndex);
        lookAndFeel.setSkin (skinIndex);
        lookAndFeel.setColour (juce::TooltipWindow::backgroundColourId, p.header.darker (0.2f));
        lookAndFeel.setColour (juce::TooltipWindow::textColourId, p.text);
        lookAndFeel.setColour (juce::TooltipWindow::outlineColourId, p.accent.withAlpha (0.6f));
        layoutBox.setSelectedId (skinIndex + 1, juce::dontSendNotification);
        styleLayoutBox (layoutBox, skinIndex);
        presetButton.skinIndex = skinIndex;
        room.setSkin (skinIndex);
        response.setSkin (skinIndex);
        bands.setSkin (skinIndex);

        const auto paintKnob = [&] (Knob& k) {
            const auto ink = inkColour (k.panel);
            k.name.setColour (juce::Label::textColourId, ink);
            k.value.setColour (juce::Label::textColourId, skinIndex == estudio ? p.accent.withAlpha (0.95f) : ink.withAlpha (0.8f));
            k.value.setColour (juce::Label::textWhenEditingColourId, ink);
            k.value.setColour (juce::Label::outlineWhenEditingColourId, ink.withAlpha (0.5f));
            k.slider.setColour (juce::Slider::rotarySliderOutlineColourId, ink);
        };
        for (auto& k : knobs)
            paintKnob (*k);
        paintKnob (size);

        for (auto& c : choices)
        {
            const auto ink = c->panel == delayPanel && skinIndex == tweed ? tweedCream : inkColour (c->panel);
            c->box.setColour (juce::ComboBox::backgroundColourId, skinIndex == estudio ? juce::Colour (0xff0d0e0f) : juce::Colours::black.withAlpha (skinIndex == tweed && c->panel == roomPanel ? 0.07f : 0.2f));
            c->box.setColour (juce::ComboBox::outlineColourId, ink.withAlpha (0.35f));
            c->box.setColour (juce::ComboBox::textColourId, ink);
            c->box.setColour (juce::ComboBox::arrowColourId, ink);
        }

        const auto pill = [&] (juce::TextButton& b, juce::Colour off, juce::Colour offText, juce::Colour on, juce::Colour onText) {
            b.setColour (juce::TextButton::buttonColourId, off);
            b.setColour (juce::TextButton::textColourOffId, offText);
            b.setColour (juce::TextButton::buttonOnColourId, on);
            b.setColour (juce::TextButton::textColourOnId, onText);
        };
        for (auto* b : { &freeze, &delayOn, &pingPong })
        {
            const int panel = b == &freeze ? reverbPanel : delayPanel;
            if (skinIndex == estudio)
                pill (*b, juce::Colour (0xff0d0e0f), p.dim, p.accent, juce::Colour (0xff141414));
            else if (skinIndex == tweed)
                pill (*b, juce::Colours::black.withAlpha (0.25f), tweedCream.withAlpha (0.8f), tweedCream, tweedInk);
            else
                pill (*b, juce::Colours::black.withAlpha (0.22f), inkColour (panel).withAlpha (0.8f), juce::Colour (0xff1f1a16), p.accent);
        }
        for (auto* b : { &view3d, &viewPlan })
            pill (*b, juce::Colours::black.withAlpha (0.6f), juce::Colour (0xffc9bfb0), p.accent, inkFor (p.accent));
        pill (pingButton, p.accent, inkFor (p.accent), p.accent, inkFor (p.accent));

        resized();
        repaint();
    }

    //==============================================================================
    void placeKnob (Knob& k, juce::Rectangle<int> cell, int maxKnob)
    {
        const int d = juce::jmin (maxKnob, cell.getWidth() - 4, cell.getHeight() - 32);
        auto r = cell.withSizeKeepingCentre (cell.getWidth(), d + 32);
        k.slider.setBounds (r.removeFromTop (d).withSizeKeepingCentre (d, d));
        r.removeFromTop (2);
        k.name.setBounds (r.removeFromTop (15));
        k.value.setBounds (r.removeFromTop (15));
    }

    void layoutKnobRow (int panel, juce::Rectangle<int> area)
    {
        int count = 0;
        for (auto& k : knobs)
            count += k->panel == panel ? 1 : 0;
        const int cell = area.getWidth() / count;
        area = area.withSizeKeepingCentre (cell * count, area.getHeight());
        for (auto& k : knobs)
            if (k->panel == panel)
                placeKnob (*k, area.removeFromLeft (cell), 64);
    }

    void layoutRoomPanel()
    {
        auto r = areas[roomPanel].withTrimmedTop (titleH()).reduced (14, 6);
        auto rows = r.removeFromBottom (108);
        for (auto* id : { "walls", "floor", "ceiling" })
        {
            auto row = rows.removeFromTop (36).withSizeKeepingCentre (rows.getWidth(), 26);
            row.removeFromLeft (100);
            choice (id).box.setBounds (row);
        }
        const auto dims = r.removeFromBottom (juce::jmin (112, r.getHeight() * 44 / 100));
        placeKnob (size, r, 124);
        layoutKnobRow (roomPanel, dims);
    }

    //==============================================================================
    void paintHeader (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto header = juce::Rectangle<int> (0, 0, W, headerH);
        if (skinIndex == estudio)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2c2e), 0, 0, juce::Colour (0xff1b1c1d), 0, headerH, false));
            g.fillRect (header);
            g.setColour (juce::Colours::black);
            g.drawHorizontalLine (headerH - 1, 0, W);
        }
        else if (skinIndex == oficina)
        {
            g.setColour (p.header);
            g.fillRect (header);
        }
        else
        {
            g.setColour (juce::Colour (0xff4a3329));
            g.drawHorizontalLine (headerH - 1, 34, W - 34);
        }

        const int left = skinIndex == tweed ? 34 : 24;
        const auto title = skinIndex == tweed ? juce::String ("Sala") : juce::String ("SALA");
        const auto font = titleFont (skinIndex, skinIndex == tweed ? 34.0f : 30.0f);
        g.setColour (p.accent);
        g.setFont (font);
        g.drawText (title, left, 0, 200, headerH, juce::Justification::centredLeft);
        const int x = left + static_cast<int> (juce::GlyphArrangement::getStringWidth (font, title)) + 16;
        g.setColour (p.dim);
        g.setFont (smallCaps (11.0f, 0.2f));
        g.drawText ("ROOM REVERB + DELAY", x, 0, 360 - x, headerH, juce::Justification::centredLeft);
        g.setFont (smallCaps (10.0f, 0.25f));
        g.drawText ("LAYOUT", W - 262, 18, 64, 28, juce::Justification::centredRight);
        paintMeters (g);
    }

    void paintMeters (juce::Graphics& g)
    {
        const auto& p = palette (skinIndex);
        const auto toPos = [] (float peak) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -60.0f) + 60.0f) / 63.0f); };
        const std::pair<const char*, float> meters[] { { "INPUT", inLevel }, { "OUTPUT", outLevel } };
        if (skinIndex == estudio)
        {
            auto r = meterArea.toFloat();
            const float w = (r.getWidth() - 10.0f) / 2.0f;
            for (const auto& [label, level] : meters)
            {
                const auto m = r.removeFromLeft (w);
                r.removeFromLeft (10.0f);
                const auto ink = juce::Colour (0xff3a3026);
                g.setColour (juce::Colour (0xffefe3c2));
                g.fillRoundedRectangle (m, 3.0f);
                g.setColour (juce::Colour (0xff6b5a3a));
                g.drawRoundedRectangle (m, 3.0f, 1.0f);
                g.setColour (ink);
                g.setFont (smallCaps (8.5f, 0.2f));
                g.drawText (label, m.reduced (6.0f, 3.0f), juce::Justification::topLeft);
                g.setColour (juce::Colour (0xffc0392b));
                g.drawText ("+3", m.reduced (6.0f, 3.0f), juce::Justification::topRight);
                const juce::Point<float> pivot (m.getCentreX(), m.getBottom() + 8.0f);
                const float len = m.getHeight() + 2.0f, a = -0.7f + 1.4f * toPos (level);
                juce::Path arc;
                arc.addCentredArc (pivot.x, pivot.y, len - 8.0f, len - 8.0f, 0.0f, -0.7f, 0.7f, true);
                g.setColour (ink);
                g.strokePath (arc, juce::PathStrokeType (1.0f));
                juce::Graphics::ScopedSaveState saved (g);
                g.reduceClipRegion (m.toNearestInt());
                g.setColour (juce::Colour (0xff1a1a1a));
                g.drawLine (pivot.x, pivot.y, pivot.x + len * std::sin (a), pivot.y - len * std::cos (a), 1.4f);
            }
            return;
        }
        auto r = meterArea.toFloat().withSizeKeepingCentre (static_cast<float> (meterArea.getWidth()), 26.0f);
        for (const auto& [label, level] : meters)
        {
            auto row = r.removeFromTop (11.0f);
            r.removeFromTop (4.0f);
            g.setColour (p.dim);
            g.setFont (smallCaps (8.5f, 0.2f));
            g.drawText (label, row.removeFromLeft (52.0f), juce::Justification::centredLeft);
            const auto bar = row.reduced (0.0f, 2.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (bar, 2.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7bbf5a), bar.getX(), 0, juce::Colour (0xffe8463a), bar.getRight(), 0, false));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * toPos (level)), 2.0f);
        }
    }

    void paintTweedCabinet (juce::Graphics& g)
    {
        const auto b = cabinet.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 12.0f);
        g.setColour (juce::Colour (0xffcfb27a));
        g.fillRoundedRectangle (b, 12.0f);
        {
            juce::Graphics::ScopedSaveState saved (g);
            juce::Path clip;
            clip.addRoundedRectangle (b, 12.0f);
            g.reduceClipRegion (clip);
            for (float x = b.getX() - b.getHeight(); x < b.getRight(); x += 5.0f)
            {
                g.setColour (juce::Colour (0x33704a1e));
                g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.6f);
                g.setColour (juce::Colour (0x18ffffff));
                g.drawLine (x + 2.5f, b.getBottom(), x + 2.5f + b.getHeight(), b.getY(), 1.0f);
            }
        }
        g.setColour (juce::Colour (0xff4a3020));
        g.drawRoundedRectangle (b, 12.0f, 3.0f);
    }

    void paintPanel (juce::Graphics& g, int panel)
    {
        const auto b = area (panel).toFloat();
        const auto body = bodyColour (panel), ink = inkColour (panel);
        const auto titleArea = area (panel).withHeight (titleH()).reduced (14, 0);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 8.0f);

        if (skinIndex == estudio)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35373a), b.getX(), b.getY(), juce::Colour (0xff222426), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 4.0f);
            juce::Random rnd (panel + 3);
            for (float y = b.getY() + 2.0f; y < b.getBottom() - 2.0f; y += 1.5f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.012f + rnd.nextFloat() * 0.018f));
                g.drawHorizontalLine (static_cast<int> (y), b.getX() + 2.0f, b.getRight() - 2.0f);
            }
            g.setColour (juce::Colours::black);
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
            g.drawHorizontalLine (titleArea.getBottom(), b.getX() + 10.0f, b.getRight() - 10.0f);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.drawHorizontalLine (titleArea.getBottom() + 1, b.getX() + 10.0f, b.getRight() - 10.0f);
            g.setColour (ink);
            g.setFont (titleFont (estudio, 17.0f));
            g.drawText (upper (panelTitle (panel)), titleArea, juce::Justification::centredLeft);
        }
        else if (skinIndex == tweed)
        {
            g.setColour (body);
            g.fillRoundedRectangle (b, 8.0f);
            juce::Path band;
            band.addRoundedRectangle (b.getX(), b.getY(), b.getWidth(), static_cast<float> (titleH()), 8.0f, 8.0f, true, true, false, false);
            g.setColour (bandColour (panel));
            g.fillPath (band);
            g.setColour (tweedCream);
            g.setFont (titleFont (tweed, 21.0f));
            g.drawText (panelTitle (panel), titleArea, juce::Justification::centredLeft);
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawRoundedRectangle (b, 8.0f, 1.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (body.brighter (0.12f), b.getX(), b.getY(), body.darker (0.25f), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 8.0f);
            drawSpeckles (g, b.reduced (3.0f), panel, panel == roomPanel ? 2.0f : 7.0f);
            g.setColour (panel == roomPanel ? gold.withAlpha (0.8f) : juce::Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (b.reduced (panel == roomPanel ? 4.0f : 1.0f), panel == roomPanel ? 6.0f : 8.0f, 1.2f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawRoundedRectangle (b, 8.0f, 1.2f);
            if (panel != roomPanel)
                for (const auto& pt : { b.getBottomLeft() + juce::Point<float> (8, -8), b.getBottomRight() + juce::Point<float> (-8, -8) })
                    drawScrew (g, pt, 3.0f, body.interpolatedWith (juce::Colours::grey, 0.6f));
            g.setColour (panel == roomPanel ? juce::Colour (0xffe2c87a) : ink);
            g.setFont (titleFont (oficina, 21.0f));
            g.drawText (upper (panelTitle (panel)), titleArea.translated (0, 2), juce::Justification::centredLeft);
        }
    }

    void paintRoomPanelDetails (juce::Graphics& g)
    {
        const auto ink = inkColour (roomPanel);
        const std::pair<const char*, int> rows[] { { "walls", scene.p.walls }, { "floor", scene.p.floor }, { "ceiling", scene.p.ceiling } };
        for (const auto& [id, material] : rows)
        {
            const auto box = choice (id).box.getBounds();
            const auto swatch = juce::Rectangle<int> (areas[roomPanel].getX() + 14, box.getY() + 3, 20, box.getHeight() - 6).toFloat();
            const auto colour = sala::materialColour (material);
            g.setGradientFill (juce::ColourGradient (colour.brighter (0.2f), swatch.getTopLeft(), colour.darker (0.35f), swatch.getBottomRight(), false));
            g.fillRoundedRectangle (swatch, 3.0f);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (swatch, 3.0f, 1.0f);
            g.setColour (ink);
            g.setFont (smallCaps (10.5f, 0.08f));
            g.drawText (upper (id), juce::Rectangle<int> (static_cast<int> (swatch.getRight()) + 8, box.getY(), 70, box.getHeight()), juce::Justification::centredLeft);
        }
    }

    void paintReadouts (juce::Graphics& g, juce::Rectangle<int> area)
    {
        const auto& p = palette (skinIndex);
        const auto s = sourcePosition (scene.p), l = listenerPosition (scene.p);
        const double distance = std::sqrt ((s.x - l.x) * (s.x - l.x) + (s.y - l.y) * (s.y - l.y) + (s.z - l.z) * (s.z - l.z));
        const double rt = scene.midRt60(), v = scene.volume();
        const std::pair<const char*, juce::String> items[] {
            { "RT60", scene.p.freeze ? juce::String ("Frozen") : juce::String (rt, rt < 9.995 ? 2 : 1) + " s" },
            { "FIRST REFLECTION", juce::String (scene.firstReflection() * 1000.0, 1) + " ms" },
            { "VOLUME", volumeText (v) },
            { "DISTANCE", juce::String (distance, 1) + " m" } };
        auto column = area.reduced (16, 14).removeFromLeft (150);
        for (const auto& [caption, value] : items)
        {
            g.setColour (juce::Colour (0xffa79c8e));
            g.setFont (smallCaps (9.5f, 0.12f));
            g.drawText (caption, column.removeFromTop (13), juce::Justification::centredLeft);
            g.setColour (juce::Colour (0xfff2ebdf));
            g.setFont (juce::Font (juce::FontOptions (sans(), 21.0f, juce::Font::bold)));
            g.drawText (value, column.removeFromTop (25), juce::Justification::centredLeft);
            column.removeFromTop (11);
        }

        auto foot = area.reduced (16, 10).removeFromBottom (14);
        g.setColour (p.accent);
        g.setFont (smallCaps (10.5f, 0.12f));
        g.drawText ("SLOW MOTION 1/" + juce::String (room.slowMotion()), foot, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xffa79c8e));
        g.setFont (smallCaps (9.0f, 0.1f));
        g.drawText (juce::String::fromUTF8 ("DRAG SPEAKER, HEAD OR WALLS  \xc2\xb7  DRAG THE FLOOR TO ORBIT"), foot, juce::Justification::centredRight);
    }

    //==============================================================================
    SalaProcessor& processor;
    SkinLookAndFeel lookAndFeel;
    sala::RoomView room;
    sala::ResponseView response;
    sala::BandView bands;
    Readouts readouts;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    Knob size;
    std::array<std::unique_ptr<juce::ParameterAttachment>, 3> dimensions;
    bool sizing = false;
    sala::Params sizeBase;
    Toggle freeze, delayOn, pingPong, bypass;
    juce::TextButton pingButton { "Ping" }, view3d { "3D" }, viewPlan { "Plan" };
    juce::TextButton previousPreset, nextPreset;
    PresetButton presetButton;
    juce::ComboBox layoutBox;

    sala::Scene scene;
    std::array<float, SalaDef::numParams + 1> snapshot {};
    juce::String presetName;
    bool ready = false;
    unsigned lastOnsets = 0;
    double sinceOnset = 1.0;
    int skinIndex = -1;
    std::array<juce::Rectangle<int>, numPanels> areas;
    juce::Rectangle<int> meterArea, controlsArea, cabinet;
    float inLevel = 0.0f, outLevel = 0.0f;
    juce::TooltipWindow tooltips { this, 600 };
};

//==============================================================================
SalaEditor::SalaEditor (SalaProcessor& p)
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

SalaEditor::~SalaEditor() = default;

void SalaEditor::resized()
{
    content->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (logicalWidth)));
}

void SalaEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    content->poll (juce::jlimit (0.0, 0.1, (now - lastTick) * 0.001));
    lastTick = now;
}

juce::AudioProcessorEditor* SalaProcessor::createEditor() { return new SalaEditor (*this); }
