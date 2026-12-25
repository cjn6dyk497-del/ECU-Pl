#include "../../common/plugin/ChannelFxProcessor.h"
#include "MolaDef.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<MolaDef>();
}
