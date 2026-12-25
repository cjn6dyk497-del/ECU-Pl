// Testes dos motores Brasa (overdrive), Faísca (fuzz) e Válvula (amp), sem JUCE.

#include "../plugins/Brasa/OverdriveEngine.h"
#include "../plugins/Faisca/FuzzEngine.h"
#include "../plugins/Valvula/AmpEngine.h"

#include <cmath>
#include <cstdio>
#include <vector>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "OK  " : "FALHOU", what);
    if (! ok)
        ++failures;
}

constexpr double fs = 48000.0 * 4; // os motores rodam sobreamostrados 4x

template <typename Engine, typename P>
std::vector<float> render (const P& params, double freq, double amp, double seconds)
{
    Engine e;
    e.prepare (fs);
    e.setParams (params);
    e.reset();
    const int n = static_cast<int> (seconds * fs);
    std::vector<float> out (static_cast<std::size_t> (n));
    for (int i = 0; i < n; ++i)
        out[static_cast<std::size_t> (i)] = e.process (static_cast<float> (amp * std::sin (2 * dsp::kPi * freq * i / fs)));
    return std::vector<float> (out.begin() + n / 2, out.end()); // descarta o transiente
}

// Amplitude de uma frequência (Goertzel).
double amplitudeAt (const std::vector<float>& x, double freq)
{
    double re = 0, im = 0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double w = 2 * dsp::kPi * freq * static_cast<double> (i) / fs;
        re += x[i] * std::cos (w);
        im -= x[i] * std::sin (w);
    }
    return 2.0 * std::sqrt (re * re + im * im) / static_cast<double> (x.size());
}

double rms (const std::vector<float>& x)
{
    double s = 0;
    for (float v : x) s += static_cast<double> (v) * v;
    return std::sqrt (s / static_cast<double> (x.size()));
}

double mean (const std::vector<float>& x)
{
    double s = 0;
    for (float v : x) s += v;
    return s / static_cast<double> (x.size());
}

double peak (const std::vector<float>& x)
{
    double m = 0;
    for (float v : x)
    {
        if (! std::isfinite (v)) return 1e9;
        m = std::max (m, static_cast<double> (std::fabs (v)));
    }
    return m;
}

// Distorção harmônica total: energia fora da fundamental / fundamental.
double thd (const std::vector<float>& x, double f)
{
    const double fund = amplitudeAt (x, f);
    const double total = rms (x) * std::sqrt (2.0);
    return std::sqrt (std::max (0.0, total * total - fund * fund)) / fund;
}

// 0,5 s de duração com 220 Hz dá número inteiro de ciclos -> Goertzel exato.
constexpr double f0 = 220.0;
constexpr double dur = 1.0;
constexpr double guitarLevel = 0.3; // ~ -10 dBFS, típico de guitarra direta
} // namespace

int main()
{
    std::printf ("-- Brasa (overdrive) --\n");
    {
        brasa::Params lo; lo.drive = 0.0f;
        brasa::Params hi; hi.drive = 1.0f;
        const auto a = render<brasa::OverdriveEngine> (lo, f0, 0.05, dur);
        const auto b = render<brasa::OverdriveEngine> (hi, f0, guitarLevel, dur);
        std::printf ("     THD ganho mínimo %.3f, ganho máximo %.3f\n", thd (a, f0), thd (b, f0));
        check (thd (a, f0) < 0.05, "ganho mínimo com sinal baixo é quase limpo");
        check (thd (b, f0) > 0.3, "ganho máximo distorce bastante");
        check (peak (b) < 2.0, "saída limitada e sem NaN");
        check (std::fabs (mean (b)) < 1e-3, "sem DC na saída");
        const auto s = render<brasa::OverdriveEngine> (hi, f0, 0.0, dur);
        check (peak (s) < 1e-6, "silêncio entra, silêncio sai");
    }

    std::printf ("\n-- Faísca (fuzz) --\n");
    {
        faisca::Params p;
        p.fuzz = 1.0f;
        p.tone = 1.0f; // com Tom no meio o filtro esconde boa parte dos harmônicos da medição
        const auto a = render<faisca::FuzzEngine> (p, f0, guitarLevel, dur);
        std::printf ("     THD fuzz máximo (Tom brilhante) %.3f\n", thd (a, f0));
        check (thd (a, f0) > 0.5, "fuzz máximo é muito distorcido");
        check (peak (a) < 2.0, "saída limitada e sem NaN");
        check (std::fabs (mean (a)) < 1e-3, "sem DC apesar da forte assimetria");

        faisca::Params starved = p;
        starved.starve = 1.0f;
        const auto quiet = render<faisca::FuzzEngine> (starved, f0, 0.01, dur);
        const auto quietNormal = render<faisca::FuzzEngine> (p, f0, 0.01, dur);
        std::printf ("     sinal fraco: RMS normal %.4f, com Falha %.4f\n", rms (quietNormal), rms (quiet));
        check (rms (quiet) < rms (quietNormal) * 0.1, "Falha no máximo corta sinais fracos (efeito engasgado)");

        faisca::Params dark = p; dark.tone = 0.0f;
        faisca::Params bright = p; bright.tone = 1.0f;
        const auto d = render<faisca::FuzzEngine> (dark, f0, guitarLevel, dur);
        const auto br = render<faisca::FuzzEngine> (bright, f0, guitarLevel, dur);
        check (amplitudeAt (br, 9 * f0) / amplitudeAt (br, f0) > amplitudeAt (d, 9 * f0) / amplitudeAt (d, f0),
               "Tom brilhante tem mais agudos que escuro");
    }

    std::printf ("\n-- Válvula (amp) --\n");
    {
        valvula::Params clean; clean.gain = 0.0f; clean.master = 2.0f;
        valvula::Params lead;  lead.gain = 10.0f; lead.master = 8.0f;
        const auto c = render<valvula::AmpEngine> (clean, f0, 0.05, dur);
        const auto l = render<valvula::AmpEngine> (lead, f0, guitarLevel, dur);
        std::printf ("     THD limpo %.3f, saturado %.3f\n", thd (c, f0), thd (l, f0));
        check (thd (c, f0) < 0.1, "ganho 0 com sinal baixo é limpo");
        check (thd (l, f0) > 0.3, "ganho 10 satura");
        check (peak (l) < 2.0, "saída limitada e sem NaN");
        check (std::fabs (mean (l)) < 1e-3, "sem DC na saída");

        valvula::Params bassUp = clean; bassUp.bass = 10.0f;
        valvula::Params bassDown = clean; bassDown.bass = 0.0f;
        const double up = amplitudeAt (render<valvula::AmpEngine> (bassUp, 110.0, 0.02, dur), 110.0);
        const double down = amplitudeAt (render<valvula::AmpEngine> (bassDown, 110.0, 0.02, dur), 110.0);
        std::printf ("     110 Hz: graves 10 -> %.4f, graves 0 -> %.4f\n", up, down);
        check (up > down * 3.0, "Graves muda o grave como esperado");

        valvula::Params cabOn = clean; cabOn.cab = 1.0f;
        valvula::Params cabOff = clean; cabOff.cab = 0.0f;
        const double onHigh = amplitudeAt (render<valvula::AmpEngine> (cabOn, 10000.0, 0.05, dur), 10000.0);
        const double offHigh = amplitudeAt (render<valvula::AmpEngine> (cabOff, 10000.0, 0.05, dur), 10000.0);
        std::printf ("     10 kHz: com caixa %.5f, sem caixa %.5f\n", onHigh, offHigh);
        check (onHigh < offHigh * 0.2, "Caixa corta os agudos ásperos, como um alto-falante");
    }

    std::printf ("\n%s\n", failures == 0 ? "Todos os testes passaram." : "Houve falhas.");
    return failures == 0 ? 0 : 1;
}
