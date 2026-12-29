#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"
#include "../model/AnalysisSettings.h"

#include <atomic>
#include <memory>

namespace trackanalyzer
{
class AnalysisEngine final : public juce::ChangeBroadcaster
{
public:
    /** The analysis pipeline stages, in the order the engine runs them.
        The UI renders these as a checklist, so the reported stage always
        corresponds to work that has actually been completed - it is never a
        timer-driven approximation.
    */
    enum class Stage
    {
        audio = 0,
        waveform,
        tempo,
        key,
        dynamics,
        energy,
        mix,
        structure,
        remix,
        count
    };

    /** Short display names for each Stage, in order. */
    [[nodiscard]] static juce::StringArray stageNames();

    AnalysisEngine();
    ~AnalysisEngine() override;

    void start(const juce::File& file, AnalysisSettings settings = {});
    void cancel();

    [[nodiscard]] bool isRunning() const noexcept { return running.load(); }
    [[nodiscard]] float getProgress() const noexcept { return progress.load(); }
    [[nodiscard]] juce::String getStage() const;

    /** Index of the stage currently being worked on, or Stage::count once the
        run has finished (or before one has started).
    */
    [[nodiscard]] int getStageIndex() const noexcept { return stageIndex.load(); }
    [[nodiscard]] juce::String getError() const;
    [[nodiscard]] std::shared_ptr<const AnalysisResult> getResult() const;

private:
    void run(const juce::File&, const AnalysisSettings&, const std::shared_ptr<std::atomic_bool>&);
    void setProgress(float value, Stage);
    void fail(const juce::String& message);

    juce::ThreadPool pool;
    std::shared_ptr<std::atomic_bool> cancellation;
    std::atomic_bool running { false };
    std::atomic<float> progress { 0.0f };
    std::atomic<int> stageIndex { static_cast<int>(Stage::count) };
    mutable juce::CriticalSection stateLock;
    juce::String stage { "Ready" };
    juce::String error;
    std::shared_ptr<AnalysisResult> result;
};
}

