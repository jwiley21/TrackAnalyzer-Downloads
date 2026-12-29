#include "RemixAnalyzer.h"

#include <algorithm>
#include <cmath>

namespace trackanalyzer
{
RemixResult RemixAnalyzer::analyze(double durationSeconds,
                                   const TempoResult& tempo,
                                   const EnergyResult& energy,
                                   const ContentResult& content,
                                   const std::vector<Phrase>& phrases,
                                   const std::vector<Section>& sections) const
{
    RemixResult result;
    if (durationSeconds <= 0.0) return result;
    const auto barSeconds = tempo.bpm > 0.0 ? 240.0 / tempo.bpm : 2.0;
    const auto minimumBars = 4.0;
    const auto targetBars = 16.0;
    const auto maximumBars = 32.0;
    const auto rangeLength = targetBars * barSeconds;

    // Default: the first and last 16 bars, which is what a DJ would reach for
    // when nothing better is known about the track.
    result.mixIn = { 0.0, juce::jmin(durationSeconds, rangeLength), 0.48f, "Likely clean mix-in" };
    result.mixOut = { juce::jmax(0.0, durationSeconds - rangeLength), durationSeconds, 0.48f, "Likely clean mix-out" };

    // A low-vocal region near the head/tail of the track is a better candidate,
    // but it must still be clamped: on instrumental material the "low-vocal"
    // region can cover the entire track, which would make the suggested mix
    // range useless. Cap it at 32 bars and keep it inside its half of the track.
    const auto midpoint = durationSeconds * 0.5;
    for (const auto& range : content.likelyInstrumentalRegions)
    {
        if (range.startSeconds >= durationSeconds * 0.25) continue;
        if (range.endSeconds - range.startSeconds < barSeconds * minimumBars) continue;
        const auto start = juce::jmax(0.0, range.startSeconds);
        const auto end = juce::jmin(juce::jmin(range.endSeconds, start + maximumBars * barSeconds), midpoint);
        if (end - start < barSeconds * minimumBars) continue;
        result.mixIn = { start, end, range.confidence * 0.82f, "Likely clean mix-in" };
        break;
    }
    for (auto it = content.likelyInstrumentalRegions.rbegin(); it != content.likelyInstrumentalRegions.rend(); ++it)
    {
        if (it->endSeconds <= durationSeconds * 0.72) continue;
        if (it->endSeconds - it->startSeconds < barSeconds * minimumBars) continue;
        const auto end = juce::jmin(it->endSeconds, durationSeconds);
        const auto start = juce::jmax(juce::jmax(it->startSeconds, end - maximumBars * barSeconds), midpoint);
        if (end - start < barSeconds * minimumBars) continue;
        result.mixOut = { start, end, it->confidence * 0.82f, "Likely clean mix-out" };
        break;
    }

    result.introBars = static_cast<int>(std::round(result.mixIn.endSeconds / barSeconds));
    result.outroBars = static_cast<int>(std::round((durationSeconds - result.mixOut.startSeconds) / barSeconds));

    result.likelyHook = energy.highest;
    result.likelyHook.label = "Likely hook / high-interest";
    result.likelyHook.confidence = 0.46f;
    for (const auto& section : sections)
        if (section.label.containsIgnoreCase("drop") || section.label.containsIgnoreCase("chorus"))
        {
            result.likelyHook = { section.startSeconds, section.endSeconds, section.confidence * 0.82f, "Likely hook / high-interest" };
            break;
        }

    for (const auto& phrase : phrases)
        if (phrase.startSeconds >= 0.0 && phrase.startSeconds < durationSeconds)
            result.usefulPhraseStarts.push_back(phrase.startSeconds);
    return result;
}
}

