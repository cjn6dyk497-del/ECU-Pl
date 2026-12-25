// Gera imagens do Rig e dos pedais avulsos nos três layouts (documentação) e
// confere que a chave do pedal, o bypass e o layout salvo funcionam na janela.
//   layout_snapshot <pasta de saída>
#include "../common/plugin/ChannelFxProcessor.h"
#include "../plugins/Dobra/DobraProcessor.h"
#include "../plugins/Rig/RigProcessor.h"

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

const char* fileNames[] { "workshop", "studio", "tweed" };

template <typename Processor>
void snapshot (const juce::File& out, const juce::String& name, bool isRig)
{
    Processor processor;
    processor.prepareToPlay (48000.0, 256);

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    for (int s = 0; s < skin::numSkins; ++s)
    {
        skin::storeSkin (processor.state, s);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400); // a janela acompanha sozinha
        if (isRig)
            editor->setSize (1280, 880);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        auto file = out.getChildFile (name + "-" + fileNames[s] + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << file.getFileName() << " " << editor->getWidth() << "x" << editor->getHeight() << std::endl;
    }
    processor.editorBeingDeleted (editor.get());
    editor = nullptr;

    // O layout vai junto com o projeto.
    juce::MemoryBlock saved;
    processor.getStateInformation (saved);
    Processor other;
    other.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (skin::loadSkin (other.state) == skin::tweed, name + ": layout salvo e restaurado");
}

Footswitch* findSwitch (juce::Component& c)
{
    for (auto* child : c.getChildren())
    {
        if (auto* f = dynamic_cast<Footswitch*> (child))
            return f;
        if (auto* f = findSwitch (*child))
            return f;
    }
    return nullptr;
}

// Pisar na chave muda o bypass do DAW, e em bypass sai o sinal seco.
template <typename Processor>
void checkBypass (const juce::String& name)
{
    Processor processor;
    processor.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
    auto* power = findSwitch (*editor);
    check (power != nullptr && power->getToggleState(), name + ": chave comeca ligada");
    if (power == nullptr)
        return;

    power->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    check (processor.getBypassParameter()->getValue() >= 0.5f, name + ": chave liga o bypass");
    check (! power->getToggleState(), name + ": chave apagada em bypass");

    juce::AudioBuffer<float> buffer (2, 256);
    juce::MidiBuffer midi;
    const int latency = processor.getLatencySamples();
    float worst = 0.0f;
    const auto input = [] (int n) { return n < 0 ? 0.0f : 0.3f * std::sin (0.05f * static_cast<float> (n)); };
    for (int block = 0; block < 20; ++block)
    {
        for (int i = 0; i < 256; ++i)
            for (int ch = 0; ch < 2; ++ch)
                buffer.setSample (ch, i, input (block * 256 + i));
        processor.processBlock (buffer, midi);
        if (block >= 10)
            for (int i = 0; i < 256; ++i)
                worst = juce::jmax (worst, std::abs (buffer.getSample (0, i) - input (block * 256 + i - latency)));
    }
    check (juce::exactlyEqual (worst, 0.0f), name + ": bypass devolve o sinal seco (" + juce::String (worst) + ")");

    processor.getBypassParameter()->setValueNotifyingHost (0.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    check (power->getToggleState(), name + ": chave acompanha o bypass do DAW");
    processor.editorBeingDeleted (editor.get());
}

// Som do Rig com a guitarra só numa das entradas (left ou right).
juce::AudioBuffer<float> playRig (juce::AudioProcessor::WrapperType type, bool left, bool mono = false)
{
    juce::AudioProcessor::setTypeOfNextNewPlugin (type);
    RigProcessor processor;
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    processor.setPlayConfigDetails (2, 2, 48000.0, 256);
    processor.state.getParameter (RigProcessor::outputModeId)->setValueNotifyingHost (mono ? 1.0f : 0.0f);
    processor.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> buffer (2, 256), result (2, 256 * 40);
    juce::MidiBuffer midi;
    for (int block = 0; block < 40; ++block)
    {
        buffer.clear();
        for (int i = 0; i < 256; ++i)
            buffer.setSample (left ? 0 : 1, i, 0.2f * std::sin (0.03f * static_cast<float> (block * 256 + i)));
        processor.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch)
            result.copyFrom (ch, block * 256, buffer, ch, 0, 256);
    }
    return result;
}

// No app avulso a guitarra pode estar em qualquer entrada; no DAW o estéreo fica como veio.
void checkStandaloneInput()
{
    const auto a = playRig (juce::AudioProcessor::wrapperType_Standalone, true);
    const auto b = playRig (juce::AudioProcessor::wrapperType_Standalone, false);
    const auto n = a.getNumSamples();
    float difference = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
            difference = juce::jmax (difference, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    check (juce::exactlyEqual (difference, 0.0f), "rig: app avulso igual nas duas entradas (" + juce::String (difference) + ")");
    const auto l = a.getRMSLevel (0, n / 2, n / 2), r = a.getRMSLevel (1, n / 2, n / 2);
    check (l > 0.01f && r > 0.5f * l && l > 0.5f * r, "rig: app avulso sai dos dois lados " + juce::String (l) + " / " + juce::String (r));
    const auto daw = playRig (juce::AudioProcessor::wrapperType_VST3, true);
    const auto dl = daw.getRMSLevel (0, n / 2, n / 2), dr = daw.getRMSLevel (1, n / 2, n / 2);
    check (dl > 2.0f * dr, "rig: no DAW o estereo nao e somado " + juce::String (dl) + " / " + juce::String (dr));
    const auto m = playRig (juce::AudioProcessor::wrapperType_Standalone, true, true);
    float side = 0.0f, error = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        side = juce::jmax (side, std::abs (m.getSample (0, i) - m.getSample (1, i)));
        error = juce::jmax (error, std::abs (m.getSample (0, i) - 0.5f * (a.getSample (0, i) + a.getSample (1, i))));
    }
    check (juce::exactlyEqual (side, 0.0f) && error < 1.0e-5f, "rig: modo mono soma os dois lados " + juce::String (side) + " / " + juce::String (error));
    std::cout << "app avulso L/R " << l << " " << r << "  DAW L/R " << dl << " " << dr << std::endl;
}

// Trilha mono (mono -> mono): igual à média dos dois lados da versão mono -> estéreo.
template <typename Processor>
void checkMonoTrack (const juce::String& name)
{
    Processor mono, stereo;
    const auto layout = [] (const juce::AudioChannelSet& out) {
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (juce::AudioChannelSet::mono());
        l.outputBuses.add (out);
        return l;
    };
    check (mono.setBusesLayout (layout (juce::AudioChannelSet::mono())), name + ": aceita mono -> mono");
    check (stereo.setBusesLayout (layout (juce::AudioChannelSet::stereo())), name + ": aceita mono -> estereo");
    mono.prepareToPlay (48000.0, 256);
    stereo.prepareToPlay (48000.0, 256);
    juce::AudioBuffer<float> one (1, 600), two (2, 600); // maior que o bloco combinado
    juce::MidiBuffer midi;
    float worst = 0.0f, level = 0.0f;
    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < 600; ++i)
        {
            one.setSample (0, i, 0.2f * std::sin (0.03f * static_cast<float> (block * 600 + i)));
            two.setSample (0, i, one.getSample (0, i));
            two.setSample (1, i, 0.0f);
        }
        mono.processBlock (one, midi);
        stereo.processBlock (two, midi);
        for (int i = 0; i < 600; ++i)
            worst = juce::jmax (worst, std::abs (one.getSample (0, i) - 0.5f * (two.getSample (0, i) + two.getSample (1, i))));
        level = one.getRMSLevel (0, 0, 600);
    }
    check (worst < 1.0e-4f && level > 0.005f, name + ": trilha mono " + juce::String (worst) + " nivel " + juce::String (level));
}

template <typename Processor>
void pedal (const juce::File& out, const juce::String& name)
{
    snapshot<Processor> (out, name, false);
    checkBypass<Processor> (name);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    out.createDirectory();

    snapshot<RigProcessor> (out, "rig", true);
    checkStandaloneInput();
    checkMonoTrack<RigProcessor> ("rig");
    checkMonoTrack<DobraProcessor> ("dobra");
    pedal<ChannelFxProcessor<FaiscaDef>> (out, "faisca");
    pedal<ChannelFxProcessor<BrasaDef>> (out, "brasa");
    pedal<ChannelFxProcessor<ValvulaDef>> (out, "valvula");
    pedal<DobraProcessor> (out, "dobra");
    pedal<ChannelFxProcessor<EcoDef>> (out, "eco");
    pedal<ChannelFxProcessor<MolaDef>> (out, "mola");

    std::cout << (failures == 0 ? "Tudo certo." : "Houve falhas.") << std::endl;
    return failures == 0 ? 0 : 1;
}
