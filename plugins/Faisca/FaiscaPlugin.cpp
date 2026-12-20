#include "../../common/plugin/ChannelFxProcessor.h"
#include "FuzzEngine.h"

namespace
{
struct FaiscaTraits
{
    using Engine = faisca::FuzzEngine;
    using Params = faisca::Params;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "fuzz",   "Fuzz",   "Fuzz",   0.0f,   10.0f, 0.1f, 7.0f, 1, "" },
            { "tone",   "Tom",    "Tom",    0.0f,   10.0f, 0.1f, 5.0f, 1, "" },
            { "starve", "Falha",  "Falha",  0.0f,   10.0f, 0.1f, 0.0f, 1, "" },
            { "level",  "Volume", "Volume", -24.0f, 12.0f, 0.1f, 0.0f, 1, " dB" },
        };
        return s;
    }

    static EditorStyle style() { return { "FA\xc3\x8dSCA", "fuzz", 0xffd8c53a, 4 }; }

    static faisca::Params toParams (const std::vector<float>& v)
    {
        faisca::Params p;
        p.fuzz    = v[0] / 10.0f;
        p.tone    = v[1] / 10.0f;
        p.starve  = v[2] / 10.0f;
        p.levelDb = v[3];
        return p;
    }
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<FaiscaTraits>();
}
