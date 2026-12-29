#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

#include <atomic>

namespace trackanalyzer
{
class KeyAnalyzer
{
public:
    KeyResult analyze(const juce::AudioBuffer<float>& audio,
                      double sampleRate,
                      const std::atomic_bool* shouldCancel = nullptr) const;
};
}

