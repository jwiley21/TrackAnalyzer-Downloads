#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"

#include <atomic>
#include <vector>

namespace trackanalyzer
{
class TempoAnalyzer
{
public:
    struct OnsetData
    {
        std::vector<float> envelope;
        double framesPerSecond = 0.0;
    };

    static OnsetData onsetEnvelope(const juce::AudioBuffer<float>& audio, double sampleRate);
    TempoResult analyze(const juce::AudioBuffer<float>& audio,
                        double sampleRate,
                        const std::atomic_bool* shouldCancel = nullptr) const;
    static double selectMusicalCandidate(const std::vector<std::pair<double, float>>& candidates);
};
}

