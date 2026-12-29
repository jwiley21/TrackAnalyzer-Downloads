#pragma once

#include <JuceHeader.h>
#include "../analysis/AnalysisEngine.h"

namespace trackanalyzer::ui
{
/** Overlay shown while an analysis run is in flight.

    Every tick is driven by the engine's real stage index and progress value, so
    a stage is only ticked off once that analyzer has actually returned. Nothing
    here is time-driven.
*/
class AnalysisProgressComponent final : public juce::Component
{
public:
    AnalysisProgressComponent();

    /** @param stageIndex  index of the stage currently running, as reported by
                           AnalysisEngine::getStageIndex().
        @param progress    overall completion, 0 to 1.
        @param detail      the engine's human-readable description of the stage.
    */
    void setProgress(int stageIndex, float progress, const juce::String& detail);

    void paint(juce::Graphics&) override;

private:
    juce::StringArray stages { AnalysisEngine::stageNames() };
    int currentStage = 0;
    float completion = 0.0f;
    juce::String stageDetail;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalysisProgressComponent)
};
}
