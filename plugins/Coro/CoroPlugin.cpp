#include "CoroProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CoroProcessor(); }
