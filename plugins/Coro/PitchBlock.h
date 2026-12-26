#pragma once

// Tune, Pitch, Harmony e Doubler sobre uma única análise da voz (PitchDetector) e um
// conjunto de vozes PSOLA (PsolaVoice).
//
//   entrada L/R ─┬─ atraso fixo ──────────────── original, em estéreo ─┐
//                └─ meio (L+R)/2 ─ análise ─┬─ Tune ─ Pitch ───────────┤ voz principal
//                                           ├─ Harmony (4 vozes) ──────┤
//                                           └─ Doubler (2/4/8 vozes) ──┴─ saída
//
// Entrada estéreo: analisar e sintetizar cada lado em separado daria marcas diferentes
// e a imagem ficaria passeando. Por isso todas as vozes nascem do meio. A voz principal só
// vira mono enquanto Tune ou Pitch de fato a alteram; só com Harmony ou Doubler, o estéreo
// original segue amostra por amostra e as vozes são somadas a ele.
//
// Todo o controle anda numa grade fixa de amostras: o resultado não depende do bloco.

#include "CoroParams.h"
#include "PsolaVoice.h"

#include <memory>

namespace coro
{
class PitchBlock
{
public:
    static constexpr double latencySeconds = 0.028;

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        fs = sampleRate;
        latency = static_cast<int> (std::lround (latencySeconds * fs));
        if (reader == nullptr)
            reader = std::make_unique<GrainReader>();
        detector.prepare (fs);
        grid = detector.decimation() * 8; // ~0,7 ms
        const auto size = static_cast<std::size_t> (latency + 0.150 * fs);
        left.prepare (size);
        right.prepare (size);
        mid.prepare (size);
        for (auto& v : voices)
            v.psola.prepare (fs, latency);
        rampSamples = std::max (1, static_cast<int> (0.015 * fs));
        slide = 1.0 - std::exp (-grid / (0.010 * fs));
        prepared = true;
        reset();
    }

    void reset()
    {
        if (! prepared)
            return;
        left.reset(); right.reset(); mid.reset();
        detector.reset();
        now = 0;
        numFrames = 0;
        for (auto& f : track)
            f = Note();
        for (auto& v : voices)
        {
            v.psola.stop();
            v.glideReady = false;
        }
        correction = slowCorrection = 0.0;
        tuneChoice = harmonyChoice = Chooser();
        snapNext = true;
        applyTargets();
    }

    int latencySamples() const { return latency; }

    void setParams (const Context& c, const TuneParams& t, const PitchParams& p, const HarmonyParams& h, const DoublerParams& d)
    {
        key = ((c.key % 12) + 12) % 12;
        scale = std::clamp (c.scale, 0, static_cast<int> (numScales) - 1);
        tune = t;
        pitch = p;
        harmony = h;
        doubler = d;
        applyTargets();
    }

    void process (float* l, float* r, int n)
    {
        if (! prepared)
            return;
        snapNext = false;
        int done = 0;
        while (done < n)
        {
            const int chunk = std::min (n - done, grid - static_cast<int> (now % grid));
            processChunk (l + done, r + done, chunk);
            done += chunk;
        }
    }

    // Altura da voz no instante que está saindo; 0 = sem altura.
    double detectedHz() const
    {
        const Note n = noteAt (static_cast<double> (now - latency));
        return n.voiced ? toHz (n.note) : 0.0;
    }

    // O mesmo, depois de Tune e Pitch.
    double targetHz() const
    {
        const Note n = noteAt (static_cast<double> (now - latency));
        return n.voiced ? toHz (n.note + n.correction + (pitchActive() ? pitchShift : 0.0)) : 0.0;
    }

private:
    static constexpr int frameEvery = 4, trackSize = 128, maxGrid = 1024;
    static constexpr int tuneVoice = 0, pitchVoice = 1, firstHarmony = 2, firstDouble = 6, numVoices = 14;
    static constexpr int noNote = -1000;

    // Passagem em S: sem quinas, e chega exatamente ao alvo ("desligado" é zero de verdade).
    struct Ramp
    {
        float value = 0, target = 0, from = 0;
        int left = 0, length = 1;

        void set (float t, int samples, bool snap)
        {
            if (snap)
            {
                value = target = t;
                left = 0;
            }
            else if (t != target)
            {
                target = t;
                from = value;
                left = length = samples;
            }
        }
        float next()
        {
            if (left > 0)
            {
                const float x = 1.0f - static_cast<float> (--left) / static_cast<float> (length);
                value = left == 0 ? target : from + (target - from) * x * x * (3.0f - 2.0f * x);
            }
            return value;
        }
        bool silent() const { return left == 0 && value == 0.0f; }
        bool full() const { return left == 0 && value == 1.0f; }
    };

    struct Voice
    {
        PsolaVoice psola;
        Ramp gainL, gainR;
        double glide = 0.0;
        bool glideReady = false;
    };

    // Um quadro da análise já com a decisão musical (notas MIDI fracionárias).
    struct Note
    {
        double time = -1.0e9, note = 0.0, correction = 0.0;
        double fast = 0.0, slow = 0.0; // estado da correção, para refazer quadros recentes
        int harmonyNote = 60;
        bool voiced = false;
    };

    // Qual nota da escala o cantor quer. Trocar pede evidência: quanto a nova nota está mais
    // perto que a atual, somado no tempo. Um salto de 2 st convence em ~15 ms; vibrato, portamento
    // e notas de passagem, que mal cruzam o meio do caminho, não trocam nada.
    struct Chooser
    {
        static constexpr double needed = 0.030; // semitom x segundo
        int note = noNote, pending = 0;         // pending: quadros desde que a dúvida começou
        double evidence = 0.0;
    };

    double toHz (double note) const { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }
    double toNote (double hz) const { return 69.0 + 12.0 * std::log2 (hz / 440.0); }

    // ---------------------------------------------------------------- escalas
    static bool inScale (int semitone, int scaleIndex)
    {
        // Bit k = k semitons acima da tônica.
        static constexpr int masks[numScales] = { 0xAB5, 0x5AD, 0x9AD, 0x295, 0x4A9, 0xFFF };
        return ((masks[scaleIndex] >> (((semitone % 12) + 12) % 12)) & 1) != 0;
    }

    // A harmonia nas pentatônicas usa a escala completa, para a terça ser uma terça.
    int harmonyScale() const { return scale == majorPenta ? static_cast<int> (majorScale) : scale == minorPenta ? static_cast<int> (minorScale) : scale; }

    // Nota da escala mais próxima.
    int nearest (double note, int scaleIndex) const
    {
        const int middle = static_cast<int> (std::lround (note));
        int best = middle;
        double distance = 1.0e9;
        for (int k = middle - 3; k <= middle + 3; ++k)
            if (inScale (k - key, scaleIndex) && std::abs (note - k) < distance)
            {
                distance = std::abs (note - k);
                best = k;
            }
        return best;
    }

    // Atualiza a escolha; devolve quantos quadros anteriores já pertenciam à nota nova.
    int choose (Chooser& c, double note, int scaleIndex, bool fresh, double dt, double needed = Chooser::needed) const
    {
        const int candidate = nearest (note, scaleIndex);
        if (fresh || c.note == noNote || ! inScale (c.note - key, scaleIndex))
        {
            c.note = candidate;
            c.evidence = 0.0;
            c.pending = 0;
            return 0;
        }
        const double advantage = std::abs (note - c.note) - std::abs (note - candidate);
        if (candidate != c.note)
        {
            c.evidence += dt * advantage;
            ++c.pending;
        }
        else if (c.evidence > 0.0)
        {
            c.evidence -= dt * 1.0; // de volta à nota: a dúvida se desfaz
            ++c.pending;
        }
        if (c.evidence <= 0.0)
        {
            c.evidence = 0.0;
            c.pending = 0;
        }
        if (candidate == c.note || c.evidence < needed)
            return 0;
        const int since = c.pending - 1;
        c.note = candidate;
        c.evidence = 0.0;
        c.pending = 0;
        return since;
    }

    // Semitons do intervalo a partir de uma nota da escala: a terça sai maior ou menor conforme o grau.
    double intervalFrom (int note, int interval) const
    {
        static constexpr int degrees[numIntervals] = { 0, -7, -5, -4, -3, -2, 0, 2, 3, 4, 5, 7 };
        static constexpr int fixed[numIntervals] = { 0, -12, -9, -7, -5, -4, 0, 4, 5, 7, 9, 12 };
        const int s = harmonyScale();
        if (s == chromatic)
            return fixed[interval];
        int steps = degrees[interval];
        const int direction = steps < 0 ? -1 : 1;
        int k = note;
        while (steps != 0)
        {
            k += direction;
            if (inScale (k - key, s))
                steps -= direction;
        }
        return k - note;
    }

    // ------------------------------------------------------------ parâmetros
    bool pitchChanges() const { return std::abs (pitch.semitones) > 1.0e-4f || std::abs (pitch.cents) > 1.0e-3f || std::abs (pitch.formant) > 1.0e-4f; }
    bool pitchActive() const { return pitch.on && pitch.mix > 0.0f && pitchChanges(); }
    // Com o Pitch predominante, a voz principal é a transposta: Harmony e Doubler partem dela.
    // Abaixo de 50 % ele é só um acompanhamento (por exemplo, uma oitava abaixo).
    bool pitchLeads() const { return pitchActive() && pitch.mix >= 50.0f; }

    int interval (int v) const { return std::clamp (harmony.voice[v], 0, static_cast<int> (numIntervals) - 1); }
    int doubleCount() const { return doubler.voices <= 0 ? 2 : doubler.voices == 1 ? 4 : 8; }

    void applyTargets()
    {
        if (! prepared)
            return;
        const bool snap = snapNext;
        tuneMix.set (tune.on ? 1.0f : 0.0f, rampSamples, snap);
        pitchMix.set (pitchActive() ? std::clamp (pitch.mix * 0.01f, 0.0f, 1.0f) : 0.0f, rampSamples, snap);
        if (snap)
        {
            tuneBlend = tune.on ? 1.0 : 0.0;
            pitchShift = pitch.semitones + 0.01 * pitch.cents;
            pitchFormant = pitch.formant;
            harmonyFormant = harmony.formant;
        }

        // Harmonia: vozes ativas repartidas no estéreo; uma sozinha fica no centro.
        int active = 0;
        for (int v = 0; v < 4; ++v)
            active += interval (v) != voiceOff ? 1 : 0;
        static constexpr float places[5][4] = { {}, { 0 }, { -1, 1 }, { -1, 1, 0 }, { -1, 1, -0.4f, 0.4f } };
        const float harmonyGain = harmony.on ? static_cast<float> (dsp::dbToGain (harmony.level)) : 0.0f;
        int order = 0;
        for (int v = 0; v < 4; ++v)
        {
            const bool on = interval (v) != voiceOff;
            const float place = on ? places[active][order++] : 0.0f;
            setVoice (voices[static_cast<std::size_t> (firstHarmony + v)], on ? harmonyGain : 0.0f, place * harmony.spread * 0.01f, snap);
        }

        // Dobras: o volume é o do conjunto, qualquer que seja o número de vozes.
        static constexpr float sides[8] = { -1, 1, 0.7f, -0.7f, -0.45f, 0.45f, 0.2f, -0.2f };
        const int count = doubleCount();
        const float doubleGain = doubler.on ? static_cast<float> (dsp::dbToGain (doubler.level) / std::sqrt (static_cast<double> (count))) : 0.0f;
        for (int v = 0; v < 8; ++v)
            setVoice (voices[static_cast<std::size_t> (firstDouble + v)], v < count ? doubleGain : 0.0f, sides[v] * doubler.width * 0.01f, snap);
    }

    // Posição -1..1 com potência constante; no centro, ganho 1 em cada lado, como a voz principal.
    void setVoice (Voice& v, float gain, float place, bool snap)
    {
        const double angle = (std::clamp (place, -1.0f, 1.0f) + 1.0) * dsp::kPi * 0.25;
        v.gainL.set (static_cast<float> (gain * std::sqrt (2.0) * std::cos (angle)), rampSamples, snap);
        v.gainR.set (static_cast<float> (gain * std::sqrt (2.0) * std::sin (angle)), rampSamples, snap);
    }

    // Variação lenta entre -1 e 1, função só da voz e do tempo decorrido.
    double drift (int seed, double time, double hz) const
    {
        const double x = time / fs * hz + seed * 0.37 + 1000.0;
        const double base = std::floor (x), t = x - base;
        const auto value = [seed] (std::uint32_t i)
        {
            std::uint32_t h = (i + 0x9E3779B9u) * 0x85EBCA6Bu ^ static_cast<std::uint32_t> (seed + 1) * 0xC2B2AE35u;
            h = (h ^ (h >> 15)) * 0x2C1B3C6Du;
            h = (h ^ (h >> 12)) * 0x297A2D39u;
            h ^= h >> 15;
            return static_cast<double> (h) / 2147483647.5 - 1.0;
        };
        const auto i = static_cast<std::uint32_t> (static_cast<std::int64_t> (base));
        const double a = value (i), b = value (i + 1);
        return a + (b - a) * t * t * (3 - 2 * t);
    }

    // --------------------------------------------------------------- análise
    void control()
    {
        pitchShift += slide * (pitch.semitones + 0.01 * pitch.cents - pitchShift);
        pitchFormant += slide * (pitch.formant - pitchFormant);
        harmonyFormant += slide * (harmony.formant - harmonyFormant);
        const double blendStep = static_cast<double> (grid) / rampSamples;
        tuneBlend = tune.on ? std::min (1.0, tuneBlend + blendStep) : std::max (0.0, tuneBlend - blendStep);

        if ((now / grid) % frameEvery != 0)
            return;

        const auto& frame = detector.analyse();
        const double dt = static_cast<double> (grid * frameEvery) / fs;
        Note n;
        n.time = frame.time;
        n.voiced = frame.voiced;
        if (frame.voiced)
        {
            n.note = toNote (fs / frame.period);
            const bool onset = numFrames == 0 || ! track[static_cast<std::size_t> ((numFrames - 1) % trackSize)].voiced;
            // Os quadros da dúvida que ainda não saíram são refeitos com a nota certa: a análise
            // anda à frente do som, então a troca quase não atrasa.
            // Com Speed baixo a própria lentidão já esconde a dúvida, e segurar a nota antiga só
            // atrasaria a chegada: decide antes.
            const double speed = std::clamp (tune.speed * 0.01, 0.0, 1.0);
            const int late = choose (tuneChoice, n.note, scale, onset, dt, Chooser::needed * (0.13 + 0.87 * speed * speed));
            const int from = earlierFrames (late);
            if (from > 0)
            {
                const Note& before = track[static_cast<std::size_t> ((numFrames - from - 1) % trackSize)];
                correction = before.fast;
                slowCorrection = before.slow;
                for (int k = from; k > 0; --k)
                    updateTune (track[static_cast<std::size_t> ((numFrames - k) % trackSize)], false, k == from, dt);
            }
            updateTune (n, onset, late > 0 && from == 0, dt);
            // Com Tune ligado, o grau vem da nota já corrigida.
            const double base = (tune.on ? static_cast<double> (tuneChoice.note) : n.note) + (pitchLeads() ? pitchShift : 0.0);
            const int lateHarmony = earlierFrames (std::max (choose (harmonyChoice, base, harmonyScale(), onset || tune.on, dt), tune.on ? late : 0));
            n.harmonyNote = harmonyChoice.note;
            for (int k = lateHarmony; k > 0; --k)
                track[static_cast<std::size_t> ((numFrames - k) % trackSize)].harmonyNote = n.harmonyNote;
        }
        track[static_cast<std::size_t> (numFrames % trackSize)] = n;
        ++numFrames;
    }

    // Quantos dos últimos quadros dá para refazer: só os da mesma emissão de voz.
    int earlierFrames (int wanted) const
    {
        const int most = static_cast<int> (std::min<std::int64_t> (numFrames - 1, trackSize / 2));
        int count = 0;
        while (count < std::min (wanted, most) && track[static_cast<std::size_t> ((numFrames - count - 2) % trackSize)].voiced)
            ++count;
        return count;
    }

    void updateTune (Note& n, bool onset, bool changed, double dt)
    {
        const double error = tuneChoice.note - n.note;
        const double speed = std::clamp (tune.speed * 0.01, 0.0, 1.0);
        const double seconds = 0.35 * std::pow (1.0 - speed, 2.5);
        const double follow = seconds < 1.0e-4 ? 1.0 : 1.0 - std::exp (-dt / seconds);
        if (onset)
            correction = slowCorrection = error * speed * speed; // lenta: entra na nota cantada e vai até a certa
        if (changed)
            slowCorrection = error;
        correction += follow * (error - correction);
        slowCorrection += (1.0 - std::exp (-dt / 0.30)) * (error - slowCorrection);

        n.fast = correction;
        n.slow = slowCorrection;

        // Humanize: devolve parte do vibrato e acrescenta uma deriva de poucos cents.
        const double human = std::clamp (tune.humanize * 0.01, 0.0, 1.0);
        const double wanted = correction + 0.6 * human * (slowCorrection - correction) + 0.06 * human * drift (50, n.time, 1.3);
        n.correction = wanted * std::clamp (tune.amount * 0.01, 0.0, 1.0) * tuneBlend;
    }

    // Leitura da altura num instante qualquer, interpolada entre quadros.
    Note noteAt (double time) const
    {
        const int stored = static_cast<int> (std::min<std::int64_t> (numFrames, trackSize));
        if (stored == 0)
            return Note();
        const double hop = static_cast<double> (grid * frameEvery);
        const auto& newest = track[static_cast<std::size_t> ((numFrames - 1) % trackSize)];
        const double back = std::clamp ((newest.time - time) / hop, 0.0, static_cast<double> (stored - 1));
        const auto k = static_cast<std::int64_t> (back);
        const double t = back - static_cast<double> (k);
        const auto& b = track[static_cast<std::size_t> ((numFrames - 1 - k) % trackSize)];
        if (t <= 0.0 || k + 1 >= stored)
            return b;
        const auto& a = track[static_cast<std::size_t> ((numFrames - 2 - k) % trackSize)];
        Note n = t < 0.5 ? b : a;
        if (a.voiced && b.voiced && std::abs (a.note - b.note) < 1.5)
        {
            n.note = b.note + t * (a.note - b.note);
            // Troca de nota com o Tune rápido: degrau, sem deslizar.
            if (std::abs (a.correction - b.correction) < 0.5)
                n.correction = b.correction + t * (a.correction - b.correction);
            else
                n.correction += (t < 0.5 ? b.note : a.note) - n.note;
        }
        return n;
    }

    // --------------------------------------------------------------- síntese
    PsolaVoice::Request request (int index, double centre)
    {
        PsolaVoice::Request r;
        const double ms = 0.001 * fs;
        double offset = 0.0, formant = 0.0;
        const double lead = pitchLeads() ? pitchShift : 0.0;

        if (index >= firstDouble)
        {
            // Cada dobra tem afinação, atraso e deriva próprios. Mesmo com detune e timing
            // em zero sobra um pouco de movimento, para não virar um filtro pente parado.
            const int v = index - firstDouble;
            static constexpr double tuning[8] = { -1, 1, -0.6, 0.6, 0.35, -0.35, 0.85, -0.85 };
            static constexpr double times[8] = { 0.62, 1.0, 0.35, 0.8, 0.5, 0.9, 0.25, 0.72 };
            r.delay = ms * (1.0 + 0.6 * v)
                    + ms * doubler.timing * (times[v] + 0.18 * drift (20 + v, centre, 0.7))
                    + ms * 0.8 * (1.0 + drift (30 + v, centre, 0.4));
            offset = 0.01 * (doubler.detune * (0.8 * tuning[v] + 0.35 * drift (10 + v, centre, 1.7)) + 2.5 * drift (40 + v, centre, 0.9));
        }
        else if (index >= firstHarmony)
        {
            const int v = index - firstHarmony;
            const double human = std::clamp (harmony.humanize * 0.01, 0.0, 1.0);
            r.delay = ms * human * (9.0 + 3.0 * v + 7.0 * drift (v, centre, 0.6));
            offset = 0.14 * human * drift (4 + v, centre, 1.1);
        }

        const Note n = noteAt (centre - r.delay);
        auto& voice = voices[static_cast<std::size_t> (index)];
        r.voiced = n.voiced;
        if (! n.voiced)
        {
            voice.glideReady = false;
            return r;
        }
        r.period = fs / toHz (n.note);

        if (index == tuneVoice)
            r.semitones = n.correction;
        else if (index == pitchVoice)
        {
            r.semitones = n.correction + pitchShift;
            formant = pitchFormant;
        }
        else
        {
            r.semitones = n.correction + lead + offset;
            formant = pitchLeads() ? pitchFormant : 0.0;
            if (index < firstDouble)
            {
                // O intervalo muda de grau deslizando ~20 ms, como um cantor.
                const int type = interval (index - firstHarmony);
                const double wanted = type == voiceOff ? voice.glide : intervalFrom (n.harmonyNote, type);
                if (! voice.glideReady)
                    voice.glide = wanted;
                voice.glide += (1.0 - std::exp (-r.period / (0.020 * fs))) * (wanted - voice.glide);
                voice.glideReady = true;
                r.semitones += voice.glide;
                formant += harmonyFormant;
            }
        }
        r.semitones = std::clamp (r.semitones, -36.0, 36.0);
        r.formant = std::pow (2.0, std::clamp (formant, -12.0, 12.0) / 12.0);
        return r;
    }

    void renderVoice (int index, std::int64_t outPos, int n)
    {
        auto& v = voices[static_cast<std::size_t> (index)];
        if (! v.psola.isRunning())
        {
            v.psola.start (outPos);
            v.glideReady = false;
        }
        v.psola.render (voiceOut.data(), outPos, n, mid, detector, *reader, [this, index] (double c) { return request (index, c); });
    }

    void processChunk (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float a = std::isfinite (l[i]) ? l[i] : 0.0f, b = std::isfinite (r[i]) ? r[i] : 0.0f;
            left.set (now, a);
            right.set (now, b);
            mid.set (now, 0.5f * (a + b));
            ++now;
            if (now % detector.decimation() == 0)
                detector.push (mid, now);
        }
        const std::int64_t outPos = now - n - latency;
        for (int i = 0; i < n; ++i)
        {
            l[i] = left.at (outPos + i);
            r[i] = right.at (outPos + i);
        }

        // Voz principal: original -> afinada -> transposta.
        const bool tuned = ! tuneMix.silent(), shifted = ! pitchMix.silent();
        if (tuned && ! pitchMix.full())
        {
            renderVoice (tuneVoice, outPos, n);
            Ramp m = tuneMix;
            for (int i = 0; i < n; ++i)
            {
                const float g = m.next();
                l[i] += g * (voiceOut[static_cast<std::size_t> (i)] - l[i]);
                r[i] += g * (voiceOut[static_cast<std::size_t> (i)] - r[i]);
            }
        }
        else
            voices[tuneVoice].psola.stop();
        if (shifted)
        {
            renderVoice (pitchVoice, outPos, n);
            Ramp m = pitchMix;
            for (int i = 0; i < n; ++i)
            {
                const float g = m.next();
                l[i] += g * (voiceOut[static_cast<std::size_t> (i)] - l[i]);
                r[i] += g * (voiceOut[static_cast<std::size_t> (i)] - r[i]);
            }
        }
        else
            voices[pitchVoice].psola.stop();
        for (int i = 0; i < n; ++i)
        {
            tuneMix.next();
            pitchMix.next();
        }

        for (int index = firstHarmony; index < numVoices; ++index)
        {
            auto& v = voices[static_cast<std::size_t> (index)];
            if (v.gainL.silent() && v.gainR.silent())
            {
                v.psola.stop();
                continue;
            }
            renderVoice (index, outPos, n);
            for (int i = 0; i < n; ++i)
            {
                l[i] += v.gainL.next() * voiceOut[static_cast<std::size_t> (i)];
                r[i] += v.gainR.next() * voiceOut[static_cast<std::size_t> (i)];
            }
        }

        if (now % grid == 0)
            control();
    }

    double fs = 48000.0;
    int latency = 0, grid = 32, rampSamples = 720;
    bool prepared = false, snapNext = true;
    std::int64_t now = 0;

    int key = 0, scale = majorScale;
    TuneParams tune;
    PitchParams pitch;
    HarmonyParams harmony;
    DoublerParams doubler;

    Tape left, right, mid;
    PitchDetector detector;
    std::unique_ptr<GrainReader> reader;
    std::array<Voice, numVoices> voices;
    std::array<float, maxGrid> voiceOut {};

    std::array<Note, trackSize> track;
    std::int64_t numFrames = 0;

    Ramp tuneMix, pitchMix;
    double tuneBlend = 0.0, pitchShift = 0.0, pitchFormant = 0.0, harmonyFormant = 0.0, slide = 0.1;
    double correction = 0.0, slowCorrection = 0.0;
    Chooser tuneChoice, harmonyChoice;
};
} // namespace coro
