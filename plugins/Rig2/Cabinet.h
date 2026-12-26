#pragma once

// Caixa do Rig 2: alto-falantes, madeira e um microfone na frente deles.
//
//   entrada ► cone (cede nos graves fortes) ► caixa e quebras do cone ► microfone
//                                                                       ├ cone microfonado
//                                                                       ├ os outros cones, mais tarde
//                                                                       ├ chão
//                                                                       └ costas (caixa aberta), invertido
//
// Posição: do centro do cone (brilhante) à borda (escura). Distância: de perto, graves da
// proximidade; de longe, os outros cones e o chão chegam depois e formam um "pente".
// O timbre e a direção dos microfones são os da Sala. Processa um canal; sem latência.

#include <array>

#include "../../common/dsp/DelayLine.h"
#include "../Sala/Microphones.h"
#include "AmpHead.h"

namespace rig2
{

enum CabModel { classic4x12 = 0, modern4x12, open2x12, tweed1x12, bright4x10, numCabs };
enum CloseMic { dynamicClose = 0, ribbonClose, condenserClose, tubeClose, numCloseMics };

struct CabSettings
{
    int model = classic4x12;
    int mic = dynamicClose;
    float position = 0.3f;  // 0 = centro do cone, 1 = borda
    float distance = 4.0f;  // cm, 1..100
    bool operator== (const CabSettings& o) const { return model == o.model && mic == o.mic && position == o.position && distance == o.distance; }
};

class Cabinet
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare (static_cast<std::size_t> (0.012 * fs) + 8);
        for (auto& t : taps)
        {
            t.delay.prepare (fs / tickSize, 0.05);
            t.gain.prepare (fs, 0.03);
        }
        trim.prepare (fs, 0.03);
        coneLow.set (fs, 130.0);
        glide = 1.0 - std::exp (-tickSize / (0.03 * fs));
        select ({});
    }

    // Troca de caixa ou de microfone: monta tudo do zero. Quem chama faz a passagem sem estalo.
    void select (const CabSettings& s)
    {
        wanted = s;
        const auto& m = spec (s.model);
        low.highPass (fs, m.lowHz, m.lowQ);
        box.peak (fs, m.boxHz, m.boxQ, m.boxDb);
        for (std::size_t i = 0; i < breakup.size(); ++i)
            breakup[i].peak (fs, m.breakup[i].hz, m.breakup[i].q, m.breakup[i].db);
        tone.set (micSpec (s.mic), fs);
        livePosition = s.position;
        liveDistance = s.distance;
        update();
        reset();
    }

    void reset()
    {
        for (auto* f : { &low, &box, &top1, &top2, &axis, &cap, &proximity })
            f->reset();
        for (auto& f : breakup)
            f.reset();
        tone.reset();
        coneLow.reset();
        line.reset();
        for (auto& t : taps)
        {
            t.dark.reset();
            t.delay.snap();
            t.gain.snap();
            t.samples = t.delay.current();
            t.step = 0.0;
        }
        trim.snap();
        phase = 0;
    }

    // Só posição e distância; o resto passa por select().
    void setSettings (const CabSettings& s) { wanted = s; }
    const CabSettings& settings() const { return wanted; }

    double process (double x)
    {
        if (phase == 0)
            tick();
        phase = (phase + 1) % tickSize;

        // O cone tem curso limitado: graves fortes comprimem antes dos médios.
        const double bass = coneLow.low (x);
        x += softClip (0.55 * bass) / 0.55 - bass;

        x = box.process (low.process (x));
        for (auto& f : breakup)
            x = f.process (x);
        x = top2.process (top1.process (x));
        line.push (static_cast<float> (x));

        double y = cap.process (axis.process (x));
        for (auto& t : taps)
        {
            t.samples += t.step;
            y += t.gain.next() * t.dark.low (line.read (t.samples));
        }
        return trim.next() * tone.process (proximity.process (y));
    }

    static const sala::MicInfo& micSpec (int mic)
    {
        static constexpr int models[numCloseMics] = { sala::dynamicMic, sala::ribbonMic, sala::condenserMic, sala::tubeMic };
        return sala::micInfo (models[std::clamp (mic, 0, static_cast<int> (numCloseMics) - 1)]);
    }

private:
    static constexpr int tickSize = 64;

    struct Peak { double hz, q, db; };
    struct Spec
    {
        double lowHz, lowQ, boxHz, boxQ, boxDb;
        std::array<Peak, 6> breakup;   // onde o cone deixa de andar inteiro
        double topHz, topQ;            // o alto-falante de guitarra quase não passa de 5 kHz
        double neighbour;              // metros até os outros cones (0 = não há)
        int others;
        double openBack;               // 0 = fechada
        double trimDb;
    };

    static const Spec& spec (int model)
    {
        static const std::array<Spec, numCabs> list { {
            // 4x12 clássica: médios para a frente, um pouco áspera
            { 78, 0.95, 112, 1.5, 4.5, { { { 240, 1.6, -1.5 }, { 430, 1.1, -4.0 }, { 1350, 1.8, 2.0 }, { 2350, 2.4, 3.0 }, { 3150, 4.0, -3.0 }, { 3900, 3.5, 2.5 } } }, 5000, 0.95, 0.35, 3, 0.0, 0.0 },
            // 4x12 moderna: graves mais fundos, médios recuados, topo liso
            { 66, 1.05, 92, 1.6, 5.5, { { { 210, 1.4, 1.0 }, { 520, 0.9, -5.0 }, { 1500, 1.6, 1.0 }, { 2800, 2.0, 2.5 }, { 3500, 5.0, -2.0 }, { 4500, 3.0, 3.0 } } }, 5700, 0.90, 0.35, 3, 0.0, 0.5 },
            // 2x12 aberta: limpa e larga
            { 84, 0.80, 118, 1.2, 2.0, { { { 300, 1.2, 1.0 }, { 600, 1.0, -3.0 }, { 1700, 1.5, 1.5 }, { 2700, 2.2, 4.0 }, { 3600, 4.5, -2.5 }, { 5000, 2.8, 3.0 } } }, 6400, 0.85, 0.34, 1, 0.45, -0.5 },
            // 1x12 tweed: pequena, médios de rádio antigo, solta
            { 98, 0.90, 150, 1.8, 3.5, { { { 330, 1.3, 2.0 }, { 720, 1.0, 1.0 }, { 1500, 1.8, 3.0 }, { 2200, 2.6, 3.5 }, { 3000, 3.8, -4.0 }, { 3700, 3.2, 2.0 } } }, 4500, 0.85, 0.0, 0, 0.60, -2.3 },
            // 4x10: ataque rápido e brilho
            { 88, 0.85, 130, 1.3, 2.5, { { { 260, 1.4, -1.0 }, { 480, 1.0, -2.0 }, { 1900, 1.6, 2.5 }, { 3100, 2.2, 4.0 }, { 4100, 4.5, -2.0 }, { 5600, 2.8, 3.5 } } }, 7000, 0.85, 0.29, 3, 0.45, -1.0 },
        } };
        return list[static_cast<std::size_t> (std::clamp (model, 0, static_cast<int> (numCabs) - 1))];
    }

    struct Tap
    {
        dsp::Smoother delay, gain;
        OnePole dark;
        double samples = 1.0, step = 0.0;
    };

    void tick()
    {
        const auto follow = [this] (double& live, double target, double close) {
            if (live == target)
                return false;
            live += glide * (target - live);
            if (std::fabs (target - live) < close)
                live = target;
            return true;
        };
        const bool a = follow (livePosition, wanted.position, 1.0e-3), b = follow (liveDistance, wanted.distance, 1.0e-2);
        if (a || b)
            update();
        for (auto& t : taps)
            t.step = (t.delay.next() - t.samples) / tickSize;
    }

    // Tudo o que depende de onde o microfone está.
    void update()
    {
        const auto& m = spec (wanted.model);
        const auto& mic = micSpec (wanted.mic);
        const double p = std::clamp (livePosition, 0.0, 1.0), d = std::clamp (liveDistance, 1.0, 100.0) / 100.0;
        const double near = 1.0 / (1.0 + d / 0.15); // de longe, centro e borda soam parecidos
        const double edge = near * p + (1.0 - near) * 0.45;

        axis.highShelf (fs, 2300.0, -1.0 - 8.0 * edge);
        cap.peak (fs, 3400.0, 1.2, 2.0 * (1.0 - edge) * (1.0 - edge));
        const double topHz = m.topHz * (1.12 - 0.36 * edge);
        top1.lowPass (fs, topHz, m.topQ);
        top2.lowPass (fs, topHz * 1.22, 0.62);

        // Proximidade em relação ao padrão (dinâmico a 4 cm da tela).
        const auto boost = [] (const sala::MicInfo& info, double metres) {
            return 20.0 * std::log10 (sala::mic::pickup (info, 0, 1.0, metres + 0.10, true));
        };
        proximity.lowShelf (fs, 190.0, std::clamp (boost (mic, d) - boost (micSpec (dynamicClose), 0.04), -12.0, 12.0));

        constexpr double c = 343.0, depth = 0.05; // o cone fica atrás da tela
        const double direct = d + depth, omni = mic.omni[2];
        const auto arrival = [&] (Tap& t, double path, double cosine, double strength, double darkHz) {
            const double heard = omni + (1.0 - omni) * cosine;
            t.delay.setTarget (std::clamp ((path - direct) / c * fs, 1.0, 0.0115 * fs));
            t.gain.setTarget (strength * heard * direct / path);
            t.dark.set (fs, darkHz);
        };
        const double side = std::hypot (direct, m.neighbour);
        arrival (taps[0], side, direct / side, m.others * 0.55 * (m.neighbour > 0.0 ? 1.0 : 0.0), 1400.0 + 3000.0 * d);
        const double floorPath = std::hypot (direct, 2 * 0.55);
        arrival (taps[1], floorPath, direct / floorPath, 0.7, 2600.0);
        const double back = direct + 0.62;
        arrival (taps[2], back, 1.0, -1.6 * m.openBack, 700.0);
        // Trocar de microfone ou afastar muda o timbre, não o volume.
        static constexpr double micTrim[numCloseMics] = { 0.0, 0.1, 0.8, 0.5 };
        trim.setTarget (dsp::dbToGain (m.trimDb + micTrim[std::clamp (wanted.mic, 0, static_cast<int> (numCloseMics) - 1)] - 5.2 * std::pow (d, 0.8)));
    }

    double fs = 48000.0, glide = 1.0;
    int phase = 0;
    CabSettings wanted;
    double livePosition = 0.3, liveDistance = 4.0;
    dsp::Biquad low, box, top1, top2, axis, cap, proximity;
    std::array<dsp::Biquad, 6> breakup;
    sala::mic::ToneFilter tone;
    OnePole coneLow;
    dsp::DelayLine line;
    std::array<Tap, 3> taps;
    dsp::Smoother trim;
};

} // namespace rig2
