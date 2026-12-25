#include "../../common/plugin/ChannelFxProcessor.h"
#include "ValvulaDef.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChannelFxProcessor<ValvulaDef>();
}
