#pragma once

#include <JuceHeader.h>
#include "../model/Section.h"
#include "../utility/Glyphs.h"

#include <array>
#include <vector>

namespace trackanalyzer
{
struct AudioMetadata
{
    juce::String filePath;
    juce::String fileName;
    juce::String format;
    double durationSeconds = 0.0;
    double sourceSampleRate = 0.0;
    double analysisSampleRate = 0.0;
    int bitDepth = 0;
    int channels = 0;
    int64_t totalFrames = 0;
};

struct TempoResult
{
    double bpm = 0.0;
    float confidence = 0.0f;
    std::vector<double> candidates;
    std::vector<double> beatsSeconds;
    double firstBeatSeconds = 0.0;
    double downbeatSeconds = 0.0;
    float downbeatConfidence = 0.0f;
    bool manuallyCorrected = false;
};

struct KeyResult
{
    int tonicPitchClass = -1;
    bool minor = false;
    juce::String name { "Unknown" };
    juce::String camelot { Glyphs::emDash() };
    juce::String relativeKey { Glyphs::emDash() };
    float confidence = 0.0f;
    bool manuallyCorrected = false;
};

struct LoudnessResult
{
    double integratedLufs = -100.0;
    double rmsDbfs = -100.0;
    double peakDbfs = -100.0;
    double crestFactorDb = 0.0;
    double dynamicRangeDb = 0.0;
    int64_t clippedSamples = 0;
    bool excessivePeak = false;
    juce::String method { "BS.1770-style gated estimate" };
};

struct EnergyPoint
{
    double timeSeconds = 0.0;
    float value = 0.0f;
    float bassActivity = 0.0f;
    float transientActivity = 0.0f;
    float brightness = 0.0f;
};

struct TimeRange
{
    double startSeconds = 0.0;
    double endSeconds = 0.0;
    float confidence = 0.0f;
    juce::String label;

    [[nodiscard]] bool isValid() const noexcept { return endSeconds > startSeconds; }
};

struct EnergyResult
{
    std::vector<EnergyPoint> timeline;
    float rating = 0.0f;
    TimeRange highest;
    TimeRange lowest;
    std::vector<TimeRange> risingRegions;
    std::vector<TimeRange> fallingRegions;
};

struct SpectralResult
{
    std::array<float, 6> bandEnergy {};
    double centroidHz = 0.0;
    double rolloffHz = 0.0;
    float lowEndBalance = 0.0f;
    float brightness = 0.0f;
};

struct StereoResult
{
    bool isMono = true;
    float leftRightBalance = 0.0f;
    float width = 0.0f;
    float correlation = 1.0f;
    std::array<float, 3> bandWidth {};
    juce::String monoCompatibility { "Mono source" };
};

struct RhythmResult
{
    float onsetDensityPerSecond = 0.0f;
    float transientDensity = 0.0f;
    float kickPulseStrength = 0.0f;
    std::vector<float> activityTimeline;
};

struct ContentResult
{
    float vocalLikelihood = 0.0f;
    float drumActivity = 0.0f;
    float bassActivity = 0.0f;
    float harmonicActivity = 0.0f;
    std::vector<TimeRange> likelyVocalRegions;
    std::vector<TimeRange> likelyInstrumentalRegions;
    bool heuristic = true;
};

struct Phrase
{
    double startSeconds = 0.0;
    int bars = 0;
    float confidence = 0.0f;
};

struct RemixResult
{
    TimeRange mixIn;
    TimeRange mixOut;
    TimeRange likelyHook;
    int introBars = 0;
    int outroBars = 0;
    std::vector<double> usefulPhraseStarts;
    bool heuristic = true;
};

struct AnalysisResult
{
    AudioMetadata metadata;
    TempoResult tempo;
    KeyResult key;
    LoudnessResult loudness;
    EnergyResult energy;
    SpectralResult spectral;
    StereoResult stereo;
    RhythmResult rhythm;
    ContentResult content;
    RemixResult remix;
    std::vector<Section> sections;
    std::vector<Phrase> phrases;
    std::vector<float> waveformMin;
    std::vector<float> waveformMax;
    juce::StringArray warnings;
    juce::String analysisVersion { "1.0.0" };
    bool valid = false;
};
}

