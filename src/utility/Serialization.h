#pragma once

#include <JuceHeader.h>
#include "../analysis/AnalysisResult.h"

namespace trackanalyzer::Serialization
{
juce::ValueTree toValueTree(const AnalysisResult& result);
AnalysisResult fromValueTree(const juce::ValueTree& tree);
}

