#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

namespace trackanalyzer
{
class StereoAnalyzer
{
public:
    StereoResult analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const;
};
}

