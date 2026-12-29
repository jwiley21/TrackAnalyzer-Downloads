#pragma once

#include <JuceHeader.h>
#include "model/TrackAnalysisModel.h"

#include <atomic>

class TrackAnalyzerAudioProcessor final : public juce::AudioProcessor
{
public:
    TrackAnalyzerAudioProcessor();
    ~TrackAnalyzerAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock(juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    trackanalyzer::TrackAnalysisModel& getModel() noexcept { return model; }
    void setLastSelectedTab(int tab) noexcept { lastSelectedTab.store(tab); }
    [[nodiscard]] int getLastSelectedTab() const noexcept { return lastSelectedTab.load(); }

private:
    trackanalyzer::TrackAnalysisModel model;
    std::atomic<int> lastSelectedTab { 0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackAnalyzerAudioProcessor)
};
