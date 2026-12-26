#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

// Descrição de um parâmetro: usada para criar o parâmetro do host e o controle.
// Com "choices" (opções separadas por "|") vira uma chave de opções (variação,
// canal, caixa...): min = 0, max = nº de opções - 1, defaultValue = índice.
struct ParamSpec
{
    const char* id;
    const char* name;     // nome completo, mostrado no host
    const char* label;    // rótulo curto no controle
    float min, max, step, defaultValue;
    int decimals;
    const char* suffix;
    bool logarithmic = false; // frequências
    const char* choices = nullptr;
    int version = 1; // versão do plugin em que o parâmetro surgiu; o AU ordena por ela

    bool isChoice() const { return choices != nullptr; }

    juce::StringArray choiceList() const
    {
        return juce::StringArray::fromTokens (juce::String (juce::CharPointer_UTF8 (choices)), "|", "");
    }
};

// O que o host informa e alguns efeitos usam (andamento, posição no compasso).
struct HostInfo
{
    double bpm = 120.0;
    double ppq = 0.0; // posição em semínimas
    bool playing = false;
};

inline juce::String utf8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

// Acrescenta os parâmetros ao layout. idPrefix/namePrefix servem ao Rig, que junta
// todos os pedais num plugin só ("brasa_drive", "Brasa: Ganho").
inline void addParams (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const std::vector<ParamSpec>& specs,
                       const juce::String& idPrefix = {}, const juce::String& namePrefix = {})
{
    for (const auto& s : specs)
    {
        const juce::ParameterID id { idPrefix + s.id, s.version };
        const auto name = namePrefix + utf8 (s.name);

        if (s.isChoice())
        {
            layout.add (std::make_unique<juce::AudioParameterChoice> (id, name, s.choiceList(),
                                                                      juce::roundToInt (s.defaultValue)));
            continue;
        }

        juce::NormalisableRange<float> range (s.min, s.max, s.step);
        if (s.logarithmic)
            range.setSkewForCentre (std::sqrt (s.min * s.max));

        const int decimals = s.decimals;
        const auto suffix = utf8 (s.suffix);
        auto attributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [decimals, suffix] (float v, int) { return juce::String (v, decimals) + suffix; });

        layout.add (std::make_unique<juce::AudioParameterFloat> (id, name, range, s.defaultValue, attributes));
    }
}

// Parâmetros de um pedal avulso, mais o bypass (o mesmo que o DAW mostra).
inline juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (const std::vector<ParamSpec>& specs)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addParams (layout, specs);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}

// Lê o andamento do host, se houver.
inline HostInfo readHostInfo (juce::AudioProcessor& processor)
{
    HostInfo info;
    if (auto* playHead = processor.getPlayHead())
        if (auto position = playHead->getPosition())
        {
            if (auto bpm = position->getBpm())
                if (*bpm > 20.0 && *bpm < 400.0)
                    info.bpm = *bpm;
            if (auto ppq = position->getPpqPosition())
            {
                info.ppq = *ppq;
                info.playing = position->getIsPlaying();
            }
        }
    return info;
}

// prepare(sampleRate, canal) quando o motor aceita o canal (a Mola usa para o
// estéreo), senão prepare(sampleRate).
template <typename E>
auto prepareEngine (E& e, double sampleRate, int channel, int) -> decltype (e.prepare (sampleRate, channel), void())
{
    e.prepare (sampleRate, channel);
}

template <typename E>
void prepareEngine (E& e, double sampleRate, int, long)
{
    e.prepare (sampleRate);
}
