#pragma once
#include "RoomDsp.h"
#include <atomic>

// Sala: reflexões iniciais pelas fontes-imagem, cauda por rede de atrasos e delay estéreo.
//
//   entrada ─┬───────────────────────────────────────────────► seco (é o som direto)
//            ├─► delay ──► nível ──────────────┐
//            │      └──► delayToRoom ─┐        ├─► cortes ► largura ► mix ► saída
//            └────────────────────────┴► sala ─┘
//   sala: linha ─┬─► até 62 reflexões ► early
//                └─► difusores ► cauda ► late
//   Cada microfone (até três) tem as suas reflexões, a sua cauda e o seu timbre; depois vêm nível e pan.
//   Com um só, o som direto é o próprio seco. Com mais de um, cada um traz também o seu som direto,
//   e o tempo zero é o do microfone mais perto da fonte.
//   Da segunda batida em diante a reflexão se espalha (difusor próprio), como numa parede de verdade.
//   Ao ar livre: chão ► early; ecos das encostas ► difusor largo ► late; a cauda é só um sussurro.
//
// Sem latência. Mudança de geometria usa passagem cruzada, sem deslizar a afinação.
namespace sala
{
// Níveis para o desenho; escritos no áudio, lidos pela janela.
struct Telemetry
{
    std::atomic<float> input { 0 }, early { 0 }, late { 0 }, delay { 0 }; // RMS linear suavizado
    std::atomic<unsigned> onsets { 0 };      // sobe 1 a cada ataque detectado na entrada
    std::atomic<float> onsetLevel { 0 };     // nível (pico) do último ataque
};

class RoomEngine
{
public:
    static constexpr double maxDelaySeconds = 4.0; // sincronizado e mais longo que isso: usa a metade

    void prepare (double sampleRate, int)
    {
        fs = sampleRate;
        for (auto& ear : roomLines)
            for (auto& band : ear)
                band.prepare (static_cast<int> (longestPath * fs));
        for (auto& l : echoLines)
            l.prepare (static_cast<int> (maxDelaySeconds * fs));
        tail.prepare (fs);
        for (std::size_t e = 0; e < 2; ++e)
        {
            diffuser[e].prepare (fs, Diffuser::tail, e == 1);
            for (auto& path : paths)
            {
                path.scatter[e].prepare (fs, Diffuser::scatter, e == 1);
                path.hillside[e].prepare (fs, Diffuser::hillside, e == 1);
                path.tailLine[e].prepare (static_cast<int> (0.25 * fs));
            }
        }
        bassSplit = static_cast<float> (1.0 - std::exp (-2 * dsp::kPi * 450.0 / fs));

        splitLow = static_cast<float> (1.0 - std::exp (-2 * dsp::kPi * 350.0 / fs));
        splitHigh = static_cast<float> (1.0 - std::exp (-2 * dsp::kPi * 1400.0 / fs));
        for (auto* g : { &earlyLevel, &lateLevel, &tailInput, &spread, &rough, &echoIn, &echoLevel, &echoToRoom, &feedback, &pingPong, &width, &dry, &wet, &tint })
            g->prepare (fs, 0.02);
        for (auto* g : { &lowCut, &highCut, &tone })
            g->prepare (fs / chunkSize, 0.03);
        roomFade = std::max (1, static_cast<int> (0.04 * fs / chunkSize)) * chunkSize;
        echoFade = std::max (1, static_cast<int> (0.05 * fs / chunkSize)) * chunkSize;
        for (auto& hp : echoHp)
            hp.set (fs, 40.0);
        meterCoeff = 1.0 - std::exp (-chunkSize / (0.1 * fs));
        fastRelease = static_cast<float> (std::exp (-1.0 / (0.03 * fs)));
        slowCoeff = static_cast<float> (1.0 - std::exp (-1.0 / (0.1 * fs)));
        reset();
    }

    void reset()
    {
        for (auto& ear : roomLines)
            for (auto& band : ear)
                band.reset();
        for (auto& l : echoLines)
            l.reset();
        tail.reset();
        for (auto& d : diffuser)
            d.reset();
        for (auto& path : paths)
            path.reset();
        dryTone.reset();
        echoTone.reset();
        for (auto* pair : { &wetHp, &wetLp, &echoHp, &echoLp })
            for (auto& f : *pair)
                f.reset();
        lowState = highState = {};
        position = 0;
        tickPhase = 0;
        echoSilence = echoLines[0].length();
        meters = {};
        fast = slow = 0;
        cooldown = pendingOnset = 0;
        levels.input = levels.early = levels.late = levels.delay = 0.0f;
        fresh = true; // os primeiros parâmetros entram sem suavizar
        applyParams();
    }

    void setParams (const Params& p)
    {
        params = p;
        applyParams();
    }

    void process (float* left, float* right, int n)
    {
        int done = 0;
        while (done < n)
        {
            if (tickPhase == 0)
                tick();
            const int m = std::min (n - done, chunkSize - tickPhase);
            processChunk (left + done, right + done, m);
            done += m;
            tickPhase = (tickPhase + m) % chunkSize;
        }
    }

    const Telemetry& telemetry() const { return levels; }

private:
    static constexpr int earlyOrder = 3, numTaps = std::max (reflectionCount (earlyOrder), openAirCount);
    static constexpr double longestPath = 4.1; // segundos: os ecos de longe
    enum Group { clean = 0, scattered, distant, straight, numGroups };
    using Groups = float[numGroups][2][chunkSize]; // [grupo][ouvido]
    static constexpr std::size_t u (int i) { return static_cast<std::size_t> (i); }

    struct Tap
    {
        int delay[2] {};      // esquerda, direita
        float gain[2][3] {};  // por ouvido: tudo, passa-baixas de 1,4 kHz, passa-baixas de 350 Hz
        Group group = clean;
    };

    struct MicSet
    {
        std::array<Tap, static_cast<std::size_t> (numTaps)> taps {};
        int count = 0;
        float tailGain = 0;
        int tailWait = 0;         // quanto a cauda demora a mais para chegar a este microfone
        float side[2] { 1, 1 };   // nível e pan
        float merge = 0;          // 1 = uma cápsula só: os dois canais viram um
        float bassAgree = 0;      // quanto os dois canais da cauda concordam nos graves
        int model = 0;
        double lowEnd = 1, highEnd = 1; // cor da cauda em relação aos médios
    };

    struct RoomSet
    {
        std::array<MicSet, maxMics> mics {};
        std::array<bool, maxMics> on { true, false, false };
        int tailDelay = 0;
        float tailFeed[3] { 1, 0, 0 }; // cor da entrada da cauda, nas mesmas três faixas
    };

    // O timbre de um microfone nos dois canais; a troca de modelo acompanha a passagem cruzada da sala.
    struct Tone
    {
        std::array<std::array<mic::ToneFilter, 2>, 2> filter; // [conjunto][canal]
        int model[2] { -1, -1 };

        void reset() { for (auto& pair : filter) for (auto& f : pair) f.reset(); }
        void copyLeftToRight() { for (auto& pair : filter) pair[1] = pair[0]; } // uma cápsula só: os canais são iguais
        void choose (int set, int wanted, double sampleRate, bool follow)
        {
            const auto now = static_cast<std::size_t> (set), other = 1 - now;
            if (follow && model[other] == wanted)
                filter[now] = filter[other];
            else
                for (auto& f : filter[now])
                {
                    f.set (micInfo (wanted), sampleRate);
                    f.reset();
                }
            model[now] = wanted;
        }
        float process (int set, std::size_t channel, float x, bool fading, float t)
        {
            const double in = static_cast<double> (x) + 1.0e-24;
            double y = filter[static_cast<std::size_t> (set)][channel].process (in);
            if (fading)
                y += static_cast<double> (t) * (filter[static_cast<std::size_t> (1 - set)][channel].process (in) - y);
            return static_cast<float> (y);
        }
    };

    struct MicPath
    {
        std::array<Diffuser, 2> scatter, hillside;
        std::array<ChunkLine, 2> tailLine;
        Tone tone;
        float sideBass = 0, midBass = 0;
        float arriving = 1;       // quem acabou de ligar ouve a cauda chegar aos poucos
        int lingering = 0;        // amostras que quem desligou ainda tem para se calar
        bool active = true;

        void reset()
        {
            for (auto* pair : { &scatter, &hillside })
                for (auto& d : *pair)
                    d.reset();
            for (auto& l : tailLine)
                l.reset();
            tone.reset();
            sideBass = midBass = 0;
        }
    };

    static float level (float db, float muteAt = -36.0f) { return db <= muteAt + 0.01f ? 0.0f : static_cast<float> (dsp::dbToGain (std::min (db, 24.0f))); }

    static double square (float x) { return static_cast<double> (x) * static_cast<double> (x); }

    static double finite (double x, double low, double high, double fallback) { return std::isfinite (x) ? std::clamp (x, low, high) : fallback; }

    static bool sameRoom (const Params& a, const Params& b)
    {
        return a.width == b.width && a.length == b.length && a.height == b.height && a.walls == b.walls && a.floor == b.floor
            && a.ceiling == b.ceiling && a.sourceX == b.sourceX && a.sourceY == b.sourceY && a.listenerX == b.listenerX
            && a.listenerY == b.listenerY && a.decay == b.decay && a.damping == b.damping && a.preDelay == b.preDelay
            && a.diffusion == b.diffusion && a.openAir == b.openAir && a.source == b.source && a.micModel == b.micModel
            && a.micLevel == b.micLevel && a.micPan == b.micPan && a.more == b.more && a.micAlign == b.micAlign && a.micSound == b.micSound;
    }

    int echoSamples() const
    {
        static constexpr double beats[] = { 0, 2, 1, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
        double seconds = finite (params.delayTime, 20.0, 2000.0, 350.0) / 1000.0;
        if (params.delaySync > 0)
        {
            seconds = beats[std::min (params.delaySync, 7)] * 60.0 / finite (params.bpm, 10.0, 999.0, 120.0);
            while (seconds > maxDelaySeconds)
                seconds *= 0.5;
        }
        return std::max (chunkSize, static_cast<int> (std::lround (seconds * fs)));
    }

    void applyParams()
    {
        const auto& p = params;
        if (fresh || ! sameRoom (p, roomParams))
        {
            roomParams = p;
            roomDirty = true;
        }
        earlyLevel.setTarget (level (p.early));
        lateLevel.setTarget (level (p.late));
        tailInput.setTarget (p.freeze ? 0.0 : 1.0);
        spread.setTarget (0.0072 * finite (p.diffusion, 0, 100, 70));
        rough.setTarget (0.01 * finite (p.diffusion, 0, 100, 70));
        tail.setFreeze (p.freeze);
        tail.setMotion (finite (p.motion, 0, 100, 20) / 100.0);

        echoIn.setTarget (p.delayOn ? 1.0 : 0.0);
        echoLevel.setTarget (p.delayOn ? level (p.delayLevel) : 0.0f);
        echoToRoom.setTarget (finite (p.delayToRoom, 0, 100, 0) / 100.0);
        feedback.setTarget (p.delayOn ? finite (p.feedback, 0, 95, 0) / 100.0 : 0.0);
        pingPong.setTarget (p.pingPong ? 1.0 : 0.0);
        tone.setTarget (std::log2 (900.0 * std::pow (20.0, finite (p.delayTone, 0, 10, 6) / 10.0)));

        lowCut.setTarget (std::log2 (finite (p.lowCut, 20, 1000, 80)));
        highCut.setTarget (std::log2 (finite (p.highCut, 1000, 20000, 14000)));
        width.setTarget (finite (p.stereo, 0, 150, 100) / 100.0);

        // Mesma potência em toda a faixa: seco no máximo em 0, efeito no máximo em 100.
        const double m = finite (p.mix, 0, 100, 30) / 100.0, gain = dsp::dbToGain (finite (p.output, -60, 24, 0));
        dry.setTarget (m >= 1.0 ? 0.0 : gain * std::cos (0.5 * dsp::kPi * m));
        wet.setTarget (gain * std::sin (0.5 * dsp::kPi * m));
        tint.setTarget (p.micSound ? 1.0 : 0.0);
        wantedEcho = echoSamples();
    }

    // Reflexões, atraso e nível da cauda para a geometria atual. Não aloca.
    void computeRoom (RoomSet& set) const
    {
        const auto& p = roomParams;
        const double pre = finite (p.preDelay, 0, 200, 0) / 1000.0;
        const int longest = static_cast<int> (longestPath * fs);
        const auto src = sourcePosition (p);

        // A cauda entra quando as reflexões começam a se amontoar: um livre caminho médio
        // depois do som direto, mais o tempo da linha mais curta.
        const double onset = detail::dimensions (p).meanFreePath() / speedOfSound;
        set.tailDelay = std::min (longest, static_cast<int> (std::lround ((onset + pre) * fs)));

        const int count = micCount (p);
        double first = 1.0e9;
        for (int i = 0; i < maxMics; ++i)
            if (micOn (p, i))
                first = std::min (first, detail::distance (src, micPosition (p, i)));
        for (int i = 0; i < maxMics; ++i)
        {
            const bool on = micOn (p, i);
            set.on[u (i)] = on;
            mountMic (set.mics[u (i)], i);
            if (on)
                computeMic (set.mics[u (i)], i, count, onset, pre, count > 1 && ! p.micAlign ? (detail::distance (src, micPosition (p, i)) - first) / speedOfSound : 0.0);
            else
            {
                set.mics[u (i)].count = 0;
                set.mics[u (i)].tailGain = 0;
            }
        }

        // A cauda já nasce com a cor da sala: menos agudos do que a fonte emite para a frente. Há uma
        // cauda só, com a cor que o microfone 1 recebe.
        const double lowEnd = set.mics[0].lowEnd, highEnd = set.mics[0].highEnd;
        set.tailFeed[0] = static_cast<float> (highEnd);
        set.tailFeed[1] = static_cast<float> (1.0 - highEnd);
        set.tailFeed[2] = static_cast<float> (lowEnd - 1.0);
    }

    // O que um microfone recebe. "late" = quantos segundos depois do microfone mais próximo.
    void computeMic (MicSet& set, int index, int count, double onset, double pre, double late) const
    {
        const auto& p = roomParams;
        const auto src = sourcePosition (p), ear = micPosition (p, index);
        const auto& info = micInfo (set.model);
        const bool disc = set.model == discPair, several = count > 1;
        const double distance = detail::distance (src, ear), direct = distance / speedOfSound;
        const int longest = static_cast<int> (longestPath * fs);

        // Para onde aponta: o par do disco, para a frente da sala; os outros, para a fonte.
        double axisX = 0, axisY = -1;
        if (! disc && distance > 0.05)
        {
            axisX = (src.x - ear.x) / distance;
            axisY = (src.y - ear.y) / distance;
        }
        const double rightX = -axisY, rightY = axisX;
        const double open = std::cos (mic::pairAngle), wide = std::sin (mic::pairAngle);

        // Nenhuma sala é um retângulo perfeito: da segunda batida em diante o caminho varia um pouco,
        // e as reflexões deixam de cair em intervalos iguais.
        const double uneven = 0.0003 * finite (p.diffusion, 0, 100, 70);
        int taps = 0;
        double energy = 0;
        forEachReflection (p, earlyOrder, index, [&] (const Reflection& r)
        {
            // Com um microfone só, o som direto é o sinal seco.
            if (r.order == 0 && ! several)
                return;
            auto& tap = set.taps[u (taps++)];
            tap.group = r.order == 0 ? straight : (r.echo ? distant : (r.order > 1 ? scattered : clean));
            const double odd = std::sin (12.9898 * r.shape + 1.0) * 43758.5453, wobble = r.order > 1 ? uneven * (2.0 * (odd - std::floor (odd)) - 1.0) : 0.0;
            const double path = r.delay * speedOfSound, dx = path > 0 ? (r.x - ear.x) / path : 0.0, dy = path > 0 ? (r.y - ear.y) / path : -1.0;
            const double side = std::clamp (dx * rightX + dy * rightY, -1.0, 1.0), ahead = path > 0.05 ? std::clamp (dx * axisX + dy * axisY, -1.0, 1.0) : 1.0;
            const double base = r.delay * (1.0 + wobble) - direct + late + (r.order == 0 ? 0.0 : pre);
            if (disc)
            {
                const double low = 0.5 * (r.bandGain[0] + r.bandGain[1]), mid = 0.5 * (r.bandGain[2] + r.bandGain[3]), high = 0.5 * (r.bandGain[4] + r.bandGain[5]);
                energy += r.gain * r.gain;
                for (int e = 0; e < 2; ++e)
                {
                    const double toward = e == 0 ? -side : side;                  // 1 = vem deste lado
                    const double lag = 0.00065 * std::max (0.0, -toward);         // o outro lado recebe depois
                    // O disco faz sombra nos agudos e quase nada nos graves.
                    const double h = high * std::sqrt (1.0 + 0.95 * toward) * (1.0 - 0.22 * std::max (0.0, -std::cos (r.azimuth)));
                    const double m = mid * std::sqrt (1.0 + 0.75 * toward), l = low * std::sqrt (1.0 + 0.4 * toward);
                    write (tap, e, std::min (longest, static_cast<int> (std::lround ((base + lag) * fs))), l, m, h);
                }
                return;
            }
            for (int e = 0; e < 2; ++e)
            {
                const double out = e == 0 ? -side : side;
                const double cosine = info.stereo ? open * ahead + wide * out : ahead;
                const double lag = info.stereo ? mic::pairSpacing / speedOfSound * std::max (0.0, -out) : 0.0;
                std::array<double, numBands> g {};
                double sum = 0;
                for (int b = 0; b < numBands; ++b)
                {
                    // No par, cada cápsula já é medida com o som vindo da frente.
                    const double front = info.stereo ? mic::pickup (info, b, open, 100.0, false) : 1.0;
                    g[u (b)] = r.bandGain[u (b)] * mic::pickup (info, b, cosine, path, p.micSound) / front;
                    sum += g[u (b)] / numBands;
                }
                energy += 0.5 * sum * sum;
                write (tap, e, std::min (longest, static_cast<int> (std::lround ((base + lag) * fs))), 0.5 * (g[0] + g[1]), 0.5 * (g[2] + g[3]), 0.5 * (g[4] + g[5]));
            }
        });
        set.count = taps;

        // Cauda, por faixa: a energia que a fonte põe na sala, já sem o que se perdeu até o som direto
        // chegar (Barron) e sem as batidas que já soam uma a uma. Elas caem ao acaso, uma a cada livre
        // caminho médio. Quem escolhe direção recebe menos: a cauda vem de todos os lados.
        const double rate = detail::diffuseEnergyRate (p, index), x = direct / onset;
        double start[3] {}, total = 0;
        for (int b = 0; b < numBands; ++b)
        {
            const double front = info.stereo && ! disc ? mic::pickup (info, b, open, 100.0, false) : 1.0;
            const double t = detail::rt60 (p, b) / 13.8155, heard = disc ? 1.0 : mic::diffuse (info, b) / (front * front);
            double rest = rate * heard * t * std::exp (-(p.openAir ? onset : direct) / t);
            if (! p.openAir)
            {
                const double again = 1.0 / (1.0 + onset / t);
                double fewer = std::exp (-x), share = 1.0;
                for (int k = 0; k <= earlyOrder; ++k)
                {
                    share -= fewer * (1.0 - std::pow (again, earlyOrder + 1 - k));
                    fewer *= x / (k + 1);
                }
                rest *= detail::emittedPower (p.source, b) * std::max (share, 1.0e-6);
            }
            start[b / 2] += 0.5 * rest * (std::exp (std::min (tail.wantedMean() / t, 1.0)) - 1.0); // o que entra nas linhas para soar "rest"
            if (b / 2 == 1)
                total += 0.5 * rest;
        }
        energy += total;
        set.lowEnd = std::sqrt (start[0] / std::max (start[1], 1.0e-12));
        set.highEnd = std::sqrt (start[2] / std::max (start[1], 1.0e-12));

        // Fontes distantes e salas vivas somam muito mais energia que o som direto. Comprime essa
        // diferença para o Mix servir a qualquer sala, sem mexer no equilíbrio reflexões/cauda.
        const double norm = std::min (2.5, std::pow (std::max (energy, 1.0e-6), -0.4)) / std::sqrt (static_cast<double> (count));
        for (auto& tap : set.taps) // inclui as que sobram, para nada antigo ficar guardado
            for (auto& earGains : tap.gain)
                for (float& g : earGains)
                    g = static_cast<float> (g * norm);
        // Os dois canais da cauda não se parecem: juntos num só, perdem metade da energia.
        set.tailGain = static_cast<float> (norm * std::sqrt (start[1]) * (info.stereo ? 1.0 : std::sqrt (2.0)));
        set.tailWait = std::min (static_cast<int> (0.24 * fs), static_cast<int> (std::lround (late * fs)));
    }

    // O que não depende da sala: modelo, nível e pan. Vale também para quem está desligado, que
    // aparece e some já no seu lugar.
    void mountMic (MicSet& set, int index) const
    {
        const auto& p = roomParams;
        const auto& info = micInfo (set.model = micModelOf (p, index));
        set.merge = info.stereo ? 0.0f : 1.0f;
        set.bassAgree = set.model == discPair ? 1.0f : (info.stereo ? 0.45f : 0.0f);
        const float gain = level (index == 0 ? p.micLevel : p.more[u (index - 1)].level);
        const double pan = finite (index == 0 ? p.micPan : p.more[u (index - 1)].pan, -100, 100, 0) / 100.0;
        const double angle = 0.25 * dsp::kPi * (1.0 + pan);
        // Par: balanço. Uma cápsula: pan de potência constante.
        const double sides[2] = { info.stereo ? std::min (1.0, 1.0 - pan) : std::sqrt (2.0) * std::cos (angle), info.stereo ? std::min (1.0, 1.0 + pan) : std::sqrt (2.0) * std::sin (angle) };
        for (int e = 0; e < 2; ++e)
            set.side[e] = pan == 0.0 ? gain : static_cast<float> (gain * sides[e]);
    }

    static void write (Tap& tap, int e, int delay, double low, double mid, double high)
    {
        tap.delay[e] = delay;
        tap.gain[e][0] = static_cast<float> (high);
        tap.gain[e][1] = static_cast<float> (mid - high);
        tap.gain[e][2] = static_cast<float> (low - mid);
    }

    // O timbre de cada microfone para o conjunto "index"; o do 1 vale também para o som direto e o delay.
    void chooseTones (int index, bool follow)
    {
        const auto& set = rooms[u (index)];
        for (int i = 0; i < maxMics; ++i)
            paths[u (i)].tone.choose (index, micModelOf (roomParams, i), fs, follow);
        dryTone.choose (index, set.mics[0].model, fs, follow);
        echoTone.choose (index, set.mics[0].model, fs, follow);
    }

    // A cada 32 amostras contadas desde o reset, para o resultado não depender do bloco.
    void tick()
    {
        if (fresh)
        {
            for (auto* g : { &earlyLevel, &lateLevel, &tailInput, &spread, &rough, &echoIn, &echoLevel, &echoToRoom, &feedback, &pingPong, &width, &dry, &wet, &tint, &lowCut, &highCut, &tone })
                g->snap();
            tail.setRoom (roomParams);
            computeRoom (rooms[0]);
            chooseTones (0, false);
            current = 0;
            roomFading = roomDirty = echoFading = false;
            echoDelay = nextEcho = wantedEcho;
            updateFilters (true, true);
            fresh = false;
        }

        if (roomFading && roomPosition >= roomFade)
        {
            current = 1 - current;
            roomFading = false;
        }
        if (roomDirty && ! roomFading)
        {
            tail.setRoom (roomParams);
            computeRoom (rooms[u (1 - current)]);
            chooseTones (1 - current, true);
            roomFading = true;
            roomDirty = false;
            roomPosition = 0;
        }
        if (echoFading && echoPosition >= echoFade)
        {
            echoDelay = nextEcho;
            echoFading = false;
        }
        if (! echoFading && wantedEcho != echoDelay)
        {
            nextEcho = wantedEcho;
            echoFading = true;
            echoPosition = 0;
        }

        const bool cuts = lowCut.moving() || highCut.moving(), echoMoves = tone.moving();
        if (cuts || echoMoves)
        {
            lowCut.next();
            highCut.next();
            tone.next();
            updateFilters (cuts, echoMoves);
        }
        tail.tick();
        publish();
    }

    void updateFilters (bool cuts, bool echoMoves)
    {
        for (std::size_t c = 0; c < 2; ++c)
        {
            if (cuts)
            {
                wetHp[c].set (fs, std::exp2 (static_cast<double> (lowCut.current())));
                wetLp[c].set (fs, std::exp2 (static_cast<double> (highCut.current())));
            }
            if (echoMoves)
                echoLp[c].set (fs, std::exp2 (static_cast<double> (tone.current())));
        }
    }

    // Reto até 1,5 (+3,5 dBFS); acima disso segura, para 95% de feedback não disparar.
    static float limit (float x)
    {
        const float a = std::fabs (x);
        return a <= 1.5f ? x : std::copysign (1.5f + std::tanh (a - 1.5f), x);
    }

    void processEcho (const float* inL, const float* inR, float (*echo)[chunkSize], int m)
    {
        const bool active = params.delayOn || echoIn.current() > 0.0f || echoLevel.current() > 0.0f;
        if (! active && echoSilence >= echoLines[0].length())
        {
            for (int c = 0; c < 2; ++c)
                std::fill (echo[c], echo[c] + m, 0.0f);
            return; // desligado e já vazio: não gasta CPU
        }
        echoSilence = active ? 0 : echoSilence + m;

        for (std::size_t c = 0; c < 2; ++c)
        {
            const float* a = echoLines[c].at (position - echoDelay);
            const float* b = echoLines[c].at (position - nextEcho);
            for (int s = 0; s < m; ++s)
            {
                float v = a[s];
                if (echoFading)
                    v += (b[s] - v) * (static_cast<float> (echoPosition + s + 1) / static_cast<float> (echoFade));
                echo[c][s] = static_cast<float> (echoHp[c].high (echoLp[c].low (static_cast<double> (v) + 1.0e-24))) + 1.0e-24f;
            }
        }
        if (echoFading)
            echoPosition += m;

        float toLine[2][chunkSize];
        for (int s = 0; s < m; ++s)
        {
            // Ping-pong: entra tudo pela esquerda e cada repetição troca de lado.
            const float pp = pingPong.next(), fb = feedback.next(), gate = echoIn.next(), l = echo[0][s], r = echo[1][s];
            toLine[0][s] = limit (gate * (inL[s] + pp * 0.5f * (inR[s] - inL[s])) + fb * (l + pp * (r - l)));
            toLine[1][s] = limit (gate * (1.0f - pp) * inR[s] + fb * (r + pp * (l - r)));
            const float g = echoLevel.next();
            echo[0][s] *= g;
            echo[1][s] *= g;
        }
        echoLines[0].write (position, toLine[0], m);
        echoLines[1].write (position, toLine[1], m);
    }

    void addTaps (const MicSet& set, float from, float slope, Groups& groups, int m) const
    {
        for (int k = 0; k < set.count; ++k)
            for (std::size_t e = 0; e < 2; ++e)
            {
                const auto& tap = set.taps[u (k)];
                const auto start = position - tap.delay[e];
                const float *full = roomLines[e][0].at (start), *mid = roomLines[e][1].at (start), *low = roomLines[e][2].at (start);
                const float g0 = tap.gain[e][0], g1 = tap.gain[e][1], g2 = tap.gain[e][2];
                float* out = groups[tap.group][e];
                if (slope == 0.0f)
                    for (int s = 0; s < m; ++s)
                        out[s] += g0 * full[s] + g1 * mid[s] + g2 * low[s];
                else
                    for (int s = 0; s < m; ++s)
                        out[s] += (from + slope * static_cast<float> (s)) * (g0 * full[s] + g1 * mid[s] + g2 * low[s]);
            }
    }

    void processChunk (float* left, float* right, int m)
    {
        float in[2][chunkSize] {}, echo[2][chunkSize], late[2][chunkSize];
        for (int s = 0; s < m; ++s)
        {
            in[0][s] = std::isfinite (left[s]) ? left[s] : 0.0f;
            in[1][s] = std::isfinite (right[s]) ? right[s] : 0.0f;
        }
        processEcho (in[0], in[1], echo, m);

        // Entrada da sala. A fonte é um ponto: cada ouvido leva 3/4 do seu canal e 1/4 do outro,
        // o que mantém um pouco do estéreo original. Já vai separada em três faixas.
        float room[2][3][chunkSize];
        for (int s = 0; s < m; ++s)
        {
            const float send = echoToRoom.next();
            const float l = in[0][s] + send * echo[0][s], r = in[1][s] + send * echo[1][s];
            const float feed[2] = { 0.75f * l + 0.25f * r, 0.25f * l + 0.75f * r };
            for (std::size_t e = 0; e < 2; ++e)
            {
                highState[e] += splitHigh * (feed[e] - highState[e]) + 1.0e-24f;
                lowState[e] += splitLow * (highState[e] - lowState[e]) + 1.0e-24f;
                room[e][0][s] = feed[e];
                room[e][1][s] = highState[e];
                room[e][2][s] = lowState[e];
            }
        }
        for (std::size_t e = 0; e < 2; ++e)
            for (std::size_t b = 0; b < 3; ++b)
                roomLines[e][b].write (position, room[e][b], m);

        // Envio para a cauda, com passagem cruzada se a sala mudou.
        const RoomSet &now = rooms[u (current)], &next = rooms[u (1 - current)];
        const float slope = roomFading ? 1.0f / static_cast<float> (roomFade) : 0.0f;
        const float start = roomFading ? static_cast<float> (roomPosition + 1) * slope : 0.0f;

        float send[2][chunkSize] {}, amount[chunkSize], mixed[chunkSize], keep[chunkSize];
        const auto feed = [&] (const RoomSet& set, float from, float step) {
            for (std::size_t e = 0; e < 2; ++e)
            {
                const auto from0 = position - set.tailDelay;
                const float *full = roomLines[e][0].at (from0), *mid = roomLines[e][1].at (from0), *low = roomLines[e][2].at (from0);
                for (int s = 0; s < m; ++s)
                    send[e][s] += (from + step * static_cast<float> (s)) * (set.tailFeed[0] * full[s] + set.tailFeed[1] * mid[s] + set.tailFeed[2] * low[s]);
            }
        };
        feed (now, 1.0f - start, -slope);
        if (roomFading)
            feed (next, start, slope);
        for (int s = 0; s < m; ++s)
        {
            const float gate = tailInput.next();
            amount[s] = spread.next();
            mixed[s] = rough.next();
            // Misturar o som limpo com o espalhado perde energia; isto a devolve.
            const float clear = 1.0f - mixed[s], square = amount[s] * amount[s];
            keep[s] = 1.0f / std::sqrt (clear * clear + mixed[s] * mixed[s] + 2.0f * mixed[s] * clear * square * square);
            for (std::size_t e = 0; e < 2; ++e)
                send[e][s] = diffuser[e].process (gate * send[e][s], amount[s]);
        }
        // Congelando: nada mais entra, nem o que restou nos difusores.
        if (tailInput.current() == 0.0f)
            for (auto& c : send)
                std::fill (c, c + m, 0.0f);
        int pairs = 1;
        for (int i = 1; i < maxMics; ++i)
            if (now.on[u (i)] || (roomFading && next.on[u (i)]) || paths[u (i)].lingering > 0) // quem está se calando ainda lê a sua cauda
                pairs = i + 1;
        float tails[maxMics][2][chunkSize];
        tail.process (position, send[0], send[1], tails, pairs, m);

        float early[2][chunkSize] {}, direct[2][chunkSize] {}, ge[chunkSize], back[chunkSize], colour[chunkSize];
        for (auto& c : late)
            std::fill (c, c + m, 0.0f);
        const bool tinted = params.micSound || tint.current() > 0.0f;
        for (int s = 0; s < m; ++s)
        {
            ge[s] = earlyLevel.next();
            back[s] = lateLevel.next();
            colour[s] = tint.next();
        }
        if (! tinted && toneRunning)
        {
            dryTone.reset();
            echoTone.reset();
            for (auto& path : paths)
                path.tone.reset();
        }
        toneRunning = tinted;

        for (int i = 0; i < maxMics; ++i)
        {
            auto& path = paths[u (i)];
            const bool on = now.on[u (i)] || (roomFading && next.on[u (i)]);
            const int rest = static_cast<int> (0.08 * fs), silentIn = on ? rest : path.lingering;
            path.lingering = on ? rest : std::max (0, silentIn - m);
            if (silentIn <= 0)
            {
                if (path.active)
                    path.reset();
                path.active = false;
                path.arriving = 0;
                continue;
            }
            path.active = true;
            const auto &a = now.mics[u (i)], &b = next.mics[u (i)];
            Groups returned {};
            addTaps (a, 1.0f - start, -slope, returned, m);
            if (roomFading)
                addTaps (b, start, slope, returned, m);
            for (std::size_t e = 0; e < 2; ++e)
                for (int s = 0; s < m; ++s)
                {
                    float &near = returned[scattered][e][s], &far = returned[distant][e][s];
                    near = keep[s] * (near + mixed[s] * (path.scatter[e].process (near, amount[s]) - near));
                    far = keep[s] * (far + mixed[s] * (path.hillside[e].process (far, amount[s]) - far));
                }

            // Dois microfones próximos quase concordam nos graves, mesmo numa cauda difusa.
            auto& ring = tails[i];
            for (int s = 0; s < m; ++s)
            {
                const float f = roomFading ? start + slope * static_cast<float> (s) : 0.0f, agree = a.bassAgree + f * ((roomFading ? b : a).bassAgree - a.bassAgree);
                const float side = 0.5f * (ring[0][s] - ring[1][s]), middle = 0.5f * (ring[0][s] + ring[1][s]);
                path.sideBass += bassSplit * (side - path.sideBass) + 1.0e-24f;
                path.midBass += bassSplit * (middle - path.midBass) + 1.0e-24f;
                // O que sai da diferença volta na soma: a energia fica.
                const float more = (std::sqrt (2.0f - (1.0f - agree) * (1.0f - agree)) - 1.0f) * path.midBass, less = agree * path.sideBass;
                ring[0][s] += more - less;
                ring[1][s] += more + less;
            }
            if (path.arriving < 1.0f)
                for (int s = 0; s < m; ++s)
                {
                    path.arriving = std::min (1.0f, path.arriving + static_cast<float> (1.0 / (0.03 * fs)));
                    const float gain = path.arriving * path.arriving * (3.0f - 2.0f * path.arriving);
                    ring[0][s] *= gain;
                    ring[1][s] *= gain;
                }
            for (std::size_t e = 0; e < 2; ++e)
                path.tailLine[e].write (position, ring[e], m);
            const float* waited[2][2];
            for (std::size_t e = 0; e < 2; ++e)
            {
                waited[0][e] = path.tailLine[e].at (position - a.tailWait);
                waited[1][e] = path.tailLine[e].at (position - (roomFading ? b.tailWait : a.tailWait));
            }

            const auto &from = a, &to = roomFading ? b : a;
            const bool single = from.merge == 1.0f && to.merge == 1.0f;
            for (int s = 0; s < m; ++s)
            {
                const float f = roomFading ? start + slope * static_cast<float> (s) : 0.0f, merge = from.merge + f * (to.merge - from.merge);
                float parts[3][2]; // direto, reflexões, cauda
                for (std::size_t c = 0; c < 2; ++c)
                {
                    parts[0][c] = returned[straight][c][s];
                    parts[1][c] = ge[s] * (returned[clean][c][s] + returned[scattered][c][s]);
                    const float sound = roomFading ? (1.0f - f) * a.tailGain * waited[0][c][s] + f * b.tailGain * waited[1][c][s] : a.tailGain * waited[0][c][s];
                    parts[2][c] = back[s] * sound + back[s] * returned[distant][c][s];
                }
                if (! on)
                {
                    const float gain = static_cast<float> (std::max (0, silentIn - s)) / static_cast<float> (rest);
                    for (auto& part : parts)
                    {
                        part[0] *= gain;
                        part[1] *= gain;
                    }
                }
                if (merge > 0.0f)
                    for (auto& part : parts)
                    {
                        const float both = 0.5f * (part[0] + part[1]);
                        part[0] += merge * (both - part[0]);
                        part[1] += merge * (both - part[1]);
                    }
                float shift[2] {}; // o que o timbre muda
                if (tinted)
                    for (std::size_t c = 0; c < 2; ++c)
                    {
                        if (single && c == 1)
                        {
                            shift[1] = shift[0];
                            continue;
                        }
                        const float sum = parts[0][c] + parts[1][c] + parts[2][c];
                        shift[c] = colour[s] * (path.tone.process (current, c, sum, roomFading, f) - sum);
                    }
                for (std::size_t c = 0; c < 2; ++c)
                {
                    const float side = from.side[c] + f * (to.side[c] - from.side[c]);
                    direct[c][s] += side * (parts[0][c] + shift[c]);
                    early[c][s] += side * parts[1][c];
                    late[c][s] += side * parts[2][c];
                }
            }
            if (tinted && single)
                path.tone.copyLeftToRight();
        }

        for (int s = 0; s < m; ++s)
        {
            const float f = start + slope * static_cast<float> (s);
            float out[2], plain[2];
            for (std::size_t c = 0; c < 2; ++c)
            {
                plain[c] = in[c][s];
                float repeats = echo[c][s];
                if (tinted)
                {
                    plain[c] += colour[s] * (dryTone.process (current, c, in[c][s], roomFading, f) - in[c][s]);
                    repeats += colour[s] * (echoTone.process (current, c, echo[c][s], roomFading, f) - echo[c][s]);
                }
                out[c] = static_cast<float> (wetLp[c].low (wetHp[c].high (static_cast<double> (direct[c][s] + early[c][s] + late[c][s] + repeats) + 1.0e-24))) + 1.0e-24f;
            }
            const float mid = 0.5f * (out[0] + out[1]), sideways = 0.5f * (out[0] - out[1]) * width.next();
            const float gd = dry.next(), gw = wet.next();
            left[s] = gd * plain[0] + gw * (mid + sideways);
            right[s] = gd * plain[1] + gw * (mid - sideways);

            for (std::size_t c = 0; c < 2; ++c)
            {
                sums[0] += square (in[c][s]);
                sums[1] += square (early[c][s]);
                sums[2] += square (late[c][s]);
                sums[3] += square (echo[c][s]);
            }
            detectOnset (std::max (std::fabs (in[0][s]), std::fabs (in[1][s])));
        }

        if (roomFading)
            roomPosition += m;
        position += m;
    }

    // Ataque: o pico rápido salta acima da média recente. O nível é o maior pico dos 8 ms seguintes.
    void detectOnset (float peak)
    {
        fast = std::max (peak, fast * fastRelease);
        if (pendingOnset > 0)
        {
            onsetPeak = std::max (onsetPeak, fast);
            if (--pendingOnset == 0)
            {
                levels.onsetLevel.store (onsetPeak, std::memory_order_relaxed);
                levels.onsets.fetch_add (1, std::memory_order_release);
            }
        }
        else if (cooldown > 0)
            --cooldown;
        else if (fast > 1.8f * slow + 0.004f)
        {
            onsetPeak = fast;
            pendingOnset = static_cast<int> (0.008 * fs);
            cooldown = static_cast<int> (0.08 * fs);
        }
        slow += slowCoeff * (fast - slow) + 1.0e-24f;
    }

    void publish()
    {
        std::atomic<float>* targets[] = { &levels.input, &levels.early, &levels.late, &levels.delay };
        for (std::size_t i = 0; i < 4; ++i)
        {
            meters[i] += meterCoeff * (sums[i] / (2.0 * chunkSize) - meters[i]);
            if (! (meters[i] > 1.0e-14))
                meters[i] = 0;
            sums[i] = 0;
            targets[i]->store (static_cast<float> (std::sqrt (meters[i])), std::memory_order_relaxed);
        }
    }

    using FilterPair = std::array<SweepFilter, 2>;

    Params params, roomParams;
    double fs = 48000;
    std::int64_t position = 0;
    int tickPhase = 0;
    bool fresh = true, roomDirty = true;

    std::array<std::array<ChunkLine, 3>, 2> roomLines; // [ouvido][faixa]
    std::array<float, 2> lowState {}, highState {};
    float splitLow = 0, splitHigh = 0;

    std::array<RoomSet, 2> rooms;
    int current = 0, roomPosition = 0, roomFade = chunkSize;
    bool roomFading = false;

    std::array<Diffuser, 2> diffuser;
    std::array<MicPath, maxMics> paths;
    Tone dryTone, echoTone;
    bool toneRunning = false;
    float bassSplit = 0;
    TailNetwork tail;

    std::array<ChunkLine, 2> echoLines;
    int echoDelay = 1000, nextEcho = 1000, wantedEcho = 1000, echoPosition = 0, echoFade = chunkSize, echoSilence = 0;
    bool echoFading = false;

    FilterPair wetHp, wetLp, echoHp, echoLp;
    Glide earlyLevel, lateLevel, tailInput, spread, rough, echoIn, echoLevel, echoToRoom, feedback, pingPong, width, dry, wet, tint;
    Glide lowCut, highCut, tone;

    Telemetry levels;
    std::array<double, 4> meters {};
    std::array<double, 4> sums {};
    double meterCoeff = 0;
    float fast = 0, slow = 0, fastRelease = 0, slowCoeff = 0, onsetPeak = 0;
    int cooldown = 0, pendingOnset = 0;
};
} // namespace sala
