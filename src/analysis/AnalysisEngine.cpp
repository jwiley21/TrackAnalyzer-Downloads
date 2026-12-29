#include "AnalysisEngine.h"
#include "AudioFileLoader.h"
#include "ContentAnalyzer.h"
#include "EnergyAnalyzer.h"
#include "KeyAnalyzer.h"
#include "LoudnessAnalyzer.h"
#include "RemixAnalyzer.h"
#include "RhythmAnalyzer.h"
#include "SpectralAnalyzer.h"
#include "StereoAnalyzer.h"
#include "StructureAnalyzer.h"
#include "TempoAnalyzer.h"
#include "../utility/AudioUtils.h"

#include <algorithm>
#include <array>
#include <memory>
#include <utility>

namespace trackanalyzer
{
juce::StringArray AnalysisEngine::stageNames()
{
    return { "Audio", "Waveform", "Tempo", "Key", "Dynamics", "Energy", "Mix", "Structure", "DJ / Remix" };
}

AnalysisEngine::AnalysisEngine()
    : pool(juce::ThreadPoolOptions().withNumberOfThreads(1).withThreadName("Track Analyzer"))
{
}

AnalysisEngine::~AnalysisEngine()
{
    cancel();
    pool.removeAllJobs(true, 15000);
}

void AnalysisEngine::start(const juce::File& file, AnalysisSettings settings)
{
    cancel();
    auto token = std::make_shared<std::atomic_bool>(false);
    cancellation = token;
    running.store(true);
    progress.store(0.0f);
    stageIndex.store(static_cast<int>(Stage::audio));
    {
        const juce::ScopedLock lock(stateLock);
        error.clear();
        stage = "Loading audio";
    }
    sendChangeMessage();
    pool.addJob([this, file, settings, token] { run(file, settings, token); });
}

void AnalysisEngine::cancel()
{
    if (cancellation != nullptr) cancellation->store(true);
}

juce::String AnalysisEngine::getStage() const
{
    const juce::ScopedLock lock(stateLock);
    return stage;
}

juce::String AnalysisEngine::getError() const
{
    const juce::ScopedLock lock(stateLock);
    return error;
}

std::shared_ptr<const AnalysisResult> AnalysisEngine::getResult() const
{
    const juce::ScopedLock lock(stateLock);
    return result;
}

void AnalysisEngine::setProgress(float value, Stage newStage)
{
    static const std::array<const char*, static_cast<size_t>(Stage::count)> descriptions {
        "Loading audio", "Building waveform", "Tempo & beat grid", "Musical key",
        "Loudness & dynamics", "Energy timeline", "Frequency, stereo & rhythm",
        "Structure & phrases", "DJ / remix insights"
    };

    progress.store(juce::jlimit(0.0f, 1.0f, value));
    stageIndex.store(static_cast<int>(newStage));
    {
        const juce::ScopedLock lock(stateLock);
        stage = descriptions[static_cast<size_t>(newStage)];
    }
    sendChangeMessage();
}

void AnalysisEngine::fail(const juce::String& message)
{
    running.store(false);
    stageIndex.store(static_cast<int>(Stage::count));
    {
        const juce::ScopedLock lock(stateLock);
        error = message;
        stage = "Error";
    }
    sendChangeMessage();
}

void AnalysisEngine::run(const juce::File& file,
                         const AnalysisSettings& settings,
                         const std::shared_ptr<std::atomic_bool>& token)
{
    auto analysis = std::make_shared<AnalysisResult>();
    LoadedAudio loaded;
    AudioFileLoader loader;
    const auto loadedResult = loader.load(file, settings, loaded, [&](float amount)
    {
        progress.store(amount * 0.14f);
    }, token.get());
    if (loadedResult.failed())
    {
        if (!token->load()) fail(loadedResult.getErrorMessage());
        return;
    }
    if (token->load()) return;
    analysis->metadata = loaded.metadata;
    setProgress(0.16f, Stage::waveform);
    analysis->waveformMin = AudioUtils::makeWaveform(loaded.samples, settings.waveformPointCount, false);
    analysis->waveformMax = AudioUtils::makeWaveform(loaded.samples, settings.waveformPointCount, true);

    if (token->load()) return;
    setProgress(0.22f, Stage::tempo);
    analysis->tempo = TempoAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate, token.get());
    if (analysis->tempo.bpm <= 0.0) analysis->warnings.add("Tempo confidence is insufficient; correct BPM manually.");

    if (token->load()) return;
    setProgress(0.38f, Stage::key);
    analysis->key = KeyAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate, token.get());
    if (analysis->key.confidence < 0.35f) analysis->warnings.add("Key estimate has low confidence; manual correction is recommended.");

    if (token->load()) return;
    setProgress(0.50f, Stage::dynamics);
    analysis->loudness = LoudnessAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate);
    if (analysis->loudness.clippedSamples > 0)
        analysis->warnings.add("Samples at or beyond full scale were detected; the source may be clipped.");

    if (token->load()) return;
    setProgress(0.61f, Stage::energy);
    analysis->energy = EnergyAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate);

    if (token->load()) return;
    setProgress(0.70f, Stage::mix);
    analysis->spectral = SpectralAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate);
    analysis->stereo = StereoAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate);
    analysis->rhythm = RhythmAnalyzer().analyze(loaded.samples, loaded.metadata.analysisSampleRate, analysis->tempo);
    if (analysis->stereo.isMono)
        analysis->warnings.add("Mono source: stereo width, balance, and band-width metrics are not reported.");

    if (token->load()) return;
    setProgress(0.82f, Stage::structure);
    StructureAnalyzer().analyze(loaded.metadata.durationSeconds, analysis->tempo, analysis->energy, analysis->phrases, analysis->sections);

    if (token->load()) return;
    setProgress(0.91f, Stage::remix);
    analysis->content = ContentAnalyzer().analyze(analysis->energy, analysis->spectral, analysis->stereo, loaded.metadata.durationSeconds);
    analysis->remix = RemixAnalyzer().analyze(loaded.metadata.durationSeconds, analysis->tempo, analysis->energy, analysis->content, analysis->phrases, analysis->sections);
    if (analysis->metadata.analysisSampleRate < 40000.0)
        analysis->warnings.add("Long-track memory mode reduced the analysis sample rate; upper-high-frequency estimates are limited.");
    analysis->warnings.add("Section names, downbeat, content activity, hook, and mix-point outputs are heuristic estimates.");
    analysis->valid = true;

    if (token->load()) return;
    {
        const juce::ScopedLock lock(stateLock);
        result = std::move(analysis);
        error.clear();
        stage = "Complete";
    }
    progress.store(1.0f);
    stageIndex.store(static_cast<int>(Stage::count));
    running.store(false);
    sendChangeMessage();
}
}

