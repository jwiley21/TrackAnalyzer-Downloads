#include "StructureAnalyzer.h"
#include "../utility/MathUtils.h"

#include <cmath>
#include <utility>
#include <vector>

namespace trackanalyzer
{
namespace
{
float averageEnergy(const EnergyResult& energy, double start, double end)
{
    double total = 0.0;
    int count = 0;
    for (const auto& point : energy.timeline)
        if (point.timeSeconds >= start && point.timeSeconds < end)
        {
            total += point.value;
            ++count;
        }
    return count > 0 ? static_cast<float>(total / count) : 0.0f;
}
}

void StructureAnalyzer::analyze(double durationSeconds,
                                const TempoResult& tempo,
                                const EnergyResult& energy,
                                std::vector<Phrase>& phrases,
                                std::vector<Section>& sections) const
{
    phrases.clear();
    sections.clear();
    if (durationSeconds <= 0.0) return;

    const auto bpm = tempo.bpm > 0.0 ? tempo.bpm : 120.0;
    const auto barSeconds = 240.0 / bpm;
    const auto phraseSeconds = barSeconds * 8.0;
    const auto downbeat = juce::jlimit(0.0, durationSeconds, tempo.downbeatSeconds);
    for (double start = downbeat; start < durationSeconds; start += phraseSeconds)
    {
        const auto remainingBars = static_cast<int>(std::round((durationSeconds - start) / barSeconds));
        phrases.push_back({ start, juce::jlimit(1, 8, remainingBars), tempo.downbeatConfidence * 0.88f });
    }

    std::vector<double> boundaries { 0.0 };
    for (int phrase = 2; ; ++phrase)
    {
        const auto boundary = downbeat + phrase * phraseSeconds;
        if (boundary >= durationSeconds - phraseSeconds * 0.75) break;
        const auto before = averageEnergy(energy, boundary - phraseSeconds, boundary);
        const auto after = averageEnergy(energy, boundary, boundary + phraseSeconds);
        const auto novelty = std::abs(after - before);
        const auto isLongPhrase = phrase % 4 == 0;
        if (novelty > 0.15f || isLongPhrase)
            boundaries.push_back(boundary);
    }
    boundaries.push_back(durationSeconds);

    const auto globalEnergy = energy.timeline.empty() ? 0.5f : [&]
    {
        std::vector<float> values;
        values.reserve(energy.timeline.size());
        for (const auto& point : energy.timeline) values.push_back(point.value);
        return MathUtils::mean(values);
    }();

    int genericIndex = 0;
    for (size_t index = 0; index + 1 < boundaries.size(); ++index)
    {
        Section section;
        section.id = static_cast<int>(index) + 1;
        section.startSeconds = boundaries[index];
        section.endSeconds = boundaries[index + 1];
        const auto localEnergy = averageEnergy(energy, section.startSeconds, section.endSeconds);
        const auto startEnergy = averageEnergy(energy, section.startSeconds, (section.startSeconds + section.endSeconds) * 0.5);
        const auto endEnergy = averageEnergy(energy, (section.startSeconds + section.endSeconds) * 0.5, section.endSeconds);
        const auto relativePosition = section.startSeconds / durationSeconds;

        if (index == 0 && (localEnergy < globalEnergy * 0.92f || section.startSeconds < 1.0))
            section.label = "Likely Intro";
        else if (index + 2 == boundaries.size() && localEnergy < globalEnergy * 1.02f)
            section.label = "Likely Outro";
        else if (endEnergy - startEnergy > 0.22f)
            section.label = "Likely Build";
        else if (localEnergy > globalEnergy + 0.20f && relativePosition > 0.12 && relativePosition < 0.88)
            section.label = "Likely Drop / Chorus";
        else if (localEnergy < globalEnergy - 0.18f && relativePosition > 0.1)
            section.label = "Likely Breakdown";
        else
            section.label = "Section " + juce::String::charToString(static_cast<juce_wchar>('A' + (genericIndex++ % 26)));

        section.confidence = section.label.startsWith("Section") ? 0.48f : 0.58f;
        section.semanticLabelIsHeuristic = true;
        sections.push_back(std::move(section));
    }
}
}

