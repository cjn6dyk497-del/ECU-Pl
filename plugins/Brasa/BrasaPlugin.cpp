#include "../../common/plugin/ChannelFxProcessor.h"
#include "BrasaDef.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<BrasaDef>();
}
