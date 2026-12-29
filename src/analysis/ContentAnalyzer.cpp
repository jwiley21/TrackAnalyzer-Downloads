#include "ContentAnalyzer.h"
#include "../utility/MathUtils.h"

#include <algorithm>
#include <vector>

namespace trackanalyzer
{
ContentResult ContentAnalyzer::analyze(const EnergyResult& energy,
                                       const SpectralResult& spectral,
                                       const StereoResult& stereo,
                                       double durationSeconds) const
{
    ContentResult result;
    if (energy.timeline.empty()) return result;

    std::vector<float> bass, transients, brightness;
    bass.reserve(energy.timeline.size()); transients.reserve(energy.timeline.size()); brightness.reserve(energy.timeline.size());
    for (const auto& point : energy.timeline)
    {
        bass.push_back(point.bassActivity);
        transients.push_back(point.transientActivity);
        brightness.push_back(point.brightness);
    }
    MathUtils::normalize(bass); MathUtils::normalize(transients); MathUtils::normalize(brightness);
    result.bassActivity = MathUtils::mean(bass);
    result.drumActivity = MathUtils::mean(transients);
    result.harmonicActivity = juce::jlimit(0.0f, 1.0f, 0.58f + spectral.bandEnergy[3] * 0.3f - result.drumActivity * 0.18f);

    std::vector<float> vocalLikelihood(energy.timeline.size(), 0.0f);
    for (size_t i = 0; i < vocalLikelihood.size(); ++i)
    {
        const auto midPresence = juce::jlimit(0.0f, 1.0f, spectral.bandEnergy[3] * 0.7f + spectral.bandEnergy[4] * 0.3f);
        const auto centered = stereo.isMono ? 0.75f : juce::jlimit(0.0f, 1.0f, 1.0f - stereo.width * 0.65f);
        vocalLikelihood[i] = juce::jlimit(0.0f, 1.0f, energy.timeline[i].value * 0.24f
                                                        + midPresence * 0.34f
                                                        + centered * 0.18f
                                                        + (1.0f - transients[i]) * 0.14f
                                                        + brightness[i] * 0.10f);
    }
    result.vocalLikelihood = MathUtils::mean(vocalLikelihood);

    auto gatherRanges = [&](bool vocal)
    {
        std::vector<TimeRange>& ranges = vocal ? result.likelyVocalRegions : result.likelyInstrumentalRegions;
        bool open = false;
        TimeRange current;
        for (size_t i = 0; i < vocalLikelihood.size(); ++i)
        {
            const auto active = vocal ? vocalLikelihood[i] > 0.59f : vocalLikelihood[i] < 0.46f;
            if (active && !open)
            {
                open = true;
                current = { energy.timeline[i].timeSeconds, 0.0, vocal ? vocalLikelihood[i] : 1.0f - vocalLikelihood[i], vocal ? "Vocal likelihood" : "Low-vocal likelihood" };
            }
            if (open && (!active || i + 1 == vocalLikelihood.size()))
            {
                current.endSeconds = i + 1 == vocalLikelihood.size() ? durationSeconds : energy.timeline[i].timeSeconds;
                if (current.endSeconds - current.startSeconds >= 4.0) ranges.push_back(current);
                open = false;
            }
        }
    };
    gatherRanges(true);
    gatherRanges(false);
    return result;
}
}

