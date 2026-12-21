// Gera imagens da janela do Rig nos três layouts (usado para a documentação).
//   rig_snapshot <pasta de saída>
#include "../plugins/Rig/RigProcessor.h"
#include "../plugins/Rig/RigSkin.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File out (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    out.createDirectory();

    RigProcessor processor;
    processor.prepareToPlay (48000.0, 256);

    for (int s = 0; s < skin::numSkins; ++s)
    {
        processor.setSkin (s);
        std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditorAndMakeActive());
        editor->setSize (1280, 880);
        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        static const char* fileNames[] { "rig-workshop.png", "rig-studio.png", "rig-tweed.png" };
        auto file = out.getChildFile (fileNames[s]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat().writeImageToStream (image, stream);
        std::cout << file.getFullPathName() << std::endl;
        processor.editorBeingDeleted (editor.get());
        editor = nullptr;
    }
    return 0;
}
