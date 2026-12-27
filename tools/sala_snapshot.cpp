// Gera as imagens da Sala (três layouts, gaveta aberta e a folha de cenários) com um pulso no
// meio do caminho, e confere presets, cenários, câmera, bypass, trilha mono, estado e mouse.
//   sala_snapshot <pasta de saída> [chave do cenário]   (com a chave, só a imagem dele)
#include "../plugins/Sala/PlanView.h"
#include "../plugins/Sala/RoomView.h"
#include "../plugins/Sala/SalaPresets.h"
#include "../plugins/Sala/SalaProcessor.h"

#include <algorithm>
#include <numeric>
#include <ctime>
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
T* find (juce::Component& c)
{
    for (auto* child : c.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (child))
            return t;
        if (auto* t = find<T> (*child))
            return t;
    }
    return nullptr;
}

template <typename T>
T* findTitled (juce::Component& c, const juce::String& title)
{
    for (auto* child : c.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (child))
            if (t->getTitle() == title || t->getName() == title)
                return t;
        if (auto* t = findTitled<T> (*child, title))
            return t;
    }
    return nullptr;
}

float value (SalaProcessor& p, const char* id) { return p.state.getRawParameterValue (id)->load(); }

void save (const juce::Image& image, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    std::cout << file.getFileName() << " " << image.getWidth() << "x" << image.getHeight() << std::endl;
}

// Espera o fundo definitivo, pintado em outra thread.
void waitFor (sala::RoomView& room)
{
    wait (80);
    for (int i = 0; i < 1600 && ! room.isReady(); ++i)
        wait (25);
    check (room.isReady(), "fundo pronto a tempo");
}

// Leva a cena até um instante bom: transição terminada, nome no lugar e ondas pela sala.
void pose (sala::RoomView& room, double pulse)
{
    waitFor (room);
    for (int i = 0; i < 400; ++i)
        room.tick (0.05, 0.0f);
    room.ping();
    for (double t = 0.0; t < pulse; t += 0.02)
        room.tick (0.02, 0.04f);
}

void goTo (SalaProcessor& processor, const sala::Arena& arena)
{
    if (const auto* preset = sala::findPreset (arena.preset))
        presets::apply (processor.state, *preset, SalaDef::micIds());
    processor.state.state.setProperty (sala::arenaProperty, arena.key, nullptr);
    wait (80);
}

// Três microfones diferentes em volta da fonte, com o timbre ligado; ou de volta a um só.
void threeMics (SalaProcessor& processor, bool on)
{
    const auto put = [&] (const char* id, float v) {
        auto* param = processor.state.getParameter (id);
        param->setValueNotifyingHost (on ? param->convertTo0to1 (v) : param->getDefaultValue());
    };
    put ("mic2on", 1.0f);
    put ("mic2model", sala::tubeMic);
    put ("mic2x", 0.57f);
    put ("mic2y", 0.45f);
    put ("mic2pan", -25.0f);
    put ("mic3on", 1.0f);
    put ("mic3model", sala::ribbonMic);
    put ("mic3x", 0.76f);
    put ("mic3y", 0.55f);
    put ("mic3pan", 40.0f);
    put ("mic3level", -4.0f);
    put ("micsound", 1.0f);
}

// Marca, por usuário, de que as dicas já foram vistas (o mesmo arquivo da janela).
bool hintsSeen (bool set, bool value = false)
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Sala";
    o.filenameSuffix = ".settings";
    o.folderName = "GuitarPlugins";
    o.osxLibrarySubFolder = "Application Support";
    juce::PropertiesFile user (o);
    const bool before = user.getBoolValue ("hintsSeen");
    if (set)
    {
        user.setValue ("hintsSeen", value);
        user.saveIfNeeded();
    }
    return before;
}

juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool moved)
{
    return { juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
             &c, &c, juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), 1, moved };
}

void snapshots (const juce::File& out, const juce::String& only)
{
    const auto& arenas = sala::allArenas();
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    editor->setSize (1280, 880);
    auto* room = find<sala::RoomView> (*editor);
    check (room != nullptr, "a janela tem a sala");
    if (room == nullptr)
        return;
    wait (only.isEmpty() ? 4500 : 3000); // miniaturas prontas
    const auto shoot = [&] (const juce::String& name) { save (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), out.getChildFile (name)); };

    if (only.isNotEmpty())
    {
        const int index = sala::findArena (only);
        check (index >= 0, "cenario existe: " + only);
        if (index >= 0)
        {
            goTo (processor, arenas[static_cast<std::size_t> (index)]);
            if (auto* hints = findTitled<juce::Component> (*editor, "Hints"))
                hints->setVisible (false);
            pose (*room, 0.62);
            shoot ("cena-" + only + ".png");
            threeMics (processor, true);
            processor.state.state.setProperty ("drawer", true, nullptr);
            if (auto* button = findTitled<juce::TextButton> (*editor, "Mics tab"))
                button->triggerClick();
            wait (900);
            pose (*room, 0.3);
            wait (60);
            shoot ("cena-" + only + "-mics.png");
            threeMics (processor, false);
            wait (300);
            for (int i = 0; i < 6; ++i)
            {
                room->tick (0.033, 0.05f);
                room->createComponentSnapshot (room->getLocalBounds(), true, 1.0f);
            }
            std::cout << "fundo " << juce::String (room->backgroundCost(), 1) << " ms, quadro " << juce::String (room->frameCost(), 1) << " ms" << std::endl;
        }
        processor.editorBeingDeleted (editor.get());
        return;
    }

    // Como a janela abre pela primeira vez, e o mouse sobre uma parede.
    goTo (processor, arenas[static_cast<std::size_t> (juce::jmax (0, sala::findArena ("livingroom")))]);
    pose (*room, 0.35);
    shoot ("sala-first.png");
    for (int look : { static_cast<int> (skin::estudio), static_cast<int> (skin::tweed) })
    {
        skin::storeSkin (processor.state, look);
        wait (100);
        pose (*room, 0.35);
        shoot (look == skin::tweed ? "dicas-tweed.png" : "dicas-studio.png");
    }
    skin::storeSkin (processor.state, skin::oficina);
    wait (100);
    if (auto* hints = findTitled<juce::Component> (*editor, "Hints"))
        hints->setVisible (false);
    pose (*room, 0.35);
    wait (60);
    shoot ("sala-edit.png");
    for (int i = 0; i < 200; ++i)
        room->tick (0.05, 0.0f);
    const auto wall = room->surfacePoint (0);
    room->mouseMove (mouseAt (*room, wall, wall, false));
    shoot ("sala-hover.png");
    room->mouseExit (mouseAt (*room, wall, wall, false));
    processor.state.state.setProperty ("drawer", false, nullptr);
    wait (700);

    // No meio de uma troca de cenário.
    goTo (processor, arenas[1]);
    waitFor (*room);
    wait (900);
    room->createComponentSnapshot (room->getLocalBounds()); // só há transição depois de um quadro pintado
    if (auto* next = findTitled<juce::Button> (*editor, "Next place"))
        next->triggerClick();
    for (int i = 0; i < 2000 && ! room->isChanging(); ++i)
        wait (2);
    check (room->isChanging(), "a troca de cenario tem transicao");
    room->tick (0.2, 0.0f);
    shoot ("troca.png");

    // Uma janela por layout, com a gaveta fechada.
    const std::pair<const char*, const char*> looks[] { { "workshop", "cathedral" }, { "studio", "ice" }, { "tweed", "club" } };
    for (int s = 0; s < skin::numSkins; ++s)
    {
        skin::storeSkin (processor.state, s);
        goTo (processor, arenas[static_cast<std::size_t> (juce::jmax (0, sala::findArena (looks[s].second)))]);
        pose (*room, 0.62);
        shoot (juce::String ("sala-") + looks[s].first + ".png");
    }

    // Gaveta aberta em cada aba; a primeira imagem é a da documentação.
    skin::storeSkin (processor.state, skin::oficina);
    goTo (processor, arenas[static_cast<std::size_t> (juce::jmax (0, sala::findArena ("studio")))]);
    processor.state.state.setProperty ("drawer", true, nullptr);
    wait (700);
    for (const char* tab : { "Room", "Reverb", "Delay", "Output", "Mics" })
    {
        threeMics (processor, tab[0] == 'M');
        skin::storeSkin (processor.state, tab[0] == 'D' ? skin::tweed : (tab[0] == 'O' ? skin::estudio : skin::oficina));
        if (auto* button = findTitled<juce::TextButton> (*editor, juce::String (tab) + " tab"))
            button->triggerClick();
        wait (250);
        pose (*room, 0.62);
        wait (60); // a janela leva o pulso aos gráficos
        shoot (tab[0] == 'R' && tab[1] == 'o' ? juce::String ("sala-controls.png") : "aba-" + juce::String (tab).toLowerCase() + ".png");
    }
    // A lista de microfones.
    if (auto* button = findTitled<juce::Button> (*editor, "Mics"))
    {
        button->triggerClick();
        auto& desktop = juce::Desktop::getInstance();
        for (int i = 0; i < 250 && desktop.getNumComponents() == 0; ++i) // numa máquina carregada o clique demora a chegar
            wait (20);
        check (desktop.getNumComponents() > 0, "a lista de microfones abre");
        if (desktop.getNumComponents() > 0)
        {
            auto* menu = desktop.getComponent (desktop.getNumComponents() - 1);
            save (menu->createComponentSnapshot (menu->getLocalBounds(), true, 1.0f), out.getChildFile ("menu-mics.png"));
        }
        juce::PopupMenu::dismissAllActiveMenus();
        wait (200);
    }
    threeMics (processor, false);
    if (auto* button = findTitled<juce::TextButton> (*editor, "Room tab"))
        button->triggerClick();
    processor.state.state.setProperty ("drawer", false, nullptr);
    skin::storeSkin (processor.state, skin::oficina);
    wait (700);

    // Todos os cenários numa folha, com o custo de cada um.
    constexpr int cellW = 480, cellH = 330, columns = 3;
    const int rows = (static_cast<int> (arenas.size()) + columns - 1) / columns;
    auto sheet = sala::light::makeImage (columns * cellW, rows * cellH);
    double worst = 0.0;
    for (std::size_t i = 0; i < arenas.size(); ++i)
    {
        goTo (processor, arenas[i]);
        pose (*room, 0.62);
        const auto image = room->createComponentSnapshot (room->getLocalBounds(), true, 1.0f);
        std::vector<double> costs;
        for (int k = 0; k < 15; ++k)
        {
            room->tick (0.033, 0.05f);
            const auto start = std::clock(); // CPU gasta, para a carga da máquina não atrapalhar
            room->createComponentSnapshot (room->getLocalBounds(), true, 1.0f);
            costs.push_back (1000.0 * static_cast<double> (std::clock() - start) / CLOCKS_PER_SEC);
        }
        std::sort (costs.begin(), costs.end());
        worst = juce::jmax (worst, costs[7]);
        std::cout << juce::String (arenas[i].key).paddedRight (' ', 13) << "fundo " << juce::String (juce::roundToInt (room->backgroundCost())).paddedLeft (' ', 4)
                  << " ms  quadro (CPU) " << juce::String (costs[7], 1).paddedLeft (' ', 5) << " ms  pior " << juce::String (costs.back(), 1) << " ms" << std::endl;
        juce::Graphics g (sheet);
        const int n = static_cast<int> (i), left = static_cast<int> (arenas.size()) - n / columns * columns;
        const int indent = left < columns ? (columns - left) * cellW / 2 : 0; // última fila centrada
        g.drawImage (image, juce::Rectangle<int> ((n % columns) * cellW + indent, (n / columns) * cellH, cellW, cellH).reduced (2).toFloat());
    }
    // A janela inteira, como o DAW a pede.
    std::vector<double> whole;
    for (int k = 0; k < 15; ++k)
    {
        room->tick (0.033, 0.05f);
        const auto start = std::clock();
        editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        whole.push_back (1000.0 * static_cast<double> (std::clock() - start) / CLOCKS_PER_SEC);
    }
    std::sort (whole.begin(), whole.end());
    std::cout << "janela inteira (mediana): " << juce::String (whole[7], 1) << " ms" << std::endl;
    std::cout << "quadro mais caro (mediana): " << juce::String (worst, 1) << " ms" << std::endl;
    save (sheet, out.getChildFile ("sala-places.png"));
    processor.editorBeingDeleted (editor.get());
}

// Um tranco de ruído seguido de silêncio, com um pouco de tom.
float testSignal (int n, juce::Random& rnd)
{
    const float burst = n % 12000 < 600 ? 0.5f * (rnd.nextFloat() * 2.0f - 1.0f) : 0.0f;
    return burst + 0.1f * std::sin (0.031f * static_cast<float> (n));
}

void checkPresets()
{
    const auto& list = sala::factoryPresets();
    check (list.size() >= 30, "30 presets ou mais");
    std::set<juce::String> names, categories;
    for (const auto& p : list)
    {
        check (names.insert (p.name).second, juce::String ("nome repetido: ") + p.name);
        categories.insert (p.category);
    }
    check (categories.size() == 11, "onze categorias");

    SalaProcessor processor;
    const auto error = presets::validate (processor.state, list);
    check (error.isEmpty(), error);
    processor.prepareToPlay (48000.0, 512);
    juce::MidiBuffer midi;
    for (const auto& preset : list)
    {
        presets::apply (processor.state, preset);
        processor.reset();
        juce::AudioBuffer<float> buffer (2, 512);
        juce::Random rnd (1);
        float peak = 0.0f, changed = 0.0f;
        double inEnergy = 0.0, outEnergy = 0.0;
        bool finite = true;
        for (int block = 0; block < 94; ++block)
        {
            std::array<float, 512> in {};
            for (int i = 0; i < 512; ++i)
            {
                in[static_cast<std::size_t> (i)] = testSignal (block * 512 + i, rnd);
                buffer.setSample (0, i, in[static_cast<std::size_t> (i)]);
                buffer.setSample (1, i, in[static_cast<std::size_t> (i)]);
            }
            processor.processBlock (buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 512; ++i)
                {
                    const float y = buffer.getSample (ch, i), x = in[static_cast<std::size_t> (i)];
                    finite = finite && std::isfinite (y);
                    peak = juce::jmax (peak, std::abs (y));
                    changed = juce::jmax (changed, std::abs (y - x));
                    inEnergy += x * x;
                    outEnergy += y * y;
                }
        }
        const auto rt = sala::computeRt60 (processor.params());
        const double db = 10.0 * std::log10 (outEnergy / inEnergy);
        std::cout << juce::String (preset.name).paddedRight (' ', 24) << " RT60 " << juce::String (0.5 * (rt[2] + rt[3]), 2).paddedLeft (' ', 6)
                  << " s  pico " << juce::String (peak, 2) << "  nivel " << juce::String (db, 1) << " dB" << std::endl;
        check (finite, juce::String (preset.name) + ": sem NaN");
        check (peak < 2.0f, juce::String (preset.name) + ": pico " + juce::String (peak));
        check (changed > 0.01f, juce::String (preset.name) + ": o efeito muda o som");
        check (std::abs (db) < 6.0, juce::String (preset.name) + ": volume perto do original");
    }
}

void checkBypass()
{
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    check (processor.getLatencySamples() == 0, "latencia zero");
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    auto* button = findTitled<juce::TextButton> (*editor, "Bypass");
    check (button != nullptr, "botao Bypass");
    if (button == nullptr)
        return;
    button->triggerClick();
    wait (200);
    check (processor.getBypassParameter()->getValue() >= 0.5f, "botao liga o bypass do DAW");
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    float worst = 0.0f;
    juce::Random rnd (3);
    for (int block = 0; block < 40; ++block)
    {
        juce::AudioBuffer<float> dry (2, 256);
        for (int i = 0; i < 256; ++i)
            for (int ch = 0; ch < 2; ++ch)
                dry.setSample (ch, i, testSignal (block * 256 + i, rnd));
        buffer.makeCopyOf (dry);
        processor.processBlock (buffer, midi);
        if (block >= 10)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    worst = juce::jmax (worst, std::abs (buffer.getSample (ch, i) - dry.getSample (ch, i)));
    }
    check (juce::exactlyEqual (worst, 0.0f), "bypass devolve o sinal seco (" + juce::String (worst) + ")");
    processor.getBypassParameter()->setValueNotifyingHost (0.0f);
    wait (200);
    check (! button->getToggleState(), "botao acompanha o bypass do DAW");
    processor.editorBeingDeleted (editor.get());
}

// Mono -> mono é a média dos dois lados de mono -> estéreo, também com blocos maiores que o combinado.
void checkMono()
{
    SalaProcessor mono, stereo;
    const auto layout = [] (const juce::AudioChannelSet& in, const juce::AudioChannelSet& out) {
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (in);
        l.outputBuses.add (out);
        return l;
    };
    const auto m = juce::AudioChannelSet::mono(), s = juce::AudioChannelSet::stereo();
    check (! mono.checkBusesLayoutSupported (layout (s, m)), "recusa estereo -> mono");
    check (mono.checkBusesLayoutSupported (layout (s, s)), "aceita estereo -> estereo");
    check (mono.setBusesLayout (layout (m, m)), "aceita mono -> mono");
    check (stereo.setBusesLayout (layout (m, s)), "aceita mono -> estereo");
    mono.prepareToPlay (48000.0, 256);
    stereo.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> one (1, 600), two (2, 600);
    juce::MidiBuffer midi;
    juce::Random rnd (9);
    float worst = 0.0f, side = 0.0f, level = 0.0f;
    for (int block = 0; block < 60; ++block)
    {
        for (int i = 0; i < 600; ++i)
        {
            one.setSample (0, i, testSignal (block * 600 + i, rnd));
            two.setSample (0, i, one.getSample (0, i));
            two.setSample (1, i, 0.0f);
        }
        mono.processBlock (one, midi);
        stereo.processBlock (two, midi);
        for (int i = 0; i < 600; ++i)
        {
            worst = juce::jmax (worst, std::abs (one.getSample (0, i) - 0.5f * (two.getSample (0, i) + two.getSample (1, i))));
            side = juce::jmax (side, std::abs (two.getSample (0, i) - two.getSample (1, i)));
        }
        level = juce::jmax (level, one.getRMSLevel (0, 0, 600));
    }
    check (worst < 1.0e-4f && level > 0.005f, "trilha mono: erro " + juce::String (worst) + " nivel " + juce::String (level));
    check (side > 0.001f, "mono -> estereo abre os lados (" + juce::String (side) + ")");
}

void checkState()
{
    SalaProcessor a;
    const auto* preset = sala::findPreset ("Dub Cave");
    check (preset != nullptr, "preset Dub Cave");
    presets::apply (a.state, *preset);
    a.state.getParameter ("mix")->setValueNotifyingHost (0.77f);
    skin::storeSkin (a.state, skin::tweed);
    check (sala::currentArena (a.state) == sala::findArena ("cave"), "projeto sem cenario abre no do preset");
    a.state.state.setProperty (sala::arenaProperty, "greenhouse", nullptr);
    juce::MemoryBlock saved;
    a.getStateInformation (saved);
    SalaProcessor b;
    b.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (skin::loadSkin (b.state) == skin::tweed, "layout salvo");
    check (sala::currentArena (b.state) == sala::findArena ("greenhouse"), "cenario salvo");
    check (b.state.state.getProperty (presets::nameProperty).toString() == "Dub Cave", "nome do preset salvo");
    check (b.params().source == sala::celloSource, "o som usa a fonte do lugar ao abrir o projeto");
    b.state.state.setProperty (sala::sourceProperty, "amp", nullptr);
    check (b.params().source == sala::ampSource, "o som acompanha a fonte escolhida");
    b.state.state.setProperty (sala::sourceProperty, "", nullptr);
    {
        // Projeto de antes dos microfones: abre com um só, sem timbre.
        auto old = a.state.copyState();
        for (int i = old.getNumChildren(); --i >= 0;)
            if (old.getChild (i).getProperty ("id").toString().startsWith ("mic"))
                old.removeChild (i, nullptr);
        SalaProcessor c;
        c.state.getParameter ("mic2on")->setValueNotifyingHost (1.0f);
        c.state.replaceState (old);
        const auto p = c.params();
        check (sala::micCount (p) == 1 && p.micModel == sala::discPair && ! p.micSound, "projeto antigo abre com um microfone e sem timbre");
    }
    for (const auto& s : SalaDef::specs())
        check (std::abs (value (a, s.id) - value (b, s.id)) < 1.0e-3f, juce::String ("valor salvo: ") + s.id);

    std::unique_ptr<juce::AudioProcessorEditor> editor (b.createEditorAndMakeActive());
    wait (150);
    auto* button = findTitled<juce::Button> (*editor, "Preset");
    check (button != nullptr && button->getButtonText() == "Dub Cave *", "asterisco no preset alterado");
    if (auto* next = findTitled<juce::TextButton> (*editor, "Next preset"))
    {
        next->triggerClick();
        wait (150);
        check (button != nullptr && button->getButtonText() == "Pocket Radio Closet", "seta vai para o proximo preset");
        check (b.state.state.getProperty (sala::arenaProperty).toString() == sala::arenaKeyFor ("Pocket Radio Closet"), "o preset leva ao cenario dele");
    }
    b.editorBeingDeleted (editor.get());

    // Sincronizado, o delay segue o andamento; acima de 4 s cai para a metade, como no motor.
    sala::Params p;
    p.delaySync = 2;
    p.bpm = 120.0;
    check (std::abs (SalaDef::delaySeconds (p) - 0.5) < 1.0e-9, "delay de 1/4 a 120 bpm");
    p.delaySync = 1;
    p.bpm = 24.0;
    check (std::abs (SalaDef::delaySeconds (p) - 2.5) < 1.0e-9, "delay longo cai para a metade");

    check (a.getTailLengthSeconds() >= 15.0, "cauda longa informada ao DAW");
    a.state.getParameter ("freeze")->setValueNotifyingHost (1.0f);
    check (a.getTailLengthSeconds() >= 600.0, "com freeze a cauda nao acaba");
}

// Cenários: chaves únicas, presets válidos e nenhum preset sem lugar.
void checkArenas()
{
    const auto& arenas = sala::allArenas();
    check (arenas.size() == 14, "catorze cenarios");
    std::set<juce::String> keys;
    for (const auto& a : arenas)
    {
        check (keys.insert (a.key).second, juce::String ("cenario repetido: ") + a.key);
        check (sala::findPreset (a.preset) != nullptr, juce::String (a.key) + ": preset " + a.preset);
    }
    for (const auto& p : sala::factoryPresets())
        check (sala::findArena (sala::arenaKeyFor (p.name)) >= 0, juce::String (p.name) + ": cenario valido");

    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    wait (150);
    const auto key = [&] { return processor.state.state.getProperty (sala::arenaProperty).toString(); };
    const int first = sala::currentArena (processor.state);
    auto* next = findTitled<juce::Button> (*editor, "Next place");
    auto* previous = findTitled<juce::Button> (*editor, "Previous place");
    check (next != nullptr && previous != nullptr, "setas de cenario");
    if (next != nullptr && previous != nullptr)
    {
        next->triggerClick();
        wait (150);
        const auto& arena = arenas[static_cast<std::size_t> ((first + 1) % static_cast<int> (arenas.size()))];
        check (key() == arena.key, "a seta vai para o proximo cenario (" + key() + ")");
        const auto* preset = sala::findPreset (arena.preset);
        const auto wanted = preset != nullptr ? sala::paramsOf (*preset) : sala::Params();
        const auto got = processor.params();
        check (std::abs (got.width - wanted.width) < 0.02f && std::abs (got.length - wanted.length) < 0.02f && std::abs (got.decay - wanted.decay) < 1.0f
                   && got.walls == wanted.walls && std::abs (got.mix - wanted.mix) < 0.5f, "trocar de cenario aplica o preset dele");
        for (int i = 0; i < 2; ++i) // volta passando pela ponta da lista
        {
            previous->triggerClick();
            wait (150);
        }
        check (sala::currentArena (processor.state) == (first - 1 + 14) % 14, "a lista de cenarios da a volta");
    }
    // Clique numa miniatura.
    if (auto* strip = findTitled<juce::Component> (*editor, "Places"))
    {
        const juce::Point<float> at (60.0f, 40.0f);
        const auto before = sala::currentArena (processor.state);
        strip->mouseWheelMove ({ juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, strip, strip, {}, at, {}, 1, false }, { 0.0f, 9.0f, false, false, false });
        wait (900);
        strip->mouseUp ({ juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, strip, strip, {}, at, {}, 1, false });
        wait (150);
        check (before != 0 && sala::currentArena (processor.state) == 0, "clicar na miniatura muda de cenario");
    }
    else
    {
        check (false, "tira de miniaturas");
    }

    // Gaveta: aberta na primeira vez, e o que se escolhe fica salvo.
    auto* drawer = findTitled<juce::Component> (*editor, "Controls panel");
    auto* controls = findTitled<juce::TextButton> (*editor, "Controls");
    check (drawer != nullptr && controls != nullptr && drawer->isVisible() && drawer->getRight() == drawer->getParentWidth(), "gaveta comeca aberta");
    if (drawer != nullptr && controls != nullptr)
    {
        controls->triggerClick();
        wait (700);
        check (! drawer->isVisible(), "CONTROLS fecha a gaveta");
        juce::MemoryBlock saved;
        processor.getStateInformation (saved);
        SalaProcessor other;
        other.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        check (! static_cast<bool> (other.state.state.getProperty ("drawer", true)), "gaveta fechada fica salva");
        controls->triggerClick();
        wait (700);
        check (drawer->isVisible(), "CONTROLS abre a gaveta");
    }
    // Planta: à vista desde o início; PLAN esconde.
    auto* plan = find<sala::PlanView> (*editor);
    auto* planButton = findTitled<juce::TextButton> (*editor, "Plan");
    check (plan != nullptr && planButton != nullptr && plan->isVisible(), "planta a vista");
    if (plan != nullptr && planButton != nullptr)
    {
        planButton->triggerClick();
        wait (150);
        check (! plan->isVisible(), "PLAN esconde a planta");
    }
    processor.editorBeingDeleted (editor.get());
}

// Projeção e recorte sem NaN nem coordenadas absurdas, da menor à maior sala.
void checkCamera()
{
    const std::array<float, 3> rooms[] { { 2.0f, 2.0f, 2.0f }, { 40.0f, 60.0f, 20.0f }, { 2.0f, 60.0f, 2.0f }, { 40.0f, 2.0f, 20.0f }, { 8.0f, 12.0f, 4.0f } };
    const auto sane = [] (juce::Rectangle<float> r) {
        return std::isfinite (r.getX()) && std::isfinite (r.getY()) && std::isfinite (r.getWidth()) && std::isfinite (r.getHeight())
            && juce::jmax (std::abs (r.getX()), std::abs (r.getRight()), std::abs (r.getY()), std::abs (r.getBottom())) < 1.0e6f;
    };
    const juce::Rectangle<float> screen (0.0f, 0.0f, 1280.0f, 880.0f);
    for (const auto& size : rooms)
        for (float place : { 0.0f, 0.5f, 1.0f })
            for (double yaw : { -0.3, 0.0, 0.3 })
            {
                sala::Params p;
                p.width = size[0];
                p.length = size[1];
                p.height = size[2];
                p.listenerX = p.listenerY = place;
                sala::ArenaCamera camera;
                camera.set (p, screen, yaw, 0.1);
                const auto name = juce::String (size[0]) + "x" + juce::String (size[1]) + "x" + juce::String (size[2]);
                bool ok = true;
                for (double x : { 0.0, 0.5, 1.0 })
                    for (double y : { 0.0, 0.5, 1.0, 1.5 })
                        for (double z : { 0.0, 1.0 })
                        {
                            const auto q = camera.project ({ x * p.width, y * p.length, z * p.height });
                            ok = ok && std::isfinite (q.x) && std::isfinite (q.y);
                        }
                check (ok, name + ": projecao finita");
                const double W = p.width, L = p.length + 6.0, Hh = p.height;
                check (sane (camera.polygon ({ { 0, 0, 0 }, { W, 0, 0 }, { W, L, 0 }, { 0, L, 0 } }).getBounds())
                           && sane (camera.polygon ({ { 0, 0, 0 }, { 0, L, 0 }, { 0, L, Hh }, { 0, 0, Hh } }).getBounds()), name + ": recorte finito");
                check (camera.polygon ({ { 0, camera.eye.y + 50, 0 }, { W, camera.eye.y + 50, 0 }, { W, camera.eye.y + 60, 0 } }).isEmpty() || std::abs (yaw) > 0.0,
                       name + ": o que esta atras some");
                const auto ear = sala::listenerPosition (p);
                const sala::Vec3 head { ear.x, ear.y, ear.z };
                check (camera.inFront (head), name + ": ouvinte a frente da camera");
                const auto back = camera.unproject (camera.project ({ head.x, head.y, 0.0 }), 0.0);
                check ((back - sala::Vec3 { head.x, head.y, 0.0 }).length() < 0.02, name + ": pixel volta ao mesmo ponto do chao");
            }

    // Cada foto se adapta às medidas extremas sem quebrar e cobre a tela toda.
    for (const auto& arena : sala::allArenas())
    {
        check (sala::photo::has (arena), juce::String (arena.key) + ": tem foto");
        check (sala::findSource (arena.source) >= 0, juce::String (arena.key) + ": fonte valida");
        for (const auto& size : rooms)
        {
            sala::Params p;
            p.width = size[0];
            p.length = size[1];
            p.height = size[2];
            sala::ArenaCamera camera;
            const juce::Rectangle<float> area (0.0f, 0.0f, 320.0f, 220.0f);
            sala::photo::aim (camera, arena, p, area);
            auto image = sala::light::makeImage (320, 220);
            check (sala::photo::paint (image, arena, p, camera, {}, 1.0), juce::String (arena.key) + ": foto abre");
            juce::Graphics g (image);
            sala::photo::paintLive (g, camera.view (p, area, 1.0, 1.0f, 1.0f), arena);
        }
    }

    // O desenho: igual às medidas no lugar original, sem deformar nas extremas e
    // sempre dentro do que se vê. E o caminho de volta do arraste acerta o ponto.
    for (const auto& arena : sala::allArenas())
    {
        const juce::String name (arena.key);
        const auto& from = sala::photo::original (arena);
        const auto same = sala::photo::stagedSize (arena, from);
        check (std::abs (same.width - from.width) < 0.01f && std::abs (same.length - from.length) < 0.01f && std::abs (same.height - from.height) < 0.01f, name + ": medidas da foto sem mudanca");
        for (const auto& size : rooms)
        {
            auto p = from;
            p.width = size[0];
            p.length = size[1];
            p.height = size[2];
            const auto drawn = sala::photo::stagedSize (arena, p);
            const auto fit = sala::photo::fitOf (arena, drawn);
            const double skew = std::abs (std::log2 (fit.upwards / fit.sideways));
            check (skew < 0.33, name + ": moveis sem deformar (" + juce::String (std::exp2 (skew), 2) + " : 1)");
            for (double hidden : { 0.0, 376.0 })
            {
                const sala::photo::Stage stage (arena, drawn, 1280.0, 880.0, hidden);
                sala::ArenaCamera camera;
                sala::photo::aim (camera, arena, drawn, { 0.0f, 0.0f, 1280.0f, 880.0f }, 0.0, 0.0, hidden);
                for (float x : { 0.0f, 0.2f, 0.5f, 0.9f })
                    for (float y : { 0.0f, 0.3f, 0.7f, 1.0f })
                    {
                        auto q = drawn;
                        q.sourceX = x;
                        q.sourceY = y;
                        const auto put = stage.place (q);
                        const auto back = stage.fractions (put.sourceX * drawn.width, put.sourceY * drawn.length);
                        check (std::abs (back.x - x) < 0.01 && std::abs (back.y - y) < 0.01, name + ": o ponto desenhado volta ao real");
                        check (put.sourceY * drawn.length < stage.eye.y - 0.6, name + ": a frente da camera");
                        const auto at = camera.project ({ put.sourceX * drawn.width, put.sourceY * drawn.length, 1.2 });
                        check (at.x > 40.0f && at.x < 1240.0f - hidden, name + ": dentro da tela, x " + juce::String (at.x, 0) + (hidden > 0 ? " com a gaveta" : ""));
                    }
            }
        }
    }

    // Móveis e instrumentos soltos: na sala da foto nada muda; nas outras, cada um continua inteiro e
    // com a mesma proporção, igual à foto, no ponto do piso em que estava.
    for (const auto& arena : sala::allArenas())
    {
        const juce::String name (arena.key);
        const auto photo = sala::photo::load (arena);
        int groups = 0;
        for (const auto& l : sala::photo::looseInfos)
            groups += name == l.key ? 1 : 0;
        check ((groups > 0) == ! photo->loose.empty(), name + ": camada dos soltos e lista combinam");
        if (groups == 0)
            continue;
        const auto& from = sala::photo::original (arena);
        for (const auto& size : { std::array<float, 3> { 1.0f, 1.0f, 1.0f }, { 2.2f, 1.0f, 1.0f }, { 0.5f, 1.0f, 1.0f }, { 1.0f, 2.2f, 1.0f }, { 1.0f, 1.0f, 2.0f } })
        {
            auto p = from;
            p.width *= size[0];
            p.length *= size[1];
            p.height *= size[2];
            p = sala::photo::stagedSize (arena, p);
            const auto fit = sala::photo::fitOf (arena, p);
            const sala::photo::detail::Painter painter (name, *photo, fit, p, 700.0f, true);
            if (std::abs (size[0] * size[1] * size[2] - 1.0f) < 0.001f)
            {
                check (painter.pieces.empty(), name + ": sala da foto sem remendo");
                continue;
            }
            check (static_cast<int> (painter.pieces.size()) == groups, name + ": todos os soltos voltam");
            const auto& mask = photo->loose.front();
            const auto& sharp = photo->levels.front();
            double difference = 0.0;
            int count = 0;
            for (std::size_t i = 0; i < painter.pieces.size(); ++i)
            {
                const auto& piece = painter.pieces[i];
                check (piece.size > 0.5f && piece.size < 1.6f, name + ": tamanho do solto " + juce::String (piece.size, 2));
                for (int y = 4; y < mask.h - 4; y += 7)
                    for (int x = 4; x < mask.w - 4; x += 7)
                    {
                        const auto at = [&] (int dx, int dy) { return mask.px.data() + (static_cast<std::size_t> (y + dy) * static_cast<std::size_t> (mask.w) + static_cast<std::size_t> (x + dx)) * 4; };
                        if (at (0, 0)[1] != piece.code || juce::jmin (at (0, 0)[0], at (-3, 0)[0], at (3, 0)[0], juce::jmin (at (0, -3)[0], at (0, 3)[0])) < 250)
                            continue;
                        // O mesmo deslocamento na horizontal e na vertical, a partir de onde ele pisa.
                        const float u = 2.0f * (static_cast<float> (x) + 0.5f) / static_cast<float> (mask.w) - 1.0f, v = (0.5f * static_cast<float> (mask.h) - static_cast<float> (y) - 0.5f) * 2.0f / static_cast<float> (mask.w);
                        const float nu = piece.u1 + (u - piece.u0) * piece.size, nv = piece.v1 + (v - piece.v0) * piece.size;
                        bool hidden = std::abs (nu) > 0.97f || std::abs (nv) > 0.64f;
                        for (std::size_t j = i + 1; j < painter.pieces.size(); ++j)
                            hidden = hidden || (nu > painter.pieces[j].left && nu < painter.pieces[j].right && nv > painter.pieces[j].low && nv < painter.pieces[j].high);
                        if (hidden)
                            continue;
                        int rgb[4];
                        painter.pixel (nu, nv, 100, 100, rgb);
                        const auto* want = sharp.px.data() + (static_cast<std::size_t> (y * sharp.h / mask.h) * static_cast<std::size_t> (sharp.w) + static_cast<std::size_t> (x * sharp.w / mask.w)) * 4;
                        for (int c = 0; c < 3; ++c)
                            difference += std::abs (rgb[c] - static_cast<int> (want[c]));
                        count += 3;
                    }
            }
            check (count > 100 && difference / count < 12.0, name + ": soltos iguais aos da foto (" + juce::String (difference / juce::jmax (1, count), 1) + " em " + juce::String (count) + ")");
        }
    }

    // Todos os objetos abrem e têm corpo em todos os ângulos.
    std::vector<const char*> keys;
    for (const auto& source : sala::sources)
        keys.push_back (source.sprite);
    for (int m = 0; m < sala::numMicModels; ++m)
        keys.push_back (sala::micInfo (m).key);
    for (const char* key : keys)
    {
        const auto sheet = sala::sprite::load (key);
        check (sheet != nullptr, juce::String (key) + ": objeto abre");
        if (sheet == nullptr)
            continue;
        for (const auto& body : sheet->body)
            check (body.getHeight() > 150.0f && body.getWidth() > 20.0f, juce::String (key) + ": objeto visivel");
        // Do mesmo tamanho dos móveis em volta, perto ou lá no fundo.
        for (const auto& arena : sala::allArenas())
        {
            const auto& p = sala::photo::original (arena);
            sala::ArenaCamera camera;
            sala::photo::aim (camera, arena, p, { 0.0f, 0.0f, 1280.0f, 880.0f });
            for (double y : { 0.1, 0.5 })
            {
                const sala::Vec3 at { 0.5 * p.width, y * p.length, 1.0 };
                sala::sprite::Prop prop;
                prop.setSheet (sheet);
                prop.place (camera, at, { 0, 1, 0 }, 640.0f);
                float widest = 0.0f;
                for (const auto& body : sheet->body)
                    widest = juce::jmax (widest, body.getWidth() / sheet->info->perMetre);
                const double metres = prop.body().getWidth() / camera.pixelsPerMetre ({ at.x, at.y, 0.0 });
                check (metres > 0.05 && metres < 1.01 * juce::jmax (1.2 * widest, sheet->info->tubeBottom > 0.0f ? 0.75 : 0.0), juce::String (key) + " em " + arena.key + ": " + juce::String (metres, 2) + " m de largura na sala");
            }
        }
    }
}

// As cores e as máscaras têm de chegar à tela na ordem certa em qualquer sistema: a sala de estar é
// quente (mais vermelho que azul), o lago é frio e os objetos cobrem o que devem cobrir.
void checkColours()
{
    const auto warmth = [] (const juce::Image& image) {
        double red = 0.0, blue = 0.0;
        for (int y = 0; y < image.getHeight(); y += 4)
            for (int x = 0; x < image.getWidth(); x += 4)
            {
                const auto c = image.getPixelAt (x, y);
                red += c.getRed();
                blue += c.getBlue();
            }
        return red / juce::jmax (1.0, blue);
    };
    for (const auto& [key, warm] : { std::pair<const char*, bool> { "livingroom", true }, { "studio", true }, { "ice", false }, { "booth", false } })
        for (float wider : { 1.0f, 1.8f })
        {
            const auto& arena = sala::allArenas()[static_cast<std::size_t> (sala::findArena (key))];
            auto p = sala::photo::original (arena);
            p.width *= wider;
            p = sala::photo::stagedSize (arena, p);
            sala::ArenaCamera camera;
            sala::photo::aim (camera, arena, p, { 0.0f, 0.0f, 640.0f, 440.0f });
            auto image = sala::light::makeImage (640, 440);
            sala::photo::paint (image, arena, p, camera, {}, 1.0);
            const double ratio = warmth (image);
            check (warm ? ratio > 1.2 : ratio < 0.95, juce::String (key) + ": cor certa, vermelho/azul " + juce::String (ratio, 2));
        }
    for (const char* key : { "singer", "disc", "tube", "piano", "cello" })
    {
        const auto sheet = sala::sprite::load (key);
        sala::sprite::Lighting light;
        light.ambient = light.left = light.right = { 0.6f, 0.6f, 0.6f };
        const auto image = sala::sprite::develop (*sheet, 0, 1, 0.0f, light);
        int solid = 0;
        for (int y = 0; y < image.getHeight(); y += 2)
            for (int x = 0; x < image.getWidth(); x += 2)
                solid += image.getPixelAt (x, y).getAlpha() > 250 ? 1 : 0;
        const double share = 4.0 * solid / (image.getWidth() * image.getHeight());
        check (share > 0.01 && share < 0.9, juce::String (key) + ": objeto aparece, " + juce::String (100.0 * share, 1) + "% do quadro");
    }
}

// Dicas: só na primeira abertura, até o primeiro clique; "?" as traz de volta.
// O PING não pode velar a foto: os tons escuros têm de continuar escuros com o som no ar.
void checkBlacks()
{
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    for (const char* key : { "studio", "cathedral", "livingroom" })
    {
        goTo (processor, sala::allArenas()[static_cast<std::size_t> (sala::findArena (key))]);
        auto* room = find<sala::RoomView> (*editor);
        if (room == nullptr)
            return;
        pose (*room, 0.0);
        const auto dark = [&] { // média do terço mais escuro da faixa do meio
            const auto image = room->createComponentSnapshot (room->getLocalBounds().withTrimmedTop (280).withTrimmedBottom (200), true, 1.0f);
            std::vector<float> light;
            for (int y = 0; y < image.getHeight(); y += 3)
                for (int x = 0; x < image.getWidth() - 380; x += 3)
                    light.push_back (image.getPixelAt (x, y).getPerceivedBrightness() * 255.0f);
            std::sort (light.begin(), light.end());
            const auto third = light.size() / 3;
            return std::accumulate (light.begin(), light.begin() + static_cast<std::ptrdiff_t> (third), 0.0f) / static_cast<float> (third);
        };
        for (int i = 0; i < 400; ++i)
            room->tick (0.05, 0.0f);
        const float rest = dark();
        float worst = 0.0f;
        for (double age : { 0.15, 0.4, 0.8 })
        {
            pose (*room, age);
            worst = juce::jmax (worst, dark() - rest);
        }
        std::cout << key << ": escuros " << juce::String (rest, 1) << ", com PING +" << juce::String (worst, 1) << " de 255" << std::endl;
        check (worst < 5.0f, juce::String (key) + ": o PING nao vela a foto");
    }
    processor.editorBeingDeleted (editor.get());
}

// Arrastar com os materiais trocados: rascunhos no caminho, fino no fim, e a janela nunca espera o pintor.
void checkDrafts()
{
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    goTo (processor, sala::allArenas()[static_cast<std::size_t> (sala::findArena ("studio"))]);
    auto* room = find<sala::RoomView> (*editor);
    if (room == nullptr)
        return;
    const auto set = [&] (const char* id, float v) {
        auto* p = processor.state.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set ("walls", static_cast<float> (sala::brick));
    set ("floor", static_cast<float> (sala::tile));
    set ("ceiling", static_cast<float> (sala::concrete));
    double longest = 0.0;
    const auto turn = [&] (int ms) { // uma volta da janela, medindo o que ela demorou além do pedido
        const double start = juce::Time::getMillisecondCounterHiRes();
        wait (ms);
        longest = juce::jmax (longest, juce::Time::getMillisecondCounterHiRes() - start - ms);
    };
    for (int i = 0; i < 400 && (i < 20 || ! room->isReady() || room->showsDraft()); ++i)
        turn (15); // aqui nascem as texturas
    const double first = longest;
    longest = 0.0;
    int drafts = 0;
    for (int i = 0; i < 60; ++i)
    {
        set ("width", 7.5f + 0.04f * static_cast<float> (i));
        turn (15);
        drafts += room->showsDraft() ? 1 : 0;
    }
    for (int i = 0; i < 200 && (i < 20 || ! room->isReady() || room->showsDraft()); ++i)
        turn (15);
    std::cout << "troca de materiais: maior espera da janela " << juce::roundToInt (first) << " ms; arraste: " << juce::roundToInt (longest)
              << " ms, rascunhos em " << drafts << " de 60 passos, fundo fino " << juce::roundToInt (room->backgroundCost()) << " ms" << std::endl;
    check (room->backgroundCost() < 40.0 || drafts > 20, "o arraste usa rascunhos");
    check (! room->showsDraft(), "ao parar vem o quadro fino");

    // Ao ar livre, o teto avisa que só se ouve.
    if (auto* ceiling = dynamic_cast<juce::TooltipClient*> (findTitled<juce::Button> (*editor, "Ceiling")))
    {
        check (ceiling->getTooltip() != sala::openAirHint, "teto comum sem aviso de ceu");
        goTo (processor, sala::allArenas()[static_cast<std::size_t> (sala::findArena ("ice"))]);
        wait (200);
        check (ceiling->getTooltip() == sala::openAirHint, "aviso de ceu aberto no lago");
    }
    processor.editorBeingDeleted (editor.get());
}

void checkHints()
{
    hintsSeen (true, false);
    for (bool first : { true, false })
    {
        SalaProcessor processor;
        processor.prepareToPlay (48000.0, 256);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
        wait (100);
        auto* hints = findTitled<juce::Component> (*editor, "Hints");
        auto* help = findTitled<juce::Button> (*editor, "Help");
        check (hints != nullptr && help != nullptr && hints->isVisible() == first, first ? "dicas na primeira abertura" : "dicas nao voltam sozinhas");
        if (hints != nullptr && help != nullptr)
        {
            auto* content = hints->getParentComponent();
            if (first)
            {
                content->mouseDown (mouseAt (*content, { 500, 400 }, { 500, 400 }, false));
                check (! hints->isVisible(), "o primeiro clique fecha as dicas");
            }
            help->triggerClick();
            wait (150);
            check (hints->isVisible(), "o botao ? mostra as dicas");
        }
        processor.editorBeingDeleted (editor.get());
    }
}

void checkMouse()
{
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    wait (100);
    auto* room = find<sala::RoomView> (*editor);
    if (room == nullptr)
        return;
    waitFor (*room);
    const auto drag = [&] (juce::Point<float> from, juce::Point<float> to) {
        const auto event = [&] (juce::Point<float> at) {
            return mouseAt (*room, at, from, true);
        };
        room->mouseDown (event (from));
        for (int i = 1; i <= 8; ++i)
        {
            room->mouseDrag (event (from + (to - from) * (static_cast<float> (i) / 8.0f)));
            wait (40);
        }
        room->mouseUp (event (to));
        waitFor (*room);
        wait (400);
    };

    const float x0 = value (processor, "sourcex"), y0 = value (processor, "sourcey");
    const auto target = room->sourcePoint() + juce::Point<float> (90.0f, 30.0f);
    drag (room->sourcePoint(), target);
    check (std::abs (value (processor, "sourcex") - x0) > 0.05f && std::abs (value (processor, "sourcey") - y0) > 0.02f,
           "arrastar a fonte muda sourcex e sourcey");
    // Perto da altura dos olhos o plano do arraste é mais baixo que a caixa: sobra uma pequena diferença.
    check (room->sourcePoint().getDistanceFrom (target) < 16.0f, "a fonte fica sob o mouse (" + juce::String (room->sourcePoint().getDistanceFrom (target)) + " px)");

    const float l0 = value (processor, "listenerx");
    drag (room->micPoint (0), room->micPoint (0) + juce::Point<float> (-80.0f, 0.0f));
    check (value (processor, "listenerx") < l0 - 0.03f, "arrastar o microfone 1 muda listenerx");

    // Encostados no fundo ou nos cantos, a fonte e o microfone continuam na tela e na mão.
    {
        const auto put = [&] (const char* id, float v) { processor.state.getParameter (id)->setValueNotifyingHost (v); };
        const auto place = processor.state.state.getProperty (sala::arenaProperty).toString();
        const float before[] { value (processor, "sourcex"), value (processor, "sourcey"), value (processor, "listenerx"), value (processor, "listenery") };
        // Margem de 30 menos o balanço da câmera (até 7 px para cada lado, conforme o instante); o botão tem 18 de raio.
        const auto seen = juce::Rectangle<float> (0.0f, 0.0f, static_cast<float> (room->getWidth()), static_cast<float> (room->getHeight()) - 170.0f).reduced (23.0f, 26.0f);
        for (const char* key : { "studio", "booth", "cathedral", "bathroom" })
        {
            goTo (processor, sala::allArenas()[static_cast<std::size_t> (sala::findArena (key))]);
            waitFor (*room);
            for (float x : { 0.0f, 1.0f })
            {
                put ("sourcex", x);
                put ("sourcey", 1.0f);
                put ("listenerx", 1.0f - x);
                put ("listenery", 1.0f);
                wait (120);
                check (seen.contains (room->badgePoint()) && seen.contains (room->micBadge (0)), juce::String (key) + ": objetos na tela mesmo no fundo da sala, " + room->badgePoint().toString() + " e " + room->micBadge (0).toString());
            }
            drag (room->micBadge (0), room->micBadge (0) + juce::Point<float> (0.0f, -60.0f));
            check (value (processor, "listenery") < 0.97f, juce::String (key) + ": o microfone sai do fundo arrastado");
        }
        presets::apply (processor.state, sala::factoryPresets().front());
        processor.state.state.setProperty (sala::arenaProperty, place, nullptr);
        put ("sourcex", before[0]);
        put ("sourcey", before[1]);
        put ("listenerx", before[2]);
        put ("listenery", before[3]);
        waitFor (*room);
        wait (200);
    }

    // Clicar na fonte sem arrastar pede a lista; a escolha vale em todos os lugares até voltar ao Auto.
    {
        const auto original = room->onSource;
        int asked = 0;
        room->onSource = [&] (juce::Point<int>) { ++asked; };
        const auto at = room->sourcePoint();
        const float x = value (processor, "sourcex");
        room->mouseDown (mouseAt (*room, at, at, false));
        room->mouseUp (mouseAt (*room, at, at, false));
        check (asked == 1 && std::abs (value (processor, "sourcex") - x) < 1.0e-4f, "clicar na fonte pede a lista");
        room->onSource = original;
        const auto place = processor.state.state.getProperty (sala::arenaProperty).toString();
        processor.state.state.setProperty ("source", "cello", nullptr);
        for (const char* key : { "club", "ice" })
        {
            processor.state.state.setProperty (sala::arenaProperty, key, nullptr);
            wait (120);
            check (room->currentSource() == "cello", juce::String (key) + ": fica a fonte escolhida");
        }
        processor.state.state.setProperty ("source", "", nullptr);
        wait (120);
        check (room->currentSource() == "piano", "em Auto toca a fonte do lugar");
        processor.state.state.setProperty (sala::arenaProperty, place, nullptr);
        waitFor (*room);
        wait (400);
    }

    // Os microfones 2 e 3: aparecem ao ligar, dá para arrastar, trocar de modelo e desligar; trocar de lugar não mexe neles.
    {
        const auto put = [&] (const char* id, float v) {
            auto* param = processor.state.getParameter (id);
            param->setValueNotifyingHost (param->convertTo0to1 (v));
        };
        check (room->micPoint (1).x < 1.0f, "microfone 2 comeca desligado");
        put ("mic2on", 1.0f);
        put ("mic3on", 1.0f);
        put ("mic3x", 0.75f);
        put ("mic3y", 0.6f);
        waitFor (*room);
        wait (200);
        const float x = value (processor, "mic2x"), mine = value (processor, "listenerx");
        drag (room->micBadge (1), room->micBadge (1) + juce::Point<float> (-90.0f, 0.0f));
        check (value (processor, "mic2x") < x - 0.03f && std::abs (value (processor, "listenerx") - mine) < 1.0e-4f, "arrastar o microfone 2 muda so ele");
        const auto original = room->onMic;
        int asked = -1;
        room->onMic = [&] (int i, juce::Point<int>) { asked = i; };
        const auto at = room->micBadge (2);
        room->mouseDown (mouseAt (*room, at, at, false));
        room->mouseUp (mouseAt (*room, at, at, false));
        check (asked == 2, "clicar no microfone 3 pede a lista dele");
        room->onMic = original;
        for (int m = 0; m < sala::numMicModels; ++m)
        {
            put ("mic2model", static_cast<float> (m));
            waitFor (*room);
            check (room->isSourceReady() && room->micPoint (1).x > 1.0f, juce::String (sala::micInfo (m).name) + ": microfone na sala");
        }
        const auto place = static_cast<std::size_t> (sala::currentArena (processor.state));
        goTo (processor, sala::allArenas()[static_cast<std::size_t> (sala::findArena ("chapel"))]);
        waitFor (*room);
        check (value (processor, "mic2on") > 0.5f && value (processor, "mic2x") < x - 0.03f, "trocar de lugar nao mexe nos microfones");
        goTo (processor, sala::allArenas()[place]);
        put ("mic2on", 0.0f);
        put ("mic3on", 0.0f);
        waitFor (*room);
        wait (200);
        check (room->micPoint (1).x < 1.0f, "microfone 2 some ao desligar");
    }

    // Alças de medida, sempre à vista.
    for (const char* id : { "width", "length", "height" })
    {
        const int dimension = id[0] == 'w' ? 0 : (id[0] == 'l' ? 1 : 2);
        const float before = value (processor, id);
        const auto handle = room->handlePoint (dimension);
        drag (handle, handle + (dimension == 2 ? juce::Point<float> (0.0f, -45.0f) : juce::Point<float> (dimension == 0 ? 50.0f : 20.0f, dimension == 0 ? 0.0f : 60.0f)));
        check (value (processor, id) > before + 0.2f, juce::String ("a alca muda ") + id + " " + juce::String (before) + " -> " + juce::String (value (processor, id)));
    }

    // Clique em parede, piso e teto pede a lista; arrastar ali só vira o olhar.
    {
        const auto original = room->onSurface;
        int asked = -1;
        room->onSurface = [&] (int surface, juce::Point<int>) { asked = surface; };
        for (int surface = 0; surface < 3; ++surface)
        {
            const auto at = room->surfacePoint (surface);
            asked = -1;
            room->mouseDown (mouseAt (*room, at, at, false));
            room->mouseUp (mouseAt (*room, at, at, false));
            check (asked == surface, "clicar na superficie " + juce::String (surface) + " pede o material");
        }
        asked = -1;
        const auto at = room->surfacePoint (0);
        const float width = value (processor, "width");
        drag (at, at + juce::Point<float> (60.0f, 0.0f));
        check (asked == -1 && juce::exactlyEqual (value (processor, "width"), width), "arrastar a parede so vira o olhar");
        room->onSurface = original;
        if (auto* walls = findTitled<juce::Button> (*editor, "Walls"))
        {
            walls->triggerClick();
            bool opened = false;
            for (int i = 0; i < 100 && ! opened; ++i)
            {
                wait (2);
                opened = juce::PopupMenu::dismissAllActiveMenus();
            }
            check (opened, "a amostra WALLS abre a lista de materiais");
            wait (200);
        }
        else
            check (false, "amostra WALLS");
    }

    // Trocar o material mostra a consequência com um pulso.
    for (int i = 0; i < 250; ++i)
        room->tick (0.1, 0.0f);
    check (! room->isAnimating(), "parado antes de mexer");
    wait (600);
    processor.state.getParameter ("walls")->setValueNotifyingHost (processor.state.getParameter ("walls")->convertTo0to1 (static_cast<float> (sala::glass)));
    wait (200);
    check (room->isAnimating() && room->sound().pulses.size() == 1, "mudar o material dispara um pulso");

    // A planta posiciona a mesma fonte.
    if (auto* plan = find<sala::PlanView> (*editor))
    {
        const auto event = [&] (juce::Point<float> at) {
            return mouseAt (*plan, at, at, true);
        };
        const auto p = processor.params();
        plan->mouseDown (event (plan->toScreen (sala::sourcePosition (p).x, sala::sourcePosition (p).y)));
        plan->mouseDrag (event (plan->toScreen (0.5 * p.width, 0.5 * p.length)));
        plan->mouseUp (event (plan->toScreen (0.5 * p.width, 0.5 * p.length)));
        check (std::abs (value (processor, "sourcex") - 0.5f) < 0.02f && std::abs (value (processor, "sourcey") - 0.5f) < 0.02f, "a planta posiciona a fonte");
    }

    // Size escala as três dimensões e mantém a proporção.
    auto* size = findTitled<juce::Slider> (*editor, "Room Size");
    check (size != nullptr, "knob Size");
    if (size != nullptr)
    {
        presets::apply (processor.state, sala::factoryPresets().front());
        wait (100);
        const float w = value (processor, "width"), l = value (processor, "length"), h = value (processor, "height");
        size->setValue (size->getValue() * 8.0, juce::sendNotificationSync);
        wait (100);
        check (std::abs (value (processor, "width") - 2.0f * w) < 0.05f && std::abs (value (processor, "length") - 2.0f * l) < 0.05f
                   && std::abs (value (processor, "height") - 2.0f * h) < 0.05f, "Size escala as tres dimensoes");
    }

    // Som de verdade acende a animação; em silêncio ela para.
    for (int i = 0; i < 250; ++i)
        room->tick (0.1, 0.0f);
    check (! room->isAnimating(), "parado em silencio");
    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    juce::Random rnd (2);
    for (int block = 0; block < 60; ++block)
    {
        for (int i = 0; i < 256; ++i)
            for (int ch = 0; ch < 2; ++ch)
                buffer.setSample (ch, i, block >= 30 && block < 34 ? 0.6f * (rnd.nextFloat() - 0.5f) : 0.0f);
        processor.processBlock (buffer, midi);
    }
    check (processor.telemetry().onsets.load() > 0, "o motor detecta o ataque");
    wait (150);
    check (room->isAnimating(), "ataque do audio dispara a onda");
    processor.editorBeingDeleted (editor.get());
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    out.createDirectory();
    const bool seen = hintsSeen (true, false);
    // Sem mais nada, faz tudo. "-imagens", "-contas" e "-janela" fazem só uma parte, para rodar em paralelo
    // (cada uma com o seu HOME); o nome de um cenário desenha só ele.
    const juce::String part (argc > 2 ? argv[2] : "");
    const bool all = part.isEmpty();
    if (all || part == "-imagens" || ! part.startsWith ("-"))
        snapshots (out, part.startsWith ("-") ? juce::String() : part);
    if (all || part == "-contas")
    {
        checkPresets();
        checkBypass();
        checkMono();
        checkState();
        checkArenas();
        checkCamera();
        checkColours();
    }
    if (all || part == "-janela")
    {
        checkBlacks();
        checkDrafts();
        checkHints();
        checkMouse();
    }
    hintsSeen (true, seen); // devolve como estava
    std::cout << (failures == 0 ? "Tudo certo." : "Houve falhas.") << std::endl;
    return failures == 0 ? 0 : 1;
}
