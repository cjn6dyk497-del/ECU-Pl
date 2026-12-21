#include "../../common/plugin/ChannelFxProcessor.h"
#include "FaiscaDef.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<FaiscaDef>();
}
