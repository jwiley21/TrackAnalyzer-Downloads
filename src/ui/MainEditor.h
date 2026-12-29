#pragma once

#include <JuceHeader.h>
#include "AnalysisProgressComponent.h"
#include "LookAndFeel.h"
#include "MetricCard.h"
#include "WaveformComponent.h"
#include "../analysis/AudioFileLoader.h"
#include "../model/TrackAnalysisModel.h"

#include <array>
#include <memory>

class TrackAnalyzerAudioProcessor;

namespace trackanalyzer::ui
{
enum class Tab { overview, structure, mix, remix, details };

class AnalysisDashboard final : public juce::Component
{
public:
    explicit AnalysisDashboard(TrackAnalysisModel&);
    void setTab(Tab);
    void setResult(std::shared_ptr<const AnalysisResult>);
    void setSelectedTime(double seconds);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void refreshControls();
    void paintOverview(juce::Graphics&, juce::Rectangle<int>);
    void paintStructure(juce::Graphics&, juce::Rectangle<int>);
    void paintMix(juce::Graphics&, juce::Rectangle<int>);
    void paintRemix(juce::Graphics&, juce::Rectangle<int>);
    void paintDetails(juce::Graphics&, juce::Rectangle<int>);
    void drawPanel(juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void drawValue(juce::Graphics&, juce::Rectangle<int>, const juce::String& label,
                   const juce::String& value, juce::Colour valueColour = Colours::text);
    int selectedSectionId() const;

    TrackAnalysisModel& model;
    std::shared_ptr<const AnalysisResult> result;
    Tab tab = Tab::overview;
    juce::TextEditor bpmEditor, downbeatEditor, sectionNameEditor, addTimeEditor;
    juce::ComboBox keyBox, sectionBox;
    juce::TextButton applyCorrections { "APPLY CORRECTIONS" }, renameButton { "RENAME" },
                     deleteButton { "DELETE" }, addButton { "ADD SECTION" };
};

class MainEditor final : public juce::Component,
                         public juce::FileDragAndDropTarget,
                         private juce::ChangeListener,
                         private juce::Timer
{
public:
    explicit MainEditor(TrackAnalyzerAudioProcessor&);
    ~MainEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void fileDragEnter(const juce::StringArray&, int, int) override;
    void fileDragExit(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void chooseFile();
    void loadFile(const juce::File&);
    void setTab(Tab);
    void refresh();

    TrackAnalyzerAudioProcessor& processor;
    TrackAnalysisModel& model;
    TrackAnalyzerLookAndFeel lookAndFeel;
    juce::TextButton chooseButton { "CHOOSE FILE" }, analyzeButton { "ANALYZE TRACK" };
    juce::Label fileLabel, statusLabel, stageLabel, errorLabel;
    std::array<MetricCard, 4> metrics;
    WaveformComponent waveform;
    std::array<juce::TextButton, 5> tabButtons { juce::TextButton("OVERVIEW"), juce::TextButton("STRUCTURE"), juce::TextButton("MIX"), juce::TextButton("DJ / REMIX"), juce::TextButton("DETAILS") };
    AnalysisDashboard dashboard;
    AnalysisProgressComponent progressPanel;
    double progressValue = 0.0;
    juce::ProgressBar progressBar { progressValue };
    std::unique_ptr<juce::FileChooser> chooser;
    Tab selectedTab = Tab::overview;

    // Consulted for drag-and-drop acceptance and the file-chooser filter so the
    // UI advertises exactly the formats this platform's JUCE build can decode.
    AudioFileLoader loader;
};
}

