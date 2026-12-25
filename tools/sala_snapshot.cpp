// Gera as imagens da Sala nos três layouts, com um pulso no meio do caminho, e confere
// presets, bypass, trilha mono, estado salvo e o arraste na janela.
//   sala_snapshot <pasta de saída> [preset] [visão: 3d ou plan]
#include "../plugins/Sala/RoomView.h"
#include "../plugins/Sala/SalaPresets.h"
#include "../plugins/Sala/SalaProcessor.h"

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

void snapshots (const juce::File& out, const juce::String& preset, bool plan)
{
    static const char* names[] { "workshop", "studio", "tweed" };
    static const char* rooms[] { "Empty Room", "Tracking Room", "Village Chapel" };
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    editor->setSize (1280, 880);
    auto* room = find<sala::RoomView> (*editor);
    check (room != nullptr, "a janela tem a sala");
    if (room == nullptr)
        return;
    for (int s = 0; s < skin::numSkins; ++s)
    {
        skin::storeSkin (processor.state, s);
        const auto* chosen = sala::findPreset (preset.isNotEmpty() ? preset : juce::String (rooms[s]));
        check (chosen != nullptr, "preset da imagem existe");
        if (chosen != nullptr)
            presets::apply (processor.state, *chosen);
        if (s == skin::estudio)
            processor.state.getParameter ("delayon")->setValueNotifyingHost (1.0f); // mostra o delay e o asterisco
        room->setPlan (plan);
        for (int i = 0; i < 40; ++i)
            room->tick (0.1, 0.0f); // deixa a câmera chegar e as ondas antigas saírem
        wait (200);
        for (int i = 0; i < 80; ++i)
            room->tick (0.1, 0.0f);
        room->ping();
        for (int i = 0; i < 15 + 3 * s; ++i)
            room->tick (0.05, 0.05f);
        wait (50); // a janela leva o pulso para o gráfico do tempo
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        auto frame = room->createComponentSnapshot (room->getLocalBounds(), true, 1.0f);
        std::cout << "janela " << juce::String (t1 - t0, 1) << " ms, quadro da sala " << juce::String (juce::Time::getMillisecondCounterHiRes() - t1, 1) << " ms" << std::endl;
        auto file = out.getChildFile (juce::String ("sala-") + names[s] + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << file.getFileName() << " " << image.getWidth() << "x" << image.getHeight() << std::endl;
    }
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
    check (categories.size() == 10, "dez categorias");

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
    juce::MemoryBlock saved;
    a.getStateInformation (saved);
    SalaProcessor b;
    b.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (skin::loadSkin (b.state) == skin::tweed, "layout salvo");
    check (b.state.state.getProperty (presets::nameProperty).toString() == "Dub Cave", "nome do preset salvo");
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

void checkMouse()
{
    SalaProcessor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    wait (100);
    auto* room = find<sala::RoomView> (*editor);
    if (room == nullptr)
        return;
    const auto mouse = juce::Desktop::getInstance().getMainMouseSource();
    const auto drag = [&] (juce::Point<float> from, juce::Point<float> to) {
        const auto event = [&] (juce::Point<float> at) {
            return juce::MouseEvent (mouse, at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     room, room, juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), 1, true);
        };
        room->mouseDown (event (from));
        for (int i = 1; i <= 8; ++i)
        {
            room->mouseDrag (event (from + (to - from) * (static_cast<float> (i) / 8.0f)));
            wait (40);
        }
        room->mouseUp (event (to));
        wait (500);
    };

    const float x0 = value (processor, "sourcex"), y0 = value (processor, "sourcey");
    const auto target = room->sourcePoint() + juce::Point<float> (90.0f, 30.0f);
    drag (room->sourcePoint(), target);
    check (std::abs (value (processor, "sourcex") - x0) > 0.05f && std::abs (value (processor, "sourcey") - y0) > 0.02f,
           "arrastar a fonte muda sourcex e sourcey");
    check (room->sourcePoint().getDistanceFrom (target) < 3.0f, "a fonte fica sob o mouse (" + juce::String (room->sourcePoint().getDistanceFrom (target)) + " px)");

    const float l0 = value (processor, "listenerx");
    drag (room->listenerPoint(), room->listenerPoint() + juce::Point<float> (-80.0f, 0.0f));
    check (value (processor, "listenerx") < l0 - 0.05f, "arrastar o ouvinte muda listenerx");

    const float w0 = value (processor, "width");
    const auto wall = room->wallPoint (true);
    drag (wall, wall + juce::Point<float> (40.0f, 0.0f));
    check (value (processor, "width") > w0 + 0.3f, "arrastar a parede direita alarga a sala " + juce::String (w0) + " -> " + juce::String (value (processor, "width")));

    // Size escala as três dimensões e mantém a proporção.
    auto* size = findTitled<juce::Slider> (*editor, "Room Size");
    check (size != nullptr, "knob Size");
    if (size != nullptr)
    {
        const float w = value (processor, "width"), l = value (processor, "length"), h = value (processor, "height");
        size->setValue (size->getValue() * 8.0, juce::sendNotificationSync);
        wait (100);
        check (std::abs (value (processor, "width") - 2.0f * w) < 0.05f && std::abs (value (processor, "length") - 2.0f * l) < 0.05f
                   && std::abs (value (processor, "height") - 2.0f * h) < 0.05f, "Size escala as tres dimensoes");
    }

    // Som de verdade acende a animação; em silêncio ela para.
    for (int i = 0; i < 100; ++i)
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
    snapshots (out, argc > 2 ? argv[2] : "", argc > 3 && juce::String (argv[3]) == "plan");
    if (argc <= 2)
    {
        checkPresets();
        checkBypass();
        checkMono();
        checkState();
        checkMouse();
    }
    std::cout << (failures == 0 ? "Tudo certo." : "Houve falhas.") << std::endl;
    return failures == 0 ? 0 : 1;
}
