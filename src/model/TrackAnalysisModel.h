#pragma once

#include <JuceHeader.h>
#include "../analysis/AnalysisEngine.h"

#include <memory>

namespace trackanalyzer
{
class TrackAnalysisModel final : public juce::ChangeBroadcaster,
                                 private juce::ChangeListener
{
public:
    TrackAnalysisModel();
    ~TrackAnalysisModel() override;

    juce::Result selectFile(const juce::File&);
    void analyze();
    void cancel();
    [[nodiscard]] juce::File getSelectedFile() const;
    [[nodiscard]] AudioMetadata getSelectedMetadata() const;
    [[nodiscard]] std::shared_ptr<const AnalysisResult> getResult() const;
    [[nodiscard]] bool isAnalyzing() const noexcept { return engine.isRunning(); }
    [[nodiscard]] float getProgress() const noexcept { return engine.getProgress(); }
    [[nodiscard]] juce::String getStage() const { return engine.getStage(); }
    [[nodiscard]] int getStageIndex() const noexcept { return engine.getStageIndex(); }
    [[nodiscard]] juce::String getError() const;

    bool setManualBpm(double bpm);
    bool setManualDownbeat(double seconds);
    bool setManualKey(const juce::String& keyName);
    bool renameSection(int id, const juce::String& name);
    bool deleteSection(int id);
    bool addSection(double startSeconds);

    juce::ValueTree createState(int selectedTab) const;
    int restoreState(const juce::ValueTree& state);

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void replaceResult(std::shared_ptr<AnalysisResult>);
    void rebuildTempoDependencies(AnalysisResult&);

    AnalysisEngine engine;
    mutable juce::CriticalSection lock;
    juce::File selectedFile;
    AudioMetadata selectedMetadata;
    std::shared_ptr<AnalysisResult> currentResult;
    juce::String localError;
};
}

