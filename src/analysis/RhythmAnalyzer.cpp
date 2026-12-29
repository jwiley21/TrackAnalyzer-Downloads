#include "RhythmAnalyzer.h"
#include "TempoAnalyzer.h"
#include "../utility/MathUtils.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>

namespace trackanalyzer
{
RhythmResult RhythmAnalyzer::analyze(const juce::AudioBuffer<float>& audio, double sampleRate, const TempoResult& tempo) const
{
    RhythmResult result;
    const auto onset = TempoAnalyzer::onsetEnvelope(audio, sampleRate);
    if (onset.envelope.empty()) return result;
    const auto threshold = MathUtils::percentile(onset.envelope, 0.82f);
    int onsetCount = 0;
    for (size_t i = 1; i + 1 < onset.envelope.size(); ++i)
        if (onset.envelope[i] > threshold && onset.envelope[i] >= onset.envelope[i - 1] && onset.envelope[i] > onset.envelope[i + 1]) ++onsetCount;
    const auto duration = static_cast<double>(audio.getNumSamples()) / sampleRate;
    result.onsetDensityPerSecond = static_cast<float>(onsetCount / juce::jmax(0.001, duration));
    result.transientDensity = juce::jlimit(0.0f, 1.0f, result.onsetDensityPerSecond / 8.0f);

    if (tempo.bpm > 0.0)
    {
        double pulse = 0.0;
        int count = 0;
        for (auto beat : tempo.beatsSeconds)
        {
            const auto index = static_cast<size_t>(std::round(beat * onset.framesPerSecond));
            if (index < onset.envelope.size()) { pulse += onset.envelope[index]; ++count; }
        }
        result.kickPulseStrength = count > 0 ? juce::jlimit(0.0f, 1.0f, static_cast<float>(pulse / count)) : 0.0f;
    }

    constexpr int buckets = 120;
    result.activityTimeline.resize(buckets, 0.0f);
    for (int bucket = 0; bucket < buckets; ++bucket)
    {
        const auto start = static_cast<size_t>(bucket) * onset.envelope.size() / buckets;
        const auto end = static_cast<size_t>(bucket + 1) * onset.envelope.size() / buckets;
        if (end > start)
            result.activityTimeline[static_cast<size_t>(bucket)] = *std::max_element(onset.envelope.begin() + static_cast<std::ptrdiff_t>(start), onset.envelope.begin() + static_cast<std::ptrdiff_t>(end));
    }
    return result;
}
}

