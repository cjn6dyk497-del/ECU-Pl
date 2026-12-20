#include "../../common/plugin/ChannelFxProcessor.h"
#include "OverdriveEngine.h"

namespace
{
struct BrasaTraits
{
    using Engine = brasa::OverdriveEngine;
    using Params = brasa::Params;

    static const std::vector<ParamSpec>& specs()
    {
        static const std::vector<ParamSpec> s {
            { "drive",  "Ganho",   "Ganho",   0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "tight",  "Firmeza", "Firmeza", 40.0f,  400.0f, 1.0f, 120.0f, 0, " Hz", true },
            { "tone",   "Tom",     "Tom",     0.0f,   10.0f,  0.1f, 5.0f,   1, "" },
            { "level",  "Volume",  "Volume",  -24.0f, 12.0f,  0.1f, 0.0f,   1, " dB" },
        };
        return s;
    }

    static EditorStyle style() { return { "BRASA", "overdrive", 0xffe0603a, 4 }; }

    static brasa::Params toParams (const std::vector<float>& v)
    {
        brasa::Params p;
        p.drive   = v[0] / 10.0f;
        p.tightHz = v[1];
        p.tone    = v[2] / 10.0f;
        p.levelDb = v[3];
        return p;
    }
};
} // namespace

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<BrasaTraits>();
}
