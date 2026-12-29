#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

namespace trackanalyzer
{
class SpectralAnalyzer
{
public:
    SpectralResult analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const;
};
}

