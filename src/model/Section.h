#pragma once

#include <JuceHeader.h>

namespace trackanalyzer
{
struct Section
{
    int id = 0;
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    juce::String label { "Section" };
    float confidence = 0.0f;
    bool semanticLabelIsHeuristic = true;

    [[nodiscard]] double durationSeconds() const noexcept
    {
        return juce::jmax(0.0, endSeconds - startSeconds);
    }

    [[nodiscard]] bool contains(double timeSeconds) const noexcept
    {
        return timeSeconds >= startSeconds && timeSeconds < endSeconds;
    }
};
}

