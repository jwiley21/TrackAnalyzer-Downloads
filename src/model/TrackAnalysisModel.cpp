#include "TrackAnalysisModel.h"
#include "../analysis/AudioFileLoader.h"
#include "../analysis/RemixAnalyzer.h"
#include "../analysis/StructureAnalyzer.h"
#include "../utility/Camelot.h"
#include "../utility/Serialization.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace trackanalyzer
{
TrackAnalysisModel::TrackAnalysisModel()
{
    engine.addChangeListener(this);
}

TrackAnalysisModel::~TrackAnalysisModel()
{
    engine.removeChangeListener(this);
    engine.cancel();
}

juce::Result TrackAnalysisModel::selectFile(const juce::File& file)
{
    AudioFileLoader loader;
    AudioMetadata metadata;
    auto result = loader.inspect(file, metadata);
    const juce::ScopedLock stateLock(lock);
    if (result.failed())
    {
        localError = result.getErrorMessage();
        return result;
    }
    selectedFile = file;
    selectedMetadata = metadata;
    localError.clear();
    return result;
}

void TrackAnalysisModel::analyze()
{
    juce::File file;
    {
        const juce::ScopedLock stateLock(lock);
        file = selectedFile;
        localError.clear();
    }
    if (!file.existsAsFile())
    {
        const juce::ScopedLock stateLock(lock);
        localError = "Choose an audio file before starting analysis.";
        sendChangeMessage();
        return;
    }
    engine.start(file);
}

void TrackAnalysisModel::cancel() { engine.cancel(); }

juce::File TrackAnalysisModel::getSelectedFile() const
{
    const juce::ScopedLock stateLock(lock);
    return selectedFile;
}

AudioMetadata TrackAnalysisModel::getSelectedMetadata() const
{
    const juce::ScopedLock stateLock(lock);
    return selectedMetadata;
}

std::shared_ptr<const AnalysisResult> TrackAnalysisModel::getResult() const
{
    const juce::ScopedLock stateLock(lock);
    return currentResult;
}

juce::String TrackAnalysisModel::getError() const
{
    const auto engineError = engine.getError();
    if (engineError.isNotEmpty()) return engineError;
    const juce::ScopedLock stateLock(lock);
    return localError;
}

void TrackAnalysisModel::changeListenerCallback(juce::ChangeBroadcaster*)
{
    if (auto latest = engine.getResult(); latest != nullptr)
    {
        const juce::ScopedLock stateLock(lock);
        currentResult = std::make_shared<AnalysisResult>(*latest);
        selectedMetadata = latest->metadata;
        selectedFile = juce::File(latest->metadata.filePath);
    }
    sendChangeMessage();
}

void TrackAnalysisModel::replaceResult(std::shared_ptr<AnalysisResult> replacement)
{
    {
        const juce::ScopedLock stateLock(lock);
        currentResult = std::move(replacement);
    }
    sendChangeMessage();
}

void TrackAnalysisModel::rebuildTempoDependencies(AnalysisResult& result)
{
    result.tempo.beatsSeconds.clear();
    if (result.tempo.bpm > 0.0)
    {
        const auto interval = 60.0 / result.tempo.bpm;
        auto first = result.tempo.firstBeatSeconds;
        while (first > interval) first -= interval;
        while (first < 0.0) first += interval;
        result.tempo.firstBeatSeconds = first;
        for (double beat = first; beat < result.metadata.durationSeconds; beat += interval) result.tempo.beatsSeconds.push_back(beat);
    }
    StructureAnalyzer().analyze(result.metadata.durationSeconds, result.tempo, result.energy, result.phrases, result.sections);
    result.remix = RemixAnalyzer().analyze(result.metadata.durationSeconds, result.tempo, result.energy, result.content, result.phrases, result.sections);
}

bool TrackAnalysisModel::setManualBpm(double bpm)
{
    auto current = getResult();
    if (current == nullptr || bpm < 35.0 || bpm > 300.0) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    replacement->tempo.bpm = bpm;
    replacement->tempo.confidence = 1.0f;
    replacement->tempo.manuallyCorrected = true;
    rebuildTempoDependencies(*replacement);
    replaceResult(std::move(replacement));
    return true;
}

bool TrackAnalysisModel::setManualDownbeat(double seconds)
{
    auto current = getResult();
    if (current == nullptr || seconds < 0.0 || seconds >= current->metadata.durationSeconds) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    replacement->tempo.downbeatSeconds = seconds;
    replacement->tempo.downbeatConfidence = 1.0f;
    replacement->tempo.manuallyCorrected = true;
    rebuildTempoDependencies(*replacement);
    replaceResult(std::move(replacement));
    return true;
}

bool TrackAnalysisModel::setManualKey(const juce::String& keyName)
{
    int pitchClass = -1;
    bool minor = false;
    auto current = getResult();
    if (current == nullptr || !Camelot::parseKeyName(keyName, pitchClass, minor)) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    replacement->key.tonicPitchClass = pitchClass;
    replacement->key.minor = minor;
    replacement->key.name = Camelot::keyName(pitchClass, minor);
    replacement->key.camelot = Camelot::fromPitchClass(pitchClass, minor);
    replacement->key.relativeKey = Camelot::relativeKeyName(pitchClass, minor);
    replacement->key.confidence = 1.0f;
    replacement->key.manuallyCorrected = true;
    replaceResult(std::move(replacement));
    return true;
}

bool TrackAnalysisModel::renameSection(int id, const juce::String& name)
{
    auto current = getResult();
    if (current == nullptr || name.trim().isEmpty()) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    for (auto& section : replacement->sections)
        if (section.id == id)
        {
            section.label = name.trim();
            section.confidence = 1.0f;
            section.semanticLabelIsHeuristic = false;
            replaceResult(std::move(replacement));
            return true;
        }
    return false;
}

bool TrackAnalysisModel::deleteSection(int id)
{
    auto current = getResult();
    if (current == nullptr || current->sections.size() <= 1) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    const auto oldSize = replacement->sections.size();
    replacement->sections.erase(std::remove_if(replacement->sections.begin(), replacement->sections.end(), [id](const auto& section) { return section.id == id; }), replacement->sections.end());
    if (replacement->sections.size() == oldSize) return false;
    replaceResult(std::move(replacement));
    return true;
}

bool TrackAnalysisModel::addSection(double startSeconds)
{
    auto current = getResult();
    if (current == nullptr || startSeconds <= 0.0 || startSeconds >= current->metadata.durationSeconds) return false;
    auto replacement = std::make_shared<AnalysisResult>(*current);
    auto it = std::find_if(replacement->sections.begin(), replacement->sections.end(), [startSeconds](const auto& section) { return section.contains(startSeconds); });
    if (it == replacement->sections.end() || startSeconds - it->startSeconds < 1.0 || it->endSeconds - startSeconds < 1.0) return false;
    Section added { static_cast<int>(replacement->sections.size()) + 1, startSeconds, it->endSeconds, "New Section", 1.0f, false };
    it->endSeconds = startSeconds;
    replacement->sections.insert(it + 1, added);
    replaceResult(std::move(replacement));
    return true;
}

juce::ValueTree TrackAnalysisModel::createState(int selectedTab) const
{
    juce::ValueTree state("TrackAnalyzerState");
    state.setProperty("version", 1, nullptr);
    state.setProperty("selectedFile", getSelectedFile().getFullPathName(), nullptr);
    state.setProperty("selectedTab", selectedTab, nullptr);
    if (const auto current = getResult(); current != nullptr)
        state.addChild(Serialization::toValueTree(*current), -1, nullptr);
    return state;
}

int TrackAnalysisModel::restoreState(const juce::ValueTree& state)
{
    if (!state.isValid() || !state.hasType("TrackAnalyzerState")) return 0;
    const auto file = juce::File(state.getProperty("selectedFile").toString());
    const auto resultTree = state.getChildWithName("AnalysisResult");
    auto restored = std::make_shared<AnalysisResult>(Serialization::fromValueTree(resultTree));
    {
        const juce::ScopedLock stateLock(lock);
        selectedFile = file;
        if (restored->valid)
        {
            currentResult = restored;
            selectedMetadata = restored->metadata;
            if (!selectedFile.existsAsFile())
                localError = "The analyzed source file is missing. Saved results remain available.";
        }
    }
    sendChangeMessage();
    return static_cast<int>(state.getProperty("selectedTab", 0));
}
}

