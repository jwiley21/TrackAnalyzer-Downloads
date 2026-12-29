#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

namespace trackanalyzer
{
class RhythmAnalyzer
{
public:
    RhythmResult analyze(const juce::AudioBuffer<float>& audio, double sampleRate, const TempoResult& tempo) const;
};
}

