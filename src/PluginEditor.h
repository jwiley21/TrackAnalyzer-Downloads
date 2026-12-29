#pragma once

#include <JuceHeader.h>
#include "ui/MainEditor.h"

class TrackAnalyzerAudioProcessor;

class TrackAnalyzerAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit TrackAnalyzerAudioProcessorEditor(TrackAnalyzerAudioProcessor&);
    ~TrackAnalyzerAudioProcessorEditor() override = default;
    void resized() override;

private:
    TrackAnalyzerAudioProcessor& processor;
    trackanalyzer::ui::MainEditor mainEditor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackAnalyzerAudioProcessorEditor)
};
