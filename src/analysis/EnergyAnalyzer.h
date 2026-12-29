#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

namespace trackanalyzer
{
class EnergyAnalyzer
{
public:
    EnergyResult analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const;
};
}

