#pragma once
#include "RoomDsp.h"
#include <atomic>

// Sala: reflexões iniciais pelas fontes-imagem, cauda por rede de atrasos e delay estéreo.
//
//   entrada ─┬───────────────────────────────────────────────► seco (é o som direto)
//            ├─► delay ──► nível ──────────────┐
//            │      └──► delayToRoom ─┐        ├─► cortes ► largura ► mix ► saída
//            └────────────────────────┴► sala ─┘
//   sala: linha ─┬─► 62 reflexões (até 3 batidas) ► early
//                └─► difusores ► cauda ► late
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
                band.prepare (static_cast<int> (1.05 * fs));
        for (auto& l : echoLines)
            l.prepare (static_cast<int> (maxDelaySeconds * fs));
        tail.prepare (fs);
        diffuser[0].prepare (fs, false);
        diffuser[1].prepare (fs, true);

        splitLow = static_cast<float> (1.0 - std::exp (-2 * dsp::kPi * 350.0 / fs));
        splitHigh = static_cast<float> (1.0 - std::exp (-2 * dsp::kPi * 1400.0 / fs));
        for (auto* g : { &earlyLevel, &lateLevel, &tailInput, &spread, &echoIn, &echoLevel, &echoToRoom, &feedback, &pingPong, &width, &dry, &wet })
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
    static constexpr int earlyOrder = 3, numTaps = reflectionCount (earlyOrder) - 1;
    static constexpr std::size_t u (int i) { return static_cast<std::size_t> (i); }

    struct Tap
    {
        int delay[2] {};      // esquerda, direita
        float gain[2][3] {};  // por ouvido: tudo, passa-baixas de 1,4 kHz, passa-baixas de 350 Hz
    };

    struct RoomSet
    {
        std::array<Tap, static_cast<std::size_t> (numTaps)> taps {};
        int tailDelay = 0;
        float tailGain = 0;
    };

    static float level (float db, float muteAt = -36.0f) { return db <= muteAt + 0.01f ? 0.0f : static_cast<float> (dsp::dbToGain (std::min (db, 24.0f))); }

    static double square (float x) { return static_cast<double> (x) * static_cast<double> (x); }

    static double finite (double x, double low, double high, double fallback) { return std::isfinite (x) ? std::clamp (x, low, high) : fallback; }

    static bool sameRoom (const Params& a, const Params& b)
    {
        return a.width == b.width && a.length == b.length && a.height == b.height && a.walls == b.walls && a.floor == b.floor
            && a.ceiling == b.ceiling && a.sourceX == b.sourceX && a.sourceY == b.sourceY && a.listenerX == b.listenerX
            && a.listenerY == b.listenerY && a.decay == b.decay && a.damping == b.damping && a.preDelay == b.preDelay;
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
        wantedEcho = echoSamples();
    }

    // Reflexões, atraso e nível da cauda para a geometria atual. Não aloca.
    void computeRoom (RoomSet& set) const
    {
        const auto& p = roomParams;
        const double pre = finite (p.preDelay, 0, 200, 0) / 1000.0;
        const auto src = sourcePosition (p), ear = listenerPosition (p);
        const double direct = detail::distance (src, ear) / speedOfSound;
        const int longest = static_cast<int> (1.05 * fs);

        int count = 0;
        double energy = 0;
        forEachReflection (p, earlyOrder, [&] (const Reflection& r)
        {
            if (r.order == 0)
                return;
            auto& tap = set.taps[u (count++)];
            const double side = r.delay > 0 ? std::clamp ((r.x - ear.x) / (r.delay * speedOfSound), -1.0, 1.0) : 0.0;
            const double low = 0.5 * (r.bandGain[0] + r.bandGain[1]), mid = 0.5 * (r.bandGain[2] + r.bandGain[3]), high = 0.5 * (r.bandGain[4] + r.bandGain[5]);
            energy += r.gain * r.gain;
            for (int e = 0; e < 2; ++e)
            {
                const double toward = e == 0 ? -side : side;                  // 1 = vem deste lado
                const double lag = 0.00065 * std::max (0.0, -toward);         // o ouvido oposto recebe depois
                const double g = std::sqrt (1.0 + 0.9 * toward);
                tap.delay[e] = std::min (longest, static_cast<int> (std::lround ((r.delay - direct + pre + lag) * fs)));
                tap.gain[e][0] = static_cast<float> (g * high);
                tap.gain[e][1] = static_cast<float> (g * (mid - high));
                tap.gain[e][2] = static_cast<float> (g * (low - mid));
            }
        });

        // A cauda entra quando as reflexões começam a se amontoar: um livre caminho médio
        // depois do som direto, mais o tempo da linha mais curta.
        const double onset = detail::dimensions (p).meanFreePath() / speedOfSound;
        set.tailDelay = std::min (longest, static_cast<int> (std::lround ((onset + pre) * fs)));

        const double rt = 0.5 * (detail::rt60 (p, 2) + detail::rt60 (p, 3)), rate = detail::diffuseEnergyRate (p);
        const double loss = std::exp (-13.8155 * onset / rt);
        energy += rate * loss * rt / 13.8155;

        // Fontes distantes e salas vivas somam muito mais energia que o som direto. Comprime essa
        // diferença para o Mix servir a qualquer sala, sem mexer no equilíbrio reflexões/cauda.
        const double norm = std::min (2.5, std::pow (std::max (energy, 1.0e-6), -0.4));
        for (auto& tap : set.taps)
            for (auto& earGains : tap.gain)
                for (float& g : earGains)
                    g = static_cast<float> (g * norm);
        set.tailGain = static_cast<float> (norm * std::sqrt (rate * loss * tail.wantedMean()));
    }

    // A cada 32 amostras contadas desde o reset, para o resultado não depender do bloco.
    void tick()
    {
        if (fresh)
        {
            for (auto* g : { &earlyLevel, &lateLevel, &tailInput, &spread, &echoIn, &echoLevel, &echoToRoom, &feedback, &pingPong, &width, &dry, &wet, &lowCut, &highCut, &tone })
                g->snap();
            tail.setRoom (roomParams);
            computeRoom (rooms[0]);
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

        const bool cuts = lowCut.moving() || highCut.moving(), echoTone = tone.moving();
        if (cuts || echoTone)
        {
            lowCut.next();
            highCut.next();
            tone.next();
            updateFilters (cuts, echoTone);
        }
        tail.tick();
        publish();
    }

    void updateFilters (bool cuts, bool echoTone)
    {
        for (std::size_t c = 0; c < 2; ++c)
        {
            if (cuts)
            {
                wetHp[c].set (fs, std::exp2 (static_cast<double> (lowCut.current())));
                wetLp[c].set (fs, std::exp2 (static_cast<double> (highCut.current())));
            }
            if (echoTone)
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

    void addTaps (const RoomSet& set, float from, float slope, float (*early)[chunkSize], int m) const
    {
        for (const auto& tap : set.taps)
            for (std::size_t e = 0; e < 2; ++e)
            {
                const auto start = position - tap.delay[e];
                const float *full = roomLines[e][0].at (start), *mid = roomLines[e][1].at (start), *low = roomLines[e][2].at (start);
                const float g0 = tap.gain[e][0], g1 = tap.gain[e][1], g2 = tap.gain[e][2];
                float* out = early[e];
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
        float in[2][chunkSize] {}, echo[2][chunkSize], early[2][chunkSize] {}, late[2][chunkSize];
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

        // Reflexões iniciais e envio para a cauda, com passagem cruzada se a sala mudou.
        const RoomSet &now = rooms[u (current)], &next = rooms[u (1 - current)];
        const float slope = roomFading ? 1.0f / static_cast<float> (roomFade) : 0.0f;
        const float start = roomFading ? static_cast<float> (roomPosition + 1) * slope : 0.0f;
        addTaps (now, 1.0f - start, -slope, early, m);
        if (roomFading)
            addTaps (next, start, slope, early, m);

        float send[2][chunkSize];
        const float *a0 = roomLines[0][0].at (position - now.tailDelay), *a1 = roomLines[1][0].at (position - now.tailDelay);
        const float *b0 = roomLines[0][0].at (position - next.tailDelay), *b1 = roomLines[1][0].at (position - next.tailDelay);
        for (int s = 0; s < m; ++s)
        {
            float l = a0[s], r = a1[s];
            if (roomFading)
            {
                const float f = start + slope * static_cast<float> (s);
                l += f * (b0[s] - l);
                r += f * (b1[s] - r);
            }
            const float gate = tailInput.next(), amount = spread.next();
            send[0][s] = diffuser[0].process (gate * l, amount);
            send[1][s] = diffuser[1].process (gate * r, amount);
        }
        // Congelando: nada mais entra, nem o que restou nos difusores.
        if (tailInput.current() == 0.0f)
            for (auto& c : send)
                std::fill (c, c + m, 0.0f);
        tail.process (position, send[0], send[1], late[0], late[1], m);

        for (int s = 0; s < m; ++s)
        {
            const float ge = earlyLevel.next(), f = start + slope * static_cast<float> (s);
            const float gl = lateLevel.next() * (roomFading ? now.tailGain + f * (next.tailGain - now.tailGain) : now.tailGain);
            float out[2];
            for (std::size_t c = 0; c < 2; ++c)
            {
                early[c][s] *= ge;
                late[c][s] *= gl;
                out[c] = static_cast<float> (wetLp[c].low (wetHp[c].high (static_cast<double> (early[c][s] + late[c][s] + echo[c][s]) + 1.0e-24))) + 1.0e-24f;
            }
            const float mid = 0.5f * (out[0] + out[1]), sideways = 0.5f * (out[0] - out[1]) * width.next();
            const float gd = dry.next(), gw = wet.next();
            left[s] = gd * in[0][s] + gw * (mid + sideways);
            right[s] = gd * in[1][s] + gw * (mid - sideways);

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
    TailNetwork tail;

    std::array<ChunkLine, 2> echoLines;
    int echoDelay = 1000, nextEcho = 1000, wantedEcho = 1000, echoPosition = 0, echoFade = chunkSize, echoSilence = 0;
    bool echoFading = false;

    FilterPair wetHp, wetLp, echoHp, echoLp;
    Glide earlyLevel, lateLevel, tailInput, spread, echoIn, echoLevel, echoToRoom, feedback, pingPong, width, dry, wet;
    Glide lowCut, highCut, tone;

    Telemetry levels;
    std::array<double, 4> meters {};
    std::array<double, 4> sums {};
    double meterCoeff = 0;
    float fast = 0, slow = 0, fastRelease = 0, slowCoeff = 0, onsetPeak = 0;
    int cooldown = 0, pendingOnset = 0;
};
} // namespace sala
