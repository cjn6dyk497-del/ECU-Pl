#pragma once

#include "PedalInfo.h"
#include "Skin.h"

// Chave de liga/desliga: pedal de metal (Oficina, Tweed) ou alavanca (Estúdio).
class Footswitch final : public juce::Button
{
public:
    Footswitch() : juce::Button ("power") { setClickingTogglesState (true); }
    int skinIndex = skin::oficina;
    bool compact = false; // sem rótulo ao lado

    void paintButton (juce::Graphics&, bool over, bool down) override;
};

// Um pedal com todos os seus controles. O mesmo componente se desenha como
// pedal (card), módulo de rack (rack) ou cabeçote/combo (amp).
class PedalView final : public juce::Component
{
public:
    enum class Shape { card, rack, amp };

    // idPrefix: prefixo dos parâmetros ("brasa_" no Rig, vazio no pedal avulso).
    // powerIsBypass: o parâmetro da chave é "bypass" (1 = desligado).
    PedalView (juce::AudioProcessorValueTreeState&, const PedalInfo&, const juce::String& idPrefix,
               const juce::String& powerParamId, bool powerIsBypass);
    ~PedalView() override;

    void setLook (int skinIndex, Shape);
    bool isOn() const { return power.getToggleState(); }

    std::function<void (int direction)> onMove; // sem ela, as setas de ordem não aparecem
    std::function<void()> onPowerChanged;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct Choice
    {
        juce::String caption;
        std::vector<std::unique_ptr<juce::TextButton>> buttons; // até 3 opções
        std::unique_ptr<juce::ComboBox> combo;                  // mais que 3 opções
        std::unique_ptr<juce::ParameterAttachment> attachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttachment;
    };

    juce::Colour bodyColour() const;
    juce::Colour inkColour() const;
    void applyColours();
    void layoutChoice (Choice&, juce::Rectangle<int>);
    void layoutKnobs (juce::Rectangle<int>, int columns, int maxKnob);
    void layoutKnobRow (juce::Rectangle<int>, int maxKnob);
    void placeKnob (Knob&, juce::Rectangle<int> cell, int maxKnob);

    void layoutCard();
    void layoutRack();
    void layoutAmp();

    void paintCard (juce::Graphics&);
    void paintRack (juce::Graphics&);
    void paintAmp (juce::Graphics&);

    const PedalInfo info;
    const int pedal;
    int skinIndex = skin::oficina;
    Shape shape = Shape::card;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    Footswitch power;
    std::unique_ptr<juce::ParameterAttachment> powerAttachment;
    juce::TextButton moveUp { juce::String::fromUTF8 ("\xe2\x96\xb2") }, moveDown { juce::String::fromUTF8 ("\xe2\x96\xbc") };

    // Áreas calculadas em resized() e usadas em paint().
    juce::Rectangle<int> titleArea, panelArea, grilleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalView)
};
