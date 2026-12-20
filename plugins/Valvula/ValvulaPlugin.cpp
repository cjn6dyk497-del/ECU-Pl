#include "../../common/plugin/ChannelFxProcessor.h"
#include "AmpEngine.h"

namespace
{
struct ValvulaTraits
{
    using Engine = valvula::AmpEngine;
    using Params = valvula::Params;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "gain",     "Ganho",    "Ganho",    0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "bass",     "Graves",   "Graves",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "mid",      "M\xc3\xa9" "dios",  "M\xc3\xa9" "dios", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "treble",   "Agudos",   "Agudos",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "presence", "Presen\xc3\xa7" "a", "Presen\xc3\xa7" "a", 0.0f, 10.0f, 0.1f, 5.0f, 1, "" },
            { "master",   "Master",   "Master",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "cab",      "Caixa",    "Caixa",    0.0f,   100.0f, 1.0f, 100.0f, 0, " %" },
            { "level",    "Volume",   "Volume",   -24.0f, 12.0f,  0.1f, 0.0f,   1, " dB" },
        };
        return s;
    }

    static EditorStyle style() { return { "V\xc3\x81LVULA", "amplificador + caixa", 0xff6fb3d9, 4 }; }

    static valvula::Params toParams (const std::vector<float>& v)
    {
        valvula::Params p;
        p.gain     = v[0];
        p.bass     = v[1];
        p.mid      = v[2];
        p.treble   = v[3];
        p.presence = v[4];
        p.master   = v[5];
        p.cab      = v[6] / 100.0f;
        p.levelDb  = v[7];
        return p;
    }
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<ValvulaTraits>();
}
