#pragma once

#include <JuceHeader.h>
#include "AnalysisResult.h"
#include "../model/AnalysisSettings.h"

#include <atomic>
#include <functional>

namespace trackanalyzer
{
struct LoadedAudio
{
    AudioMetadata metadata;
    juce::AudioBuffer<float> samples;
};

class AudioFileLoader
{
public:
    using Progress = std::function<void(float)>;

    AudioFileLoader();
    [[nodiscard]] bool isSupported(const juce::File& file) const;

    /** Wildcard string for a juce::FileChooser, e.g. "*.wav;*.aiff;...".
        Built from the formats JUCE actually registered on this platform, so the
        UI never offers a format the running build cannot decode.
    */
    [[nodiscard]] juce::String getWildcardFilter() const;

    /** Human-readable list of supported extensions for the empty state, e.g.
        "WAV  •  AIFF  •  FLAC  •  MP3".
    */
    [[nodiscard]] juce::String getSupportedFormatSummary() const;

    [[nodiscard]] juce::Result inspect(const juce::File& file, AudioMetadata& metadata) const;
    [[nodiscard]] juce::Result load(const juce::File& file,
                                    const AnalysisSettings& settings,
                                    LoadedAudio& destination,
                                    const Progress& progress = {},
                                    const std::atomic_bool* shouldCancel = nullptr) const;

private:
    mutable juce::AudioFormatManager formats;
};
}

