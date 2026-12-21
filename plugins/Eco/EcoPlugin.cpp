#include "../../common/plugin/ChannelFxProcessor.h"
#include "EcoDef.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<EcoDef>();
}
