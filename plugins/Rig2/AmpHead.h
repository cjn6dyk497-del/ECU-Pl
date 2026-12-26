#pragma once

// Cabeçotes do Rig 2 além do Original (que é o do Válvula, intacto):
//
//   American : muita folga, graves e agudos abertos, médios recuados.
//   British  : crunch de médios, controles de tom depois dos estágios.
//   Modern   : quatro estágios, graves cortados antes da saturação e devolvidos no final.
//   Boutique : quebra cedo e responde à palheta; potência sem realimentação, com muito sag.
//
//   entrada ► brilho ► estágio 1 ► Gain ► estágio 2 ► (3, 4) ► potência com sag ► saída
//                                  ▲ controles de tom: depois do 1º estágio ou do último
//
// Os controles de tom são o circuito passivo de três botões (três capacitores, três
// potenciômetros e um resistor), resolvido como circuito: um botão mexe no efeito dos outros
// e "tudo em 5" não é plano, como num amplificador de verdade.
// Cada estágio inverte o sinal, tem o seu limite de cada lado e, empurrado, desloca o próprio
// ponto de trabalho. Processa um canal e deve rodar com sobreamostragem.

#include <array>

#include "../../common/dsp/Filters.h"

namespace rig2
{

enum Head { originalHead = 0, american, british, modern, boutique, numHeads };

// Aproximação racional da tangente hiperbólica (erro < 0,0002), bem mais barata.
inline double softClip (double x)
{
    x = std::clamp (x, -4.97, 4.97);
    const double s = x * x;
    return x * (135135.0 + s * (17325.0 + s * (378.0 + s))) / (135135.0 + s * (62370.0 + s * (3150.0 + s * 28.0)));
}

// Filtro de um polo (trapezoidal).
class OnePole
{
public:
    void set (double fs, double f)
    {
        const double g = std::tan (dsp::kPi * std::clamp (f, 1.0, 0.45 * fs) / fs);
        k = g / (1.0 + g);
    }
    void reset() { state = 0.0; }
    double low (double x)
    {
        const double v = k * (x - state), y = state + v;
        state = y + v;
        return y;
    }
    double high (double x) { return x - low (x); }

private:
    double k = 1.0, state = 0.0;
};

// Rede passiva de tom: resposta calculada a partir dos componentes.
class ToneStack
{
public:
    struct Parts { double treble, bass, mid, slope, c1, c2, c3; }; // ohms e farads

    void reset() { z1 = z2 = z3 = 0.0; }

    // t, m, l: posição elétrica de cada potenciômetro, 0..1.
    void set (double fs, const Parts& p, double t, double m, double l)
    {
        const double r1 = p.treble, r2 = p.bass, r3 = p.mid, r4 = p.slope, c1 = p.c1, c2 = p.c2, c3 = p.c3;
        const double c12 = c1 * c2, c13 = c1 * c3, c23 = c2 * c3, c123 = c12 * c3, r33 = r3 * r3;

        const double b1 = t * c1 * r1 + m * c3 * r3 + l * (c1 + c2) * r2 + (c1 + c2) * r3;
        const double b2 = t * (c12 + c13) * r1 * r4 - m * m * (c13 + c23) * r33 + m * (c13 * r1 * r3 + (c13 + c23) * r33)
                        + l * (c12 * r1 * r2 + (c12 + c13) * r2 * r4) + l * m * (c13 + c23) * r2 * r3
                        + c12 * r1 * r3 + (c12 + c13) * r3 * r4;
        const double wiper = c123 * (r1 + r4) * (l * m * r2 * r3 - m * m * r33 + m * r33);
        const double b3 = wiper + t * c123 * r1 * r4 * (r3 - m * r3 + l * r2);

        const double a1 = c1 * (r1 + r3) + c2 * (r3 + r4) + c3 * r4 + m * c3 * r3 + l * (c1 + c2) * r2;
        const double a2 = m * (c13 * r1 * r3 - c23 * r3 * r4 + (c13 + c23) * r33) + l * m * (c13 + c23) * r2 * r3
                        - m * m * (c13 + c23) * r33 + l * ((c12 + c13 + c23) * r2 * r4 + c12 * r1 * r2)
                        + c12 * (r1 * r4 + r3 * r4 + r1 * r3) + c13 * (r1 * r4 + r3 * r4) + c23 * r3 * r4;
        const double a3 = wiper + c123 * r1 * r4 * (r3 - m * r3 + l * r2);

        // Transformação bilinear.
        const double k = 2.0 * fs, k2 = k * k, k3 = k2 * k;
        const double n1 = b1 * k, n2 = b2 * k2, n3 = b3 * k3, d1 = a1 * k, d2 = a2 * k2, d3 = a3 * k3;
        const double d = 1.0 / (1.0 + d1 + d2 + d3);
        q0 = (n1 + n2 + n3) * d;
        q1 = (n1 - n2 - 3.0 * n3) * d;
        q2 = (-n1 - n2 + 3.0 * n3) * d;
        q3 = (-n1 + n2 - n3) * d;
        p1 = (3.0 + d1 - d2 - 3.0 * d3) * d;
        p2 = (3.0 - d1 - d2 + 3.0 * d3) * d;
        p3 = (1.0 - d1 + d2 - d3) * d;
    }

    double process (double x)
    {
        const double y = q0 * x + z1;
        z1 = q1 * x - p1 * y + z2;
        z2 = q2 * x - p2 * y + z3;
        z3 = q3 * x - p3 * y;
        return y;
    }

private:
    double q0 = 1, q1 = 0, q2 = 0, q3 = 0, p1 = 0, p2 = 0, p3 = 0;
    double z1 = 0, z2 = 0, z3 = 0;
};

// Estágio de válvula: grade, curva, acoplamento e perda de agudos.
class TubeStage
{
public:
    void set (double fs, double couplingHz, double topHz, double biasPoint, double cutoffLimit, double blockingAmount)
    {
        coupling.set (fs, couplingHz);
        top.set (fs, topHz);
        bias = biasPoint;
        limit = cutoffLimit;
        blocking = blockingAmount;
        rest = softClip (bias);
        charge = 1.0 - std::exp (-1.0 / (0.004 * fs));
        discharge = 1.0 - std::exp (-1.0 / (0.045 * fs));
    }

    void reset()
    {
        coupling.reset();
        top.reset();
        shift = 0.0;
    }

    double process (double x)
    {
        // Acima do limite a grade conduz e carrega o capacitor: o ponto de trabalho desce
        // e demora a voltar. É o que "engasga" a nota depois de um ataque forte.
        const double excess = x - 1.0;
        shift += excess > 0.0 ? charge * (std::min (excess, 3.0) - shift) : -discharge * shift;
        const double v = x + bias - blocking * shift;
        const double y = v >= 0.0 ? softClip (v) : limit * softClip (v / limit);
        return -top.low (coupling.high (y - rest));
    }

private:
    OnePole coupling, top;
    double bias = 0.1, limit = 1.4, blocking = 0.0, rest = 0.0, charge = 0.0, discharge = 0.0, shift = 0.0;
};

struct HeadKnobs
{
    float gain = 5, bass = 5, mid = 5, treble = 5, presence = 5, master = 5; // 0..10
    bool operator== (const HeadKnobs& o) const
    {
        return gain == o.gain && bass == o.bass && mid == o.mid && treble == o.treble && presence == o.presence && master == o.master;
    }
};

class HeadCircuit
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& g : stageGain)
            g.prepare (fs);
        drive.prepare (fs);
        dc.prepare (fs);
        knobGlide = 1.0 - std::exp (-tickSize / (0.02 * fs));
    }

    // Escolhe cabeçote (american..boutique) e canal (0..2) e zera o circuito.
    void select (int headIndex, int channelIndex, const HeadKnobs& k)
    {
        head = std::clamp (headIndex, 1, static_cast<int> (numHeads) - 1) - 1;
        channel = std::clamp (channelIndex, 0, 2);
        knobs = k;
        const auto& h = heads()[static_cast<std::size_t> (head)];
        const auto& c = h.channel[static_cast<std::size_t> (channel)];
        for (std::size_t i = 0; i < stages.size(); ++i)
        {
            const double bias = i % 2 == 0 ? h.bias : 0.6 * h.bias;
            stages[i].set (fs, i == 0 ? c.couplingHz : h.couplingHz, h.topHz[i], bias, h.cutoffLimit, h.blocking);
            stages[i].reset();
        }
        input.set (fs, c.inputHz);
        transformerLow.set (fs, h.transformerLowHz);
        transformerTop.set (fs, h.transformerTopHz);
        resonance.peak (fs, h.resonanceHz, 0.9, h.resonanceDb);
        rise.highShelf (fs, 2600.0, h.riseDb);
        voice.peak (fs, h.voiceHz, h.voiceQ, h.voiceDb);
        sagFall = 1.0 - std::exp (-1.0 / (h.sagAttack * fs));
        sagRise = 1.0 - std::exp (-1.0 / (h.sagRelease * fs));
        trim = dsp::dbToGain (c.trimDb);

        for (auto* f : { &input, &transformerLow, &transformerTop })
            f->reset();
        for (auto* f : { &bright, &presence, &resonance, &rise, &voice })
            f->reset();
        stack.reset();
        dc.reset();
        supply = 1.0;
        phase = 0;
        setTargets();
        for (auto& g : stageGain)
            g.snap();
        drive.snap();
        live = wanted;
        updateTone();
    }

    void setKnobs (const HeadKnobs& k)
    {
        if (k == knobs)
            return;
        knobs = k;
        setTargets();
    }

    double process (double x)
    {
        if (phase == 0)
            tick();
        phase = (phase + 1) % tickSize;

        const auto& h = heads()[static_cast<std::size_t> (head)];
        const int count = h.channel[static_cast<std::size_t> (channel)].stages;

        x = bright.process (input.high (x));
        for (int i = 0; i < count; ++i)
        {
            const auto k = static_cast<std::size_t> (i);
            x = stages[k].process (stageGain[k].next() * x);
            if (i == (h.stackFirst ? 0 : count - 1))
                x = stack.process (x) * h.stackMakeup;
        }

        // Potência: com realimentação, a presença atua antes de saturar; sem ela, só depois.
        if (h.feedback)
            x = presence.process (x);
        const double d = drive.next();
        // Sag: quanto mais corrente, mais a alimentação cai, e com ela o limite de saída.
        const double y = supply * (softClip (d * x / supply + h.powerBias) - softClip (h.powerBias));
        const double load = std::min (1.0, y * y * 1.6);
        const double wantedSupply = 1.0 - h.sag * load;
        supply += (wantedSupply < supply ? sagFall : sagRise) * (wantedSupply - supply);
        x = transformerTop.low (transformerLow.high (y));
        if (! h.feedback)
            x = presence.process (x);

        // O alto-falante puxa mais tensão na ressonância e nos agudos; a realimentação segura isso.
        x = voice.process (rise.process (resonance.process (x)));
        return dc.process (x) * trim;
    }

    // Tensão da alimentação agora (1 = cheia). Para testes e medidores.
    double supplyLevel() const { return supply; }

    // Resposta só dos controles de tom, para os testes.
    static ToneStack makeStack (int headIndex, double fs, double bass, double mid, double treble)
    {
        ToneStack s;
        setStack (s, heads()[static_cast<std::size_t> (std::clamp (headIndex, 1, static_cast<int> (numHeads) - 1) - 1)], fs, bass, mid, treble);
        return s;
    }

private:
    static constexpr int tickSize = 64;

    struct Channel
    {
        int stages;                              // 2..4
        double inputHz, couplingHz;              // cortes de graves antes de saturar
        std::array<double, 4> gainDb, rangeDb;   // cada estágio: ganho com Gain em 0 e quanto sobe até 10
        double trimDb;                           // deixa todos no mesmo volume, com os botões em 5
    };

    struct Spec
    {
        ToneStack::Parts parts;
        bool stackFirst;
        double stackMakeup;
        double couplingHz;
        std::array<double, 4> topHz;
        double bias, cutoffLimit, blocking;
        double brightDb;                         // capacitor de brilho: some ao subir o Gain
        double driveMin, driveRange, powerBias;
        bool feedback;
        double sag, sagAttack, sagRelease;       // queda (0..1), segundos
        double transformerLowHz, transformerTopHz;
        double resonanceHz, resonanceDb, riseDb;
        double voiceHz, voiceQ, voiceDb;         // assinatura de médios do circuito
        std::array<Channel, 3> channel;
    };

    static const std::array<Spec, 4>& heads()
    {
        static const std::array<Spec, 4> list { {
            // American
            { { 250.0e3, 250.0e3, 10.0e3, 100.0e3, 250.0e-12, 100.0e-9, 47.0e-9 }, true, 8.0, 40.0,
              { { 16000.0, 14000.0, 12000.0, 11000.0 } }, 0.10, 1.6, 0.25, 6.0,
              0.35, 2.6, 0.02, true, 0.12, 0.012, 0.090, 38.0, 14000.0, 90.0, 2.0, 2.5, 420.0, 0.7, -3.5,
              { { { 2, 40.0, 30.0,  { { 4.0, -4.0, 0.0, 0.0 } },   { { 0.0, 22.0, 0.0, 0.0 } }, -7.8 },
                  { 3, 55.0, 50.0,  { { 6.0, 2.0, 3.0, 0.0 } },    { { 0.0, 24.0, 6.0, 0.0 } }, -11.6 },
                  { 4, 75.0, 90.0,  { { 8.0, 8.0, 9.0, 3.0 } },    { { 0.0, 24.0, 8.0, 0.0 } }, -15.2 } } } },
            // British
            { { 250.0e3, 1.0e6, 25.0e3, 33.0e3, 470.0e-12, 22.0e-9, 22.0e-9 }, false, 4.0, 110.0,
              { { 13000.0, 11000.0, 9500.0, 9000.0 } }, 0.18, 1.25, 0.45, 7.0,
              0.6, 3.6, 0.05, true, 0.22, 0.010, 0.120, 55.0, 11500.0, 105.0, 2.0, 2.0, 780.0, 0.8, 4.5,
              { { { 2, 60.0, 90.0,  { { 2.0, -8.0, 0.0, 0.0 } },   { { 2.0, 16.0, 0.0, 0.0 } }, -4.5 },
                  { 3, 85.0, 150.0, { { 4.0, -4.0, 2.0, 0.0 } },   { { 0.0, 24.0, 4.0, 0.0 } }, -9.5 },
                  { 4, 110.0, 190.0, { { 7.0, 2.0, 5.0, 2.0 } },   { { 0.0, 26.0, 4.0, 0.0 } }, -14.5 } } } },
            // Modern
            { { 250.0e3, 1.0e6, 25.0e3, 47.0e3, 500.0e-12, 20.0e-9, 20.0e-9 }, false, 5.0, 60.0,
              { { 14000.0, 9500.0, 8000.0, 7500.0 } }, 0.22, 1.1, 0.10, 4.0,
              0.45, 2.4, 0.0, true, 0.06, 0.006, 0.050, 34.0, 12500.0, 85.0, 6.0, 3.0, 560.0, 0.7, -4.5,
              { { { 2, 50.0, 45.0,  { { 2.0, -4.0, 0.0, 0.0 } },   { { 0.0, 20.0, 0.0, 0.0 } }, -5.1 },
                  { 4, 150.0, 260.0, { { 5.0, -2.0, 4.0, 1.0 } },  { { 0.0, 24.0, 4.0, 0.0 } }, -8.8 },
                  { 4, 190.0, 340.0, { { 9.0, 6.0, 8.0, 4.0 } },   { { 0.0, 26.0, 6.0, 0.0 } }, -14.7 } } } },
            // Boutique
            { { 250.0e3, 500.0e3, 50.0e3, 56.0e3, 270.0e-12, 47.0e-9, 33.0e-9 }, true, 3.6, 60.0,
              { { 14000.0, 11000.0, 9500.0, 9000.0 } }, 0.30, 1.9, 0.70, 3.0,
              0.9, 4.0, 0.12, false, 0.42, 0.018, 0.200, 48.0, 10500.0, 100.0, 4.0, -1.5, 330.0, 0.7, 3.0,
              { { { 2, 45.0, 45.0,  { { 0.0, -10.0, 0.0, 0.0 } }, { { 2.0, 18.0, 0.0, 0.0 } }, 1.1 },
                  { 2, 60.0, 70.0,  { { 3.0, -3.0, 0.0, 0.0 } },  { { 4.0, 22.0, 0.0, 0.0 } }, -5.6 },
                  { 3, 75.0, 100.0, { { 6.0, 0.0, 4.0, 0.0 } },   { { 3.0, 24.0, 4.0, 0.0 } }, -10.4 } } } },
        } };
        return list;
    }

    static double unit (double knob) { return std::clamp (knob, 0.0, 10.0) / 10.0; }

    static void setStack (ToneStack& s, const Spec& h, double fs, double bass, double mid, double treble)
    {
        // O potenciômetro de graves é logarítmico; os outros, lineares.
        const double l = (std::exp (3.4 * unit (bass)) - 1.0) / (std::exp (3.4) - 1.0);
        s.set (fs, h.parts, unit (treble), unit (mid), l);
    }

    void setTargets()
    {
        const auto& h = heads()[static_cast<std::size_t> (head)];
        const auto& c = h.channel[static_cast<std::size_t> (channel)];
        const double g = unit (knobs.gain);
        for (std::size_t i = 0; i < stageGain.size(); ++i)
            stageGain[i].setTarget (dsp::dbToGain (c.gainDb[i] + c.rangeDb[i] * g));
        drive.setTarget (h.driveMin + h.driveRange * unit (knobs.master));
        wanted = { knobs.bass, knobs.mid, knobs.treble, knobs.presence, knobs.gain };
    }

    // Filtros que dependem de botões: seguem o valor aos poucos, a cada 64 amostras.
    void tick()
    {
        bool moved = false;
        for (std::size_t i = 0; i < live.size(); ++i)
            if (live[i] != wanted[i])
            {
                live[i] += knobGlide * (wanted[i] - live[i]);
                if (std::fabs (wanted[i] - live[i]) < 1.0e-3)
                    live[i] = wanted[i];
                moved = true;
            }
        if (moved)
            updateTone();
    }

    void updateTone()
    {
        const auto& h = heads()[static_cast<std::size_t> (head)];
        setStack (stack, h, fs, live[0], live[1], live[2]);
        presence.highShelf (fs, h.feedback ? 3200.0 : 4200.0, (unit (live[3]) - 0.5) * (h.feedback ? 14.0 : 12.0));
        bright.highShelf (fs, 2200.0, h.brightDb * (1.0 - unit (live[4])));
    }

    double fs = 48000.0;
    int head = 0, channel = 1, phase = 0;
    HeadKnobs knobs;
    std::array<double, 5> live {}, wanted {}; // graves, médios, agudos, presença, ganho

    OnePole input, transformerLow, transformerTop;
    std::array<TubeStage, 4> stages;
    ToneStack stack;
    dsp::Biquad bright, presence, resonance, rise, voice;
    dsp::DcBlocker dc;
    std::array<dsp::Smoother, 4> stageGain;
    dsp::Smoother drive;
    double supply = 1.0, sagFall = 0.0, sagRise = 0.0, trim = 1.0, knobGlide = 1.0;
};

} // namespace rig2
