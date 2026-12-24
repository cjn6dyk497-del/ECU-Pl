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
    pedal<ChannelFxProcessor<FaiscaDef>> (out, "faisca");
    pedal<ChannelFxProcessor<BrasaDef>> (out, "brasa");
    pedal<ChannelFxProcessor<ValvulaDef>> (out, "valvula");
    pedal<DobraProcessor> (out, "dobra");
    pedal<ChannelFxProcessor<EcoDef>> (out, "eco");
    pedal<ChannelFxProcessor<MolaDef>> (out, "mola");

    std::cout << (failures == 0 ? "Tudo certo." : "Houve falhas.") << std::endl;
    return failures == 0 ? 0 : 1;
}
