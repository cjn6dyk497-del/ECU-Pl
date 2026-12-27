// Gera imagens do Coro nos três layouts (documentação) e testa o plugin inteiro:
// presets, bypass, trilha mono, estado salvo e independência do tamanho do bloco.
//   coro_snapshot <pasta de saída>
#include "../common/ui/Skin.h"
#include "../plugins/Coro/CoroEditor.h"
#include "../plugins/Coro/CoroPresets.h"

#include <chrono>
#include <iostream>
#include <thread>

namespace
{
constexpr double rate = 48000.0;
constexpr int blockSize = 256;
int failures = 0;

void check (bool ok, const juce::String& what)
{
    if (! ok)
    {
        std::cout << "FALHOU " << what << std::endl;
        ++failures;
    }
}

// Música tocando a 120 BPM.
struct PlayHead final : juce::AudioPlayHead
{
    double ppq = 0.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (120.0);
        info.setPpqPosition (ppq);
        info.setIsPlaying (true);
        return info;
    }
};

// Voz sintética: melodia em dó maior um pouco desafinada, com vibrato e formantes de "a".
std::vector<float> makeVoice (int samples)
{
    static const double notes[] { 60, 64, 67, 65, 62, 57 };
    static const double offset[] { 0.25, -0.2, 0.3, -0.3, 0.15, -0.25 };
    std::vector<float> v (static_cast<std::size_t> (samples));
    double phase = 0.0, power = 0.0;
    for (int i = 0; i < samples; ++i)
    {
        const double t = i / rate, inNote = std::fmod (t, 0.4);
        const auto n = static_cast<std::size_t> (t / 0.4) % 6;
        const double note = notes[n] + offset[n] + 0.3 * std::sin (juce::MathConstants<double>::twoPi * 5.5 * t) * juce::jmin (1.0, inNote * 5.0);
        const double hz = 440.0 * std::pow (2.0, (note - 69.0) / 12.0);
        phase = std::fmod (phase + hz / rate, 1.0);
        double s = 0.0;
        for (int h = 1; h <= 24 && h * hz < 9000.0; ++h)
        {
            const double f = h * hz;
            const auto peak = [f] (double c, double w) { return 1.0 / (1.0 + std::pow ((f - c) / w, 2.0)); };
            const double gain = (peak (750, 130) + 0.6 * peak (1200, 150) + 0.35 * peak (2700, 250) + 0.04) / std::sqrt (static_cast<double> (h));
            s += gain * std::sin (juce::MathConstants<double>::twoPi * h * phase);
        }
        const double envelope = juce::jmin (1.0, inNote / 0.02, (0.4 - inNote) / 0.04);
        v[static_cast<std::size_t> (i)] = static_cast<float> (s * envelope);
        power += v[static_cast<std::size_t> (i)] * v[static_cast<std::size_t> (i)];
    }
    const auto gain = static_cast<float> (0.1 / std::sqrt (power / samples)); // -20 dBFS RMS
    for (auto& s : v)
        s *= gain;
    return v;
}

// Passa a voz pelo plugin, em blocos dados por nextBlock().
template <typename NextBlock>
juce::AudioBuffer<float> play (CoroProcessor& p, const std::vector<float>& voice, int channels, NextBlock&& nextBlock)
{
    PlayHead head;
    p.setPlayHead (&head);
    const int total = static_cast<int> (voice.size());
    juce::AudioBuffer<float> all (channels, total);
    for (int ch = 0; ch < channels; ++ch)
        all.copyFrom (ch, 0, voice.data(), total);
    juce::MidiBuffer midi;
    for (int start = 0; start < total;)
    {
        const int len = juce::jmin (nextBlock(), total - start);
        head.ppq = start / rate * 2.0;
        juce::AudioBuffer<float> part (all.getArrayOfWritePointers(), channels, start, len);
        p.processBlock (part, midi);
        start += len;
    }
    p.setPlayHead (nullptr);
    return all;
}

int fixedBlock() { return blockSize; }

int presetIndex (const juce::String& name)
{
    for (std::size_t i = 0; i < coropresets::list().size(); ++i)
        if (name == coropresets::list()[i].name)
            return static_cast<int> (i);
    check (false, "preset inexistente: " + name);
    return 0;
}

void set (CoroProcessor& p, const char* id, float value)
{
    auto* param = p.state.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

// Os padrões dos parâmetros são os mesmos do contrato (CoroParams.h).
void checkDefaults()
{
    CoroProcessor p;
    const auto a = p.readSettings ({});
    const coro::Settings b;
    const auto same = [] (auto x, auto y) { return std::abs (static_cast<double> (x) - static_cast<double> (y)) < 1.0e-4; };
    bool ok = same (a.context.key, b.context.key) && same (a.context.scale, b.context.scale) && same (a.mix, b.mix) && same (a.output, b.output);
    ok = ok && same (a.tune.speed, b.tune.speed) && same (a.tune.amount, b.tune.amount) && same (a.tune.humanize, b.tune.humanize);
    ok = ok && same (a.pitch.semitones, b.pitch.semitones) && same (a.pitch.cents, b.pitch.cents) && same (a.pitch.formant, b.pitch.formant) && same (a.pitch.mix, b.pitch.mix);
    for (int i = 0; i < 4; ++i)
        ok = ok && a.harmony.voice[i] == b.harmony.voice[i];
    ok = ok && same (a.harmony.level, b.harmony.level) && same (a.harmony.spread, b.harmony.spread) && same (a.harmony.humanize, b.harmony.humanize) && same (a.harmony.formant, b.harmony.formant);
    ok = ok && same (a.doubler.voices, b.doubler.voices) && same (a.doubler.detune, b.doubler.detune) && same (a.doubler.timing, b.doubler.timing) && same (a.doubler.width, b.doubler.width) && same (a.doubler.level, b.doubler.level);
    ok = ok && same (a.vocoder.mode, b.vocoder.mode) && same (a.vocoder.tone, b.vocoder.tone) && same (a.vocoder.formant, b.vocoder.formant) && same (a.vocoder.detail, b.vocoder.detail) && same (a.vocoder.mix, b.vocoder.mix);
    ok = ok && same (a.grit.mode, b.grit.mode) && same (a.grit.drive, b.grit.drive) && same (a.grit.tone, b.grit.tone) && same (a.grit.mix, b.grit.mix);
    ok = ok && same (a.radio.mode, b.radio.mode) && same (a.radio.amount, b.radio.amount) && same (a.radio.noise, b.radio.noise) && same (a.radio.mix, b.radio.mix);
    ok = ok && same (a.chop.pattern, b.chop.pattern) && same (a.chop.division, b.chop.division) && same (a.chop.depth, b.chop.depth) && same (a.chop.smooth, b.chop.smooth) && same (a.chop.pan, b.chop.pan);
    ok = ok && same (a.reverse.size, b.reverse.size) && same (a.reverse.feedback, b.reverse.feedback) && same (a.reverse.mix, b.reverse.mix);
    ok = ok && same (a.halo.mode, b.halo.mode) && same (a.halo.size, b.halo.size) && same (a.halo.decay, b.halo.decay) && same (a.halo.shimmer, b.halo.shimmer) && same (a.halo.tone, b.halo.tone) && same (a.halo.mix, b.halo.mix) && a.halo.freeze == b.halo.freeze;
    check (ok, "padroes dos parametros iguais aos do contrato");
}

void checkPresets()
{
    const auto& all = coropresets::list();
    CoroProcessor reference;
    const auto error = presets::validate (reference.state, all);
    check (error.isEmpty(), "presets: " + error);
    juce::StringArray names;
    for (const auto& preset : all)
        names.add (preset.name);
    names.removeDuplicates (true);
    check (names.size() == static_cast<int> (all.size()), "nomes de preset repetidos");
    check (all.size() >= 40, "pelo menos 40 presets");

    struct Result
    {
        double inDb = 0, outDb = 0, peak = 0, cpu = 0;
        bool finite = true;
    };
    std::vector<Result> results (all.size());
    std::vector<std::unique_ptr<CoroProcessor>> processors;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        processors.push_back (std::make_unique<CoroProcessor>());
        auto& p = *processors.back();
        set (p, "key", 2);
        coropresets::apply (p.state, static_cast<int> (i));
        check (p.readSettings ({}).context.key == 2, utf8 (all[i].name) + ": preset nao muda o tom");
        check (! coropresets::isModified (p.state, static_cast<int> (i)), utf8 (all[i].name) + ": aparece alterado logo ao carregar");
        set (p, "key", 0);
    }

    constexpr int seconds = 4;
    const auto voice = makeVoice (static_cast<int> (rate) * seconds);
    std::atomic<std::size_t> nextPreset { 0 };
    const auto work = [&] {
        for (;;)
        {
            const auto i = nextPreset++;
            if (i >= all.size())
                return;
            auto& p = *processors[i];
            p.prepareToPlay (rate, blockSize);
            const auto start = std::chrono::steady_clock::now();
            const auto out = play (p, voice, 2, fixedBlock);
            auto& r = results[i];
            r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / seconds;
            const int skip = static_cast<int> (rate);
            double in2 = 0.0, out2 = 0.0;
            for (int n = 0; n < out.getNumSamples(); ++n)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double y = out.getSample (ch, n), x = voice[static_cast<std::size_t> (n)];
                    r.finite = r.finite && std::isfinite (y);
                    r.peak = juce::jmax (r.peak, std::abs (y));
                    if (n >= skip)
                    {
                        in2 += x * x;
                        out2 += y * y;
                    }
                }
            const double count = 2.0 * (out.getNumSamples() - skip);
            r.inDb = 10.0 * std::log10 (in2 / count + 1.0e-20);
            r.outDb = 10.0 * std::log10 (out2 / count + 1.0e-20);
        }
    };
    std::vector<std::thread> threads;
    for (int t = 0; t < 3; ++t)
        threads.emplace_back (work);
    for (auto& t : threads)
        t.join();

    std::cout << "preset                       dif. dB   pico   CPU %" << std::endl;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const auto& r = results[i];
        const double difference = r.outDb - r.inDb;
        std::cout << juce::String (all[i].name).paddedRight (' ', 28) << juce::String (difference, 1).paddedLeft (' ', 7)
                  << juce::String (r.peak, 2).paddedLeft (' ', 8) << juce::String (100.0 * r.cpu, 1).paddedLeft (' ', 8) << std::endl;
        check (r.finite, utf8 (all[i].name) + ": NaN ou infinito");
        check (r.peak < 1.0, utf8 (all[i].name) + ": pico " + juce::String (r.peak));
        check (std::abs (difference) < 6.0, utf8 (all[i].name) + ": nivel " + juce::String (difference, 1) + " dB");
    }
}

// Bypass: sai a voz original, só atrasada, amostra por amostra.
void checkBypass()
{
    CoroProcessor p;
    coropresets::apply (p.state, presetIndex ("Night Demon"));
    p.getBypassParameter()->setValueNotifyingHost (1.0f);
    p.prepareToPlay (rate, blockSize);
    const int latency = p.getLatencySamples();
    const auto voice = makeVoice (static_cast<int> (rate));
    const auto out = play (p, voice, 2, fixedBlock);
    float worst = 0.0f;
    for (int n = 0; n < out.getNumSamples(); ++n)
        for (int ch = 0; ch < 2; ++ch)
            worst = juce::jmax (worst, std::abs (out.getSample (ch, n) - (n < latency ? 0.0f : voice[static_cast<std::size_t> (n - latency)])));
    check (juce::exactlyEqual (worst, 0.0f), "bypass devolve a voz seca (" + juce::String (worst) + ")");

    // Mix geral em 0 também é a voz seca, alinhada.
    CoroProcessor q;
    coropresets::apply (q.state, presetIndex ("Night Demon"));
    set (q, "mix", 0);
    q.prepareToPlay (rate, blockSize);
    const auto dry = play (q, voice, 2, fixedBlock);
    worst = 0.0f;
    for (int n = latency; n < dry.getNumSamples(); ++n)
        worst = juce::jmax (worst, std::abs (dry.getSample (0, n) - voice[static_cast<std::size_t> (n - latency)]));
    check (worst < 1.0e-5f, "mix 0 devolve a voz seca (" + juce::String (worst) + ")");
    std::cout << "latencia " << latency << " amostras (" << juce::String (1000.0 * latency / rate, 1) << " ms)" << std::endl;
}

// Mono -> mono é a média dos dois lados de mono -> estéreo, mesmo com blocos maiores que o combinado.
void checkMono()
{
    CoroProcessor mono, stereo;
    const auto layout = [] (const juce::AudioChannelSet& out) {
        juce::AudioProcessor::BusesLayout l;
        l.inputBuses.add (juce::AudioChannelSet::mono());
        l.outputBuses.add (out);
        return l;
    };
    check (mono.setBusesLayout (layout (juce::AudioChannelSet::mono())), "aceita mono -> mono");
    check (stereo.setBusesLayout (layout (juce::AudioChannelSet::stereo())), "aceita mono -> estereo");
    const auto voice = makeVoice (static_cast<int> (rate) * 2);
    const auto big = [] { return 600; };
    for (auto* p : { &mono, &stereo })
    {
        coropresets::apply (p->state, presetIndex ("Trance Gate"));
        p->prepareToPlay (rate, blockSize);
    }
    const auto a = play (mono, voice, 1, big), b = play (stereo, voice, 2, big);
    float worst = 0.0f;
    for (int n = 0; n < a.getNumSamples(); ++n)
        worst = juce::jmax (worst, std::abs (a.getSample (0, n) - 0.5f * (b.getSample (0, n) + b.getSample (1, n))));
    const float level = a.getRMSLevel (0, 0, a.getNumSamples());
    check (worst < 1.0e-5f && level > 0.01f, "trilha mono " + juce::String (worst) + " nivel " + juce::String (level));
}

// O tamanho do bloco do DAW não muda o som.
void checkBlockSizes()
{
    const auto voice = makeVoice (static_cast<int> (rate) * 2);
    for (const char* name : { "Gospel Choir", "Trance Gate", "Follow Me Synth", "Backwards Dream", "Broken Transmission" })
    {
        CoroProcessor a, b;
        for (auto* p : { &a, &b })
        {
            coropresets::apply (p->state, presetIndex (name));
            p->prepareToPlay (rate, 512);
        }
        juce::Random random (5);
        const auto x = play (a, voice, 2, [] { return 512; });
        const auto y = play (b, voice, 2, [&random] { return 1 + random.nextInt (700); });
        float worst = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int n = 0; n < x.getNumSamples(); ++n)
                worst = juce::jmax (worst, std::abs (x.getSample (ch, n) - y.getSample (ch, n)));
        std::cout << "blocos diferentes, " << name << ": diferenca maxima " << worst << std::endl;
        check (worst < 2.0e-3f, juce::String (name) + ": som muda com o tamanho do bloco");
    }
}

// Com a latência compensada pelo DAW, o Chop abre exatamente na grade da música.
void checkGrid()
{
    CoroProcessor p;
    set (p, "chop_on", 1);
    set (p, "chop_smooth", 0);
    p.prepareToPlay (rate, blockSize);
    std::vector<float> tone (static_cast<std::size_t> (rate) * 2);
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.2f * std::sin (0.13f * static_cast<float> (i));
    const auto out = play (p, tone, 2, fixedBlock);
    const int step = 12000, latency = p.getLatencySamples(); // 1/8 a 120 BPM
    double worst = 0.0;
    for (int k = 1; k < 7; ++k)
    {
        int n = k * step - step / 4; // no meio do trecho fechado
        while (n + latency < out.getNumSamples() && std::abs (out.getSample (0, n + latency)) < 0.05f)
            ++n;
        const double ms = 1000.0 * (n - k * step) / rate;
        if (std::abs (ms) > std::abs (worst))
            worst = ms;
    }
    std::cout << "Chop abre a " << juce::String (worst, 2) << " ms da grade" << std::endl;
    check (std::abs (worst) < 2.0, "Chop fora da grade");
}

// Ligar e desligar no meio da nota não estala.
void checkSwitching()
{
    CoroProcessor p;
    set (p, "grit_drive", 6);
    p.prepareToPlay (rate, blockSize);
    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    float previous = 0.0f, steady = 0.0f, switching = 0.0f;
    for (int block = 0; block < 400; ++block)
    {
        if (block >= 200 && block % 10 == 0)
            set (p, "grit_on", (block / 10) % 2 == 0 ? 1.0f : 0.0f);
        if (block == 100)
            set (p, "grit_on", 1);
        for (int i = 0; i < blockSize; ++i)
            for (int ch = 0; ch < 2; ++ch)
                buffer.setSample (ch, i, 0.2f * std::sin (0.0288f * static_cast<float> (block * blockSize + i)));
        p.processBlock (buffer, midi);
        for (int i = 0; i < blockSize; ++i)
        {
            const float jump = std::abs (buffer.getSample (0, i) - previous);
            previous = buffer.getSample (0, i);
            if (block > 40 && block < 200)
                steady = juce::jmax (steady, jump);
            else if (block >= 200)
                switching = juce::jmax (switching, jump);
        }
    }
    check (switching < 1.5f * steady, "estalo ao ligar/desligar: " + juce::String (switching) + " contra " + juce::String (steady));
}

void checkState()
{
    CoroProcessor p;
    coropresets::apply (p.state, presetIndex ("Gospel Choir"));
    set (p, "key", 9);
    set (p, "halo_freeze", 1);
    skin::storeSkin (p.state, skin::tweed);
    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    CoroProcessor other;
    other.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    check (skin::loadSkin (other.state) == skin::tweed, "layout salvo");
    const int index = coropresets::current (other.state);
    check (index == presetIndex ("Gospel Choir"), "nome do preset salvo");
    check (coropresets::isModified (other.state, index), "preset alterado e reconhecido");
    set (other, "halo_freeze", 0);
    check (! coropresets::isModified (other.state, index), "mudar o tom nao altera o preset");
    check (other.readSettings ({}).context.key == 9, "tom salvo");
    for (auto* a : p.getParameters())
        for (auto* b : other.getParameters())
            if (a->getName (100) == b->getName (100) && ! a->getName (100).contains ("Freeze"))
                check (std::abs (a->getValue() - b->getValue()) < 1.0e-6f, "parametro salvo: " + a->getName (100));
}

void savePng (juce::Component& c, const juce::File& file, float scale = 1.0f)
{
    const auto image = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    std::cout << file.getFileName() << " " << image.getWidth() << "x" << image.getHeight() << std::endl;
}

juce::Button* findButton (juce::Component& c, const juce::String& title)
{
    for (auto* child : c.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (child))
            if (b->getTitle() == title)
                return b;
        if (auto* b = findButton (*child, title))
            return b;
    }
    return nullptr;
}

void snapshots (const juce::File& out)
{
    static const char* fileNames[] { "workshop", "studio", "tweed" };
    CoroProcessor p;
    coropresets::apply (p.state, presetIndex ("Sunday Lead"));
    p.prepareToPlay (rate, blockSize);
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditorAndMakeActive());
    editor->setSize (CoroEditor::logicalWidth, CoroEditor::logicalHeight);
    const auto voice = makeVoice (static_cast<int> (rate * 0.95)); // termina no meio de uma nota
    for (int s = 0; s < skin::numSkins; ++s)
    {
        skin::storeSkin (p.state, s);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        play (p, voice, 2, fixedBlock);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60); // a janela acompanha sozinha
        savePng (*editor, out.getChildFile (juce::String ("coro-") + fileNames[s] + ".png"));
    }
    std::cout << "nota cantada " << p.getDetectedHz() << " Hz, saida " << p.getTargetHz() << " Hz" << std::endl;

    // Find key: uma melodia em lá menor, cantada até o botão se dar por satisfeito.
    if (auto* find = findButton (*editor, "Find key"))
    {
        find->triggerClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        static const int tune[] { 57, 60, 59, 57, 64, 62, 60, 59, 57, 55, 57, 65, 64, 60, 57, 57 };
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        double phase = 0.0;
        const int total = static_cast<int> (rate * 14.0) / blockSize;
        for (int block = 0; block < total; ++block)
        {
            const double t = block * blockSize / rate;
            const double hz = 440.0 * std::pow (2.0, (tune[static_cast<int> (t / 0.6) % 16] - 69) / 12.0);
            for (int i = 0; i < blockSize; ++i)
            {
                phase += hz / rate;
                float x = 0.0f;
                for (int h = 1; h <= 8; ++h)
                    x += 0.2f / static_cast<float> (h) * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * h * phase));
                buffer.setSample (0, i, x);
                buffer.setSample (1, i, x);
            }
            p.processBlock (buffer, midi);
            if (block == total / 3)
            {
                juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                savePng (*editor, out.getChildFile ("coro-findkey.png"));
            }
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
        const auto context = p.readSettings ({}).context;
        check (context.key == 9 && context.scale == coro::minorScale, "Find key: la menor, deu " + juce::String (context.key) + " / " + juce::String (context.scale));
        find->triggerClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
        const auto second = p.readSettings ({}).context;
        check (second.key != context.key || second.scale != context.scale, "Next guess troca o tom");
        set (p, "key", 0);
        set (p, "scale", 0);
    }
    else
        check (false, "botao Find key existe");

    // Menor tamanho permitido, para conferir a leitura (não vai para docs/).
    coropresets::apply (p.state, presetIndex ("Gospel Choir"));
    p.getBypassParameter()->setValueNotifyingHost (1.0f);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    editor->setSize (CoroEditor::logicalWidth * 6 / 10, CoroEditor::logicalHeight * 6 / 10);
    savePng (*editor, out.getChildFile ("coro-small.png"));
    p.getBypassParameter()->setValueNotifyingHost (0.0f);

    // O menu de presets abre com uma linha por categoria.
    editor->addToDesktop (0);
    editor->setVisible (true);
    editor->toFront (true); // sem foco na janela o menu fecha logo
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    if (auto* button = findButton (*editor, "Preset"))
        button->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto& desktop = juce::Desktop::getInstance();
    check (desktop.getNumComponents() == 2, "menu de presets abre " + juce::String (desktop.getNumComponents()));
    if (desktop.getNumComponents() == 2)
        savePng (*desktop.getComponent (1), out.getChildFile ("coro-menu.png"));
    juce::PopupMenu::dismissAllActiveMenus();

    // As setas trocam de preset.
    if (auto* next = findButton (*editor, "Next preset"))
        next->triggerClick();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    check (coropresets::current (p.state) == presetIndex ("Gospel Choir") + 1, "seta vai para o proximo preset");
    editor->removeFromDesktop();
    p.editorBeingDeleted (editor.get());
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".");
    out.createDirectory();

    snapshots (out);
    checkDefaults();
    checkState();
    checkBypass();
    checkMono();
    checkSwitching();
    checkGrid();
    checkBlockSizes();
    checkPresets();

    std::cout << (failures == 0 ? "Tudo certo." : "Houve falhas.") << std::endl;
    return failures == 0 ? 0 : 1;
}
