#pragma once

#include <JuceHeader.h>
#include "../analysis/AnalysisResult.h"

#include <functional>
#include <memory>

namespace trackanalyzer::ui
{
class WaveformComponent final : public juce::Component,
                                private juce::ChangeListener
{
public:
    WaveformComponent();
    ~WaveformComponent() override;
    void setFile(const juce::File&);
    void setResult(std::shared_ptr<const AnalysisResult>);
    void setDragActive(bool active);

    /** Sets the bulleted format list shown in the empty state. */
    void setSupportedFormatSummary(juce::String);

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    std::function<void(double)> onTimeClicked;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { repaint(); }
    double timeAtX(float x) const;

    juce::AudioFormatManager formats;
    juce::AudioThumbnailCache cache { 4 };
    juce::AudioThumbnail thumbnail { 512, formats, cache };
    std::shared_ptr<const AnalysisResult> result;
    juce::File file;
    // Replaced at construction with the formats this platform actually registered.
    juce::String formatSummary { "WAV / AIFF / FLAC / MP3" };
    float hoverX = -1.0f;
    bool dragging = false;
};
}

