#pragma once

#include <JuceHeader.h>

namespace trackanalyzer::ui
{
class MetricCard final : public juce::Component
{
public:
    void setMetric(const juce::String& titleText, const juce::String& valueText,
                   const juce::String& detailText, juce::Colour highlight);

    /** Draws a confidence meter along the bottom edge of the card. Pass a
        negative value (the default) for metrics that have no confidence, such
        as the Camelot code.
    */
    void setConfidence(float normalized);

    void paint(juce::Graphics&) override;

private:
    juce::String title, value, detail;
    juce::Colour accent;
    float confidence = -1.0f;
};
}

