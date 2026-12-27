// Gera as imagens do Rig 2 e confere presets, volume, bypass, trilha mono, estado, estalos e a janela.
//   rig2_snapshot <pasta de saída> [-contas] [-imagens] [-janela]   (sem opção: tudo)
#include "../plugins/Rig2/Rig2Editor.h"
#include "../plugins/Rig2/Rig2Presets.h"
#include "../plugins/Rig2/Rig2Widgets.h"

#include <iostream>
#include <set>

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what)
{
    if (! ok)
    {
        std::cout << "FALHOU " << what << std::endl;
        ++failures;
    }
}

void wait (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

template <typename T>
T* findTitled (juce::Component& c, const juce::String& title, int below = 0) // below: só o que está abaixo desta altura da janela
{
    for (auto* child : c.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (child))
            if (t->getTitle() == title && t->isVisible() && t->getTopLevelComponent()->getLocalPoint (t, juce::Point<int>()).y >= below)
                return t;
        if (auto* t = findTitled<T> (*child, title, below))
            return t;
    }
    return nullptr;
}

using rig2::ui::setValue;
using rig2::ui::valueOf;

void apply (Rig2Processor& p, const rig2::RigPreset& preset)
{
    rig2::applyPreset (p.state, preset, [&p] (const juce::String& chain) { p.setChain (Rig2Processor::chainFromString (chain)); });
}

// Guitarra simulada: acordes e notas soltas em cordas dedilhadas.
juce::AudioBuffer<float> guitar (double fs, double seconds, float peak = 0.3f)
{
    const int n = static_cast<int> (fs * seconds);
    juce::AudioBuffer<float> out (2, n);
    out.clear();
    juce::Random rnd (3);
    const double notes[] { 82.4, 110, 146.8, 196, 246.9, 329.6, 164.8, 220 };
    for (int k = 0; k < static_cast<int> (seconds / 0.5); ++k)
    {
        const int voices = k % 2 == 0 ? 3 : 1;
        for (int v = 0; v < voices; ++v)
        {
            const double f = notes[(k * 3 + v * 2) % 8];
            std::vector<float> string (static_cast<std::size_t> (fs / f));
            float soft = 0.0f;
            for (auto& s : string)
                s = soft += 0.25f * (rnd.nextFloat() * 2.0f - 1.0f - soft);
            std::size_t at = 0;
            for (int i = static_cast<int> (k * 0.5 * fs); i < n; ++i)
            {
                const auto next = (at + 1) % string.size();
                const float y = string[at];
                string[at] = 0.4985f * (string[at] + string[next]);
                at = next;
                const float window = juce::jlimit (0.0f, 1.0f, static_cast<float> ((k * 0.5 + 0.9) * fs - i) / static_cast<float> (0.1 * fs));
                out.addSample (0, i, y * window);
            }
        }
    }
    out.applyGain (peak / juce::jmax (1.0e-6f, out.getMagnitude (0, n)));
    out.copyFrom (1, 0, out, 0, 0, n);
    return out;
}

void run (Rig2Processor& p, juce::AudioBuffer<float>& audio, int block)
{
    juce::MidiBuffer midi;
    for (int i = 0; i < audio.getNumSamples(); i += block)
    {
        juce::AudioBuffer<float> part (audio.getArrayOfWritePointers(), audio.getNumChannels(), i, juce::jmin (block, audio.getNumSamples() - i));
        p.processBlock (part, midi);
    }
}

double rmsDb (const juce::AudioBuffer<float>& a, int from)
{
    double sum = 0;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = from; i < a.getNumSamples(); ++i)
            sum += juce::square (static_cast<double> (a.getSample (c, i)));
    return 10.0 * std::log10 (sum / ((a.getNumSamples() - from) * a.getNumChannels()) + 1.0e-20);
}

double worstStep (const juce::AudioBuffer<float>& a, int from, int to)
{
    double worst = 0;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = juce::jmax (2, from); i < juce::jmin (to, a.getNumSamples()); ++i)
            worst = juce::jmax (worst, std::abs (static_cast<double> (a.getSample (c, i)) - 2.0 * a.getSample (c, i - 1) + a.getSample (c, i - 2)));
    return worst;
}

void prepare (Rig2Processor& p, int channels, double fs, int block)
{
    p.releaseResources();
    p.setPlayConfigDetails (channels, channels, fs, block);
    p.prepareToPlay (fs, block);
}

void numbers()
{
    constexpr double fs = 48000.0;
    auto owner = std::make_unique<Rig2Processor>();
    auto& p = *owner;
    std::vector<FactoryPreset> plain;
    std::set<juce::String> names;
    for (const auto& r : rig2::factoryPresets())
    {
        plain.push_back (r.values);
        check (names.insert (utf8 (r.values.name)).second, juce::String ("nome repetido: ") + r.values.name);
        if (r.chain != nullptr)
            check (Rig2Processor::chainToString (Rig2Processor::chainFromString (r.chain)) == r.chain, juce::String ("cadeia invalida: ") + r.values.name);
        // Todo pedal que o preset liga está na pedaleira.
        const auto chain = Rig2Processor::chainFromString (r.chain != nullptr ? r.chain : "");
        for (int u = 0; u < rig2::numUnits; ++u)
            for (const auto& [id, value] : r.values.values)
                if (rig2::onId (u) == id && value > 0.5f)
                    check (rig2::contains (chain, u), juce::String (r.values.name) + ": liga um pedal que nao esta na pedaleira");
    }
    const auto wrong = presets::validate (p.state, plain);
    check (wrong.isEmpty(), wrong);
    for (auto* param : p.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            check (ranged->paramID.isNotEmpty() && ranged->getName (64).isNotEmpty(), "parametro sem nome");

    // Volume de cada preset.
    const auto dry = guitar (fs, 4.0);
    double low = 100, high = -100;
    for (const auto& r : rig2::factoryPresets())
    {
        apply (p, r);
        prepare (p, 2, fs, 512);
        auto a = dry;
        run (p, a, 512);
        const double level = rmsDb (a, static_cast<int> (fs)), peak = juce::Decibels::gainToDecibels (a.getMagnitude (0, a.getNumSamples()));
        std::cout << juce::String (r.values.name).paddedRight (' ', 26) << juce::String (level, 1) << " dB, pico " << juce::String (peak, 1) << std::endl;
        check (std::isfinite (level) && level > -40.0, juce::String ("sem som: ") + r.values.name);
        check (peak < 0.0, juce::String ("passa de 0 dB: ") + r.values.name);
        if (juce::String (r.values.name).startsWith ("Head Only"))
            continue; // sem caixa: outro uso
        low = juce::jmin (low, level);
        high = juce::jmax (high, level);
    }
    std::cout << "diferenca de volume entre presets: " << juce::String (high - low, 1) << " dB" << std::endl;
    check (high - low < 3.0, "presets com volumes parecidos");

    // Bypass: o sinal original, só atrasado pela latência informada.
    apply (p, rig2::factoryPresets()[3]);
    setValue (p.state, "bypass", 1.0f);
    prepare (p, 2, fs, 256);
    auto a = dry;
    run (p, a, 256);
    const int latency = p.getLatencySamples();
    double error = 0;
    for (int i = 4800; i < a.getNumSamples(); ++i)
        error = juce::jmax (error, static_cast<double> (std::abs (a.getSample (0, i) - dry.getSample (0, i - latency))));
    check (error < 1.0e-6, "bypass devolve o original");
    setValue (p.state, "bypass", 0.0f);
    std::cout << "latencia " << latency << " amostras, bypass com erro " << error << std::endl;

    // Trilha mono, blocos de qualquer tamanho e outras taxas.
    for (double rate : { 44100.0, 96000.0 })
    {
        prepare (p, 1, rate, 64);
        const auto source = guitar (rate, 1.5);
        juce::AudioBuffer<float> mono (1, source.getNumSamples());
        mono.copyFrom (0, 0, source, 0, 0, source.getNumSamples());
        run (p, mono, 333); // maior que o prometido
        check (std::isfinite (rmsDb (mono, 0)) && rmsDb (mono, 0) > -40.0, "trilha mono a " + juce::String (rate));
    }

    // Desligar e religar a sala, trocar de lugar, de cabeçote e de caixa, ligar e desligar tudo: sem estalo.
    apply (p, rig2::factoryPresets()[1]);
    prepare (p, 2, fs, 128);
    juce::AudioBuffer<float> tone (2, static_cast<int> (fs * 9));
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c)
            tone.setSample (c, i, 0.1f * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / fs)));
    juce::MidiBuffer midi;
    struct Move { double when; const char* id; float value; };
    static constexpr Move moves[] { { 1.0, "room_on", 0 }, { 2.5, "room_on", 1 }, { 3.0, "room_place", 3 }, { 3.5, "amp_head", 2 }, { 4.0, "amp_cab", 3 }, { 4.5, "amp_on", 0 }, { 5.0, "amp_on", 1 }, { 5.5, "eco_on", 1 }, { 6.0, "output", -12 }, { 6.5, "room_place", 0 }, { 7.0, "output_mode", 1 }, { 7.5, "bypass", 1 }, { 8.0, "bypass", 0 } };
    std::size_t next = 0;
    for (int i = 0; i < tone.getNumSamples(); i += 128)
    {
        if (next < std::size (moves) && i >= static_cast<int> (moves[next].when * fs))
            setValue (p.state, moves[next].id, moves[next].value), ++next;
        juce::AudioBuffer<float> part (tone.getArrayOfWritePointers(), 2, i, juce::jmin (128, tone.getNumSamples() - i));
        p.processBlock (part, midi);
    }
    for (const auto& m : moves)
    {
        // Durante a troca, a curva não pode ser muito mais brusca que o som antes e depois.
        const int at = static_cast<int> (m.when * fs);
        const double around = juce::jmax (worstStep (tone, at - 9600, at - 480), worstStep (tone, at + 9600, at + 19200)), now = worstStep (tone, at - 200, at + 7200);
        check (now < 2.5 * around + 0.004, juce::String ("estalo em ") + m.id + " aos " + juce::String (m.when) + " s: " + juce::String (now, 4) + " contra " + juce::String (around, 4));
    }

    // Projeto salvo e reaberto: valores, ordem, layout e nome do preset.
    apply (p, rig2::factoryPresets()[2]);
    const rig2::Chain chain { rig2::echo, rig2::dist, rig2::amp, rig2::comp, rig2::ambience, rig2::drive, rig2::wah };
    p.setChain (chain);
    skin::storeSkin (p.state, skin::tweed);
    setValue (p.state, "amp_gain", 7.3f);
    p.setChain ({ rig2::comp, rig2::amp, rig2::amp });
    p.setChain ({ rig2::comp, rig2::fuzz });
    p.setChain ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 });
    check (p.getChain() == chain, "cadeia repetida, sem amplificador ou com nove pedais e recusada");
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    auto other = std::make_unique<Rig2Processor>();
    other->setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (other->getChain() == chain && skin::loadSkin (other->state) == skin::tweed && std::abs (valueOf (other->state, "amp_gain") - 7.3f) < 0.01f, "projeto salvo e reaberto");
    check (other->state.state.getProperty (presets::nameProperty).toString() == rig2::factoryPresets()[2].values.name, "nome do preset no projeto");
}

struct Window
{
    explicit Window (Rig2Processor& p) : editor (p.createEditor())
    {
        editor->setSize (Rig2Editor::logicalWidth, Rig2Editor::logicalHeight);
        wait (120);
    }
    juce::Image shot (float scale = 1.0f)
    {
        wait (120);
        return editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    }
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

void save (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream stream (file);
    if (file.hasFileExtension ("jpg"))
    {
        juce::JPEGImageFormat jpeg;
        jpeg.setQuality (0.9f);
        jpeg.writeImageToStream (image, stream);
    }
    else
        juce::PNGImageFormat().writeImageToStream (image, stream);
    std::cout << file.getFileName() << std::endl;
}

double differenceBetween (const juce::Image& a, const juce::Image& b, juce::Rectangle<int> area)
{
    double sum = 0;
    for (int y = area.getY(); y < area.getBottom(); y += 2)
        for (int x = area.getX(); x < area.getRight(); x += 2)
        {
            const auto p = a.getPixelAt (x, y), q = b.getPixelAt (x, y);
            sum += std::abs (p.getRed() - q.getRed()) + std::abs (p.getGreen() - q.getGreen()) + std::abs (p.getBlue() - q.getBlue());
        }
    return sum * 4.0 / (3.0 * area.getWidth() * area.getHeight());
}

void pictures (const juce::File& out)
{
    struct Shot { const char* name; const char* preset; int skin, page; };
    static constexpr Shot shots[] { { "rig2-workshop-amp", "Plug and Play", 0, 2 }, { "rig2-workshop-pedals", "Fuzz Hero", 0, 1 }, { "rig2-studio-comp", "Funk Snap", 1, 0 }, { "rig2-studio-cab", "British Stack", 1, 3 },
                                    { "rig2-tweed-room", "Living Room Blues", 2, 4 }, { "rig2-tweed-amp", "Glass Clean", 2, 2 }, { "rig2-studio-warehouse", "Warehouse Riff", 1, 2 }, { "rig2-workshop-club", "Club Rock", 0, 2 },
                                    { "rig2-workshop-board", "Shimmer Fields", 0, 5 }, { "rig2-studio-pedals", "Chopped Neon", 1, 1 }, { "rig2-tweed-pedals", "Synth Bass", 2, 1 }, { "rig2-tweed-board", "Parked Wah Solo", 2, 5 } };
    for (const auto& s : shots)
    {
        Rig2Processor p;
        bool found = false;
        for (const auto& preset : rig2::factoryPresets())
            if (juce::String (preset.values.name) == s.preset)
            {
                apply (p, preset);
                found = true;
            }
        check (found, juce::String ("preset da foto: ") + s.preset);
        skin::storeSkin (p.state, s.skin);
        p.state.state.setProperty ("page", s.page, nullptr);
        p.state.state.setProperty ("hintSeen", juce::String (s.preset) != "Plug and Play", nullptr);
        Window w (p);
        save (w.shot (1.5f), out.getChildFile (juce::String (s.name) + ".png"));
    }
}

void click (juce::Component& root, const juce::String& title, int below = 0)
{
    auto* b = findTitled<juce::Button> (root, title, below);
    check (b != nullptr, "botao na janela: " + title);
    if (b != nullptr)
        b->onClick();
    wait (120);
}

void window()
{
    Rig2Processor p;
    Window w (p);
    auto& e = *w.editor;
    const juce::Rectangle<int> scene (0, 50, 1280, 454), deck (0, 560, 1280, 320);

    // Cada escolha muda o parâmetro e o desenho.
    auto before = w.shot();
    struct Pick { const char* open; const char* title; const char* id; float value; bool inScene; };
    static constexpr Pick picks[] { { "Original head", "British", "amp_head", 2, true }, { nullptr, "Lead", "amp_channel", 2, false }, { "4x12 Classic cabinet", "2x12 Open Back", "amp_cab", 2, true }, { nullptr, "Tube", "amp_mic", 3, true }, { "Grip compressor", "FET", "punho_mode", 1, false }, { nullptr, "Next place", "room_place", 1, true } };
    for (const auto& k : picks)
    {
        if (k.open != nullptr)
            click (e, k.open);
        before = w.shot();
        click (e, k.title);
        check (std::abs (valueOf (p.state, k.id) - k.value) < 0.01f, juce::String ("escolher ") + k.title);
        const auto after = w.shot();
        check (differenceBetween (before, after, k.inScene ? scene : deck) > 0.05, juce::String ("o desenho muda com ") + k.title);
    }
    click (e, utf8 (rig2::unitInfo()[rig2::fuzz].name));
    click (e, utf8 (rig2::unitInfo()[rig2::fuzz].name) + " footswitch");
    check (valueOf (p.state, "faisca_on") > 0.5f, "chave de pe liga o pedal");

    // A pedaleira: pôr, trocar de versão, tirar, encher.
    click (e, "Add a pedal");
    before = w.shot();
    click (e, "Cloud");
    check (rig2::contains (p.getChain(), rig2::ambience) && p.getChain().back() == rig2::ambience && valueOf (p.state, "nuvem_on") > 0.5f, "o pedal novo entra ligado, no fim da cadeia");
    check (differenceBetween (before, w.shot(), scene) > 0.02, "o pedal novo aparece na foto");
    click (e, "Throat");
    check (p.getChain().front() == rig2::wah, "o wah entra no comeco");
    click (e, "Recoil");
    check (rig2::numPedals (p.getChain()) == rig2::maxPedals, "pedaleira cheia");
    auto* extra = findTitled<juce::Button> (e, "Pulse");
    check (extra != nullptr && ! extra->isEnabled(), "cheia: nao entra mais nenhum");
    click (e, "Crackle", deck.getY()); // o cartão, não o pedal da foto
    check (! rig2::contains (p.getChain(), rig2::fuzz), "clicar no pedal aceso tira da pedaleira");
    p.state.state.setProperty ("page", 1, nullptr);
    {
        Window v (p);
        auto& f = *v.editor;
        click (f, "Recoil"); // na foto
        before = v.shot();
        for (int i = 1; i <= 6; ++i)
        {
            click (f, "Recoil voicing");
            check (juce::roundToInt (valueOf (p.state, "coice_mode")) == i % 6, "a chavinha passa pelas seis versoes");
        }
        click (f, "Remove Recoil");
        check (! rig2::contains (p.getChain(), rig2::dist) && findTitled<juce::Button> (f, "Remove Recoil") == nullptr, "tirar pelo x");
        for (int u : p.getChain())
            if (rig2::isPedal (u))
                click (f, "Remove " + utf8 (rig2::unitInfo()[static_cast<std::size_t> (u)].name));
        check (rig2::numPedals (p.getChain()) == 0, "pedaleira vazia");
        click (f, "Add pedals");
    }

    // Todos os controles de todas as páginas: dentro da janela, com nome e com ajuda.
    int controls = 0;
    for (int page = 0; page < 6; ++page)
        for (int head = 0; head < (page == 2 ? 5 : (page == 1 ? 2 : 1)); ++head)
        {
            Rig2Processor q;
            q.state.state.setProperty ("page", page, nullptr);
            setValue (q.state, "amp_head", static_cast<float> (head));
            if (head % 2 == 1)
                q.setChain ({ 0, 3, 7, 8, 9, 10, 11, 12 });
            Window v (q);
            std::function<void (juce::Component&)> visit = [&] (juce::Component& c) {
                for (auto* child : c.getChildren())
                {
                    if (! child->isVisible())
                        continue;
                    if (auto* s = dynamic_cast<juce::Slider*> (child))
                    {
                        ++controls;
                        check (s->getTitle().isNotEmpty() && s->getTooltip().isNotEmpty(), "controle sem nome ou ajuda");
                        const auto r = v.editor->getLocalArea (s, s->getLocalBounds());
                        check (v.editor->getLocalBounds().contains (r), "fora da janela: " + s->getTitle() + " " + r.toString());
                        for (auto* o : c.getChildren())
                            if (auto* t = dynamic_cast<juce::Slider*> (o); t != nullptr && t != s && t->isVisible())
                                check (s->getBounds().getIntersection (t->getBounds()).getWidth() < 24 || s->getBounds().getIntersection (t->getBounds()).getHeight() < 24, "controles um por cima do outro: " + s->getTitle() + " e " + t->getTitle());
                    }
                    visit (*child);
                }
            };
            visit (*v.editor);
        }
    std::cout << controls << " controles conferidos" << std::endl;
    check (controls > 60, "todos os controles aparecem");

    // Todos os presets abrem com a janela aberta.
    for (const auto& r : rig2::factoryPresets())
    {
        apply (p, r);
        wait (45);
    }
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2)
        return 2;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    out.createDirectory();
    juce::StringArray parts;
    for (int i = 2; i < argc; ++i)
        parts.add (argv[i]);
    if (parts.isEmpty())
        parts = { "-contas", "-imagens", "-janela" };
    if (parts.contains ("-contas"))
        numbers();
    if (parts.contains ("-imagens"))
        pictures (out);
    if (parts.contains ("-janela"))
        window();
    std::cout << (failures == 0 ? "Tudo certo." : juce::String (failures) + " falha(s).") << std::endl;
    return failures == 0 ? 0 : 1;
}
