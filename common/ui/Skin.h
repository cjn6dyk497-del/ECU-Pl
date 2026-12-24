#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>

// Três layouts para o Rig e os pedais avulsos, trocados na própria janela:
//   Oficina (Workshop): pedais martelados sobre madeira, cabeçote de painel dourado.
//   Estúdio (Studio): módulos de rack em aço escovado, chaves de alavanca, VU.
//   Tweed:   combo de tweed com painel cromado, pedais em laca creme.
namespace skin
{
enum Skin { oficina = 0, estudio, tweed, numSkins };

constexpr int numPedalColours = 6; // mesma ordem de rig::Pedal

inline const char* skinName (int s)
{
    static const char* names[] { "Workshop", "Studio", "Tweed" };
    return names[juce::jlimit (0, numSkins - 1, s)];
}

enum class KnobStyle { creamCap, blackCap, chickenHead };

struct Palette
{
    juce::Colour background, header, text, dim, accent;
    juce::Colour knobBody, knobPointer, knobOnPanel;  // knobOnPanel: knob do amp
    juce::Colour pillBackground, pillText, pillOn, pillOnText;
    KnobStyle knobStyle;
    std::array<juce::Colour, numPedalColours> pedal;   // cor de cada gabinete
    juce::String titleFont;
    bool titleItalic;
};

inline juce::String serif() { return juce::Font::getDefaultSerifFontName(); }
inline juce::String sans()  { return juce::Font::getDefaultSansSerifFontName(); }

inline const Palette& palette (int s)
{
    using C = juce::Colour;
    static const Palette p[numSkins] {
        // Oficina
        { C (0xff16120f), C (0xff100d0b), C (0xffefe6da), C (0xff9b8d7e), C (0xffe2b65c),
          C (0xffeee5d0), C (0xff2a221c), C (0xff1b1815),
          C (0x33000000), C (0xffefe6da), C (0xff1f1a16), C (0xffefe6da),
          KnobStyle::creamCap,
          { C (0xffc89b2c), C (0xffa83a2b), C (0xff161311), C (0xff3d7c73), C (0xffe9e1cc), C (0xffcf7240) },
          serif(), false },
        // Estúdio
        { C (0xff121314), C (0xff1e2022), C (0xffe8e4dc), C (0xff8f8a82), C (0xffffb347),
          C (0xff1b1c1d), C (0xfff2f0ea), C (0xff1b1c1d),
          C (0xff0c0d0e), C (0xff8f8a82), C (0xffffb347), C (0xff141414),
          KnobStyle::blackCap,
          { C (0xff2a2c2e), C (0xff2a2c2e), C (0xff2a2c2e), C (0xff2a2c2e), C (0xff2a2c2e), C (0xff2a2c2e) },
          sans(), false },
        // Tweed
        { C (0xff1d1411), C (0xff1d1411), C (0xfff1e7d2), C (0xffbfae95), C (0xffe9c46a),
          C (0xff1c1512), C (0xffefe6da), C (0xff1c1512),
          C (0xffe2d6bc), C (0xff3a2a22), C (0xff7a1f2b), C (0xfff1e7d2),
          KnobStyle::chickenHead,
          { C (0xff8a6418), C (0xff7a1f2b), C (0xffd9c08a), C (0xff2f5f57), C (0xff34466b), C (0xff9a4b22) },
          serif(), true },
    };
    return p[juce::jlimit (0, numSkins - 1, s)];
}

// Maiúsculas que também convertem as letras acentuadas do português.
inline juce::String upper (const juce::String& text)
{
    static const juce::String lower = juce::String::fromUTF8 ("\xc3\xa1\xc3\xa0\xc3\xa2\xc3\xa3\xc3\xa9\xc3\xaa\xc3\xad\xc3\xb3\xc3\xb4\xc3\xb5\xc3\xba\xc3\xa7");
    static const juce::String upperCase = juce::String::fromUTF8 ("\xc3\x81\xc3\x80\xc3\x82\xc3\x83\xc3\x89\xc3\x8a\xc3\x8d\xc3\x93\xc3\x94\xc3\x95\xc3\x9a\xc3\x87");
    return text.replaceCharacters (lower, upperCase).toUpperCase();
}

// Texto legível sobre uma cor de fundo.
inline juce::Colour inkFor (juce::Colour bg)
{
    return bg.getPerceivedBrightness() > 0.62f ? juce::Colour (0xff221a14) : juce::Colour (0xfff4ecdf);
}

inline juce::Font titleFont (int s, float height)
{
    const auto& pal = palette (s);
    auto options = juce::FontOptions (pal.titleFont, height, pal.titleItalic ? juce::Font::bold | juce::Font::italic
                                                                             : juce::Font::bold);
    if (s == estudio)
        options = options.withKerningFactor (0.18f);
    return juce::Font (options);
}

inline juce::Font smallCaps (float height, float kerning = 0.12f)
{
    return juce::Font (juce::FontOptions (sans(), height, juce::Font::bold).withKerningFactor (kerning));
}

// Layout guardado no estado do plugin (vai junto com o projeto do DAW).
int loadSkin (const juce::AudioProcessorValueTreeState&);
void storeSkin (juce::AudioProcessorValueTreeState&, int);

void styleLayoutBox (juce::ComboBox&, int skinIndex);

// Tábua de madeira com veios (fundo do layout Workshop).
void paintWood (juce::Graphics&, juce::Rectangle<float>);

// Desenho dos controles conforme o layout escolhido.
class SkinLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    SkinLookAndFeel();

    void setSkin (int s);
    int getSkin() const { return skinIndex; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    void drawComboBox (juce::Graphics&, int width, int height, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

private:
    int skinIndex = oficina;
};
} // namespace skin
