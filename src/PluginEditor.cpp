#include "PluginEditor.h"
#include "PluginProcessor.h"

TrackAnalyzerAudioProcessorEditor::TrackAnalyzerAudioProcessorEditor(TrackAnalyzerAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), mainEditor(p)
{
    addAndMakeVisible(mainEditor);
    setResizable(true, true);
    setResizeLimits(900, 650, 1800, 1200);
    setSize(1180, 820);
}

void TrackAnalyzerAudioProcessorEditor::resized()
{
    mainEditor.setBounds(getLocalBounds());
}
