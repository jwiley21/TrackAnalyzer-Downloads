#include "Serialization.h"
#include "Camelot.h"

#include <vector>

namespace trackanalyzer::Serialization
{
namespace
{
juce::String encodeFloats(const std::vector<float>& values)
{
    juce::String encoded;
    for (const auto value : values) encoded += juce::String(value, 7) + ",";
    return encoded;
}

std::vector<float> decodeFloats(const juce::String& encoded)
{
    juce::StringArray tokens;
    tokens.addTokens(encoded, ",", "");
    std::vector<float> output;
    output.reserve(static_cast<size_t>(tokens.size()));
    for (const auto& token : tokens)
        if (token.isNotEmpty()) output.push_back(token.getFloatValue());
    return output;
}

void setRange(juce::ValueTree& tree, const juce::String& prefix, const TimeRange& range)
{
    tree.setProperty(prefix + "Start", range.startSeconds, nullptr);
    tree.setProperty(prefix + "End", range.endSeconds, nullptr);
    tree.setProperty(prefix + "Confidence", range.confidence, nullptr);
}

TimeRange getRange(const juce::ValueTree& tree, const juce::String& prefix, const juce::String& label)
{
    return { static_cast<double>(tree.getProperty(prefix + "Start", 0.0)),
             static_cast<double>(tree.getProperty(prefix + "End", 0.0)),
             static_cast<float>(tree.getProperty(prefix + "Confidence", 0.0)), label };
}
}

juce::ValueTree toValueTree(const AnalysisResult& result)
{
    juce::ValueTree tree("AnalysisResult");
    tree.setProperty("valid", result.valid, nullptr);
    tree.setProperty("version", result.analysisVersion, nullptr);
    tree.setProperty("path", result.metadata.filePath, nullptr);
    tree.setProperty("name", result.metadata.fileName, nullptr);
    tree.setProperty("format", result.metadata.format, nullptr);
    tree.setProperty("duration", result.metadata.durationSeconds, nullptr);
    tree.setProperty("sourceRate", result.metadata.sourceSampleRate, nullptr);
    tree.setProperty("analysisRate", result.metadata.analysisSampleRate, nullptr);
    tree.setProperty("bitDepth", result.metadata.bitDepth, nullptr);
    tree.setProperty("channels", result.metadata.channels, nullptr);
    tree.setProperty("frames", static_cast<juce::int64>(result.metadata.totalFrames), nullptr);
    tree.setProperty("bpm", result.tempo.bpm, nullptr);
    tree.setProperty("tempoConfidence", result.tempo.confidence, nullptr);
    tree.setProperty("firstBeat", result.tempo.firstBeatSeconds, nullptr);
    tree.setProperty("downbeat", result.tempo.downbeatSeconds, nullptr);
    tree.setProperty("downbeatConfidence", result.tempo.downbeatConfidence, nullptr);
    tree.setProperty("tempoManual", result.tempo.manuallyCorrected, nullptr);
    juce::String candidateText;
    for (const auto candidate : result.tempo.candidates) candidateText += juce::String(candidate, 4) + ";";
    tree.setProperty("tempoCandidates", candidateText, nullptr);
    tree.setProperty("keyPc", result.key.tonicPitchClass, nullptr);
    tree.setProperty("keyMinor", result.key.minor, nullptr);
    tree.setProperty("keyConfidence", result.key.confidence, nullptr);
    tree.setProperty("keyManual", result.key.manuallyCorrected, nullptr);
    tree.setProperty("lufs", result.loudness.integratedLufs, nullptr);
    tree.setProperty("rms", result.loudness.rmsDbfs, nullptr);
    tree.setProperty("peak", result.loudness.peakDbfs, nullptr);
    tree.setProperty("crest", result.loudness.crestFactorDb, nullptr);
    tree.setProperty("dynamicRange", result.loudness.dynamicRangeDb, nullptr);
    tree.setProperty("clipped", static_cast<juce::int64>(result.loudness.clippedSamples), nullptr);
    tree.setProperty("excessivePeak", result.loudness.excessivePeak, nullptr);
    tree.setProperty("energyRating", result.energy.rating, nullptr);
    setRange(tree, "highest", result.energy.highest);
    setRange(tree, "lowest", result.energy.lowest);
    for (size_t i = 0; i < result.spectral.bandEnergy.size(); ++i)
        tree.setProperty("band" + juce::String(i), result.spectral.bandEnergy[i], nullptr);
    tree.setProperty("centroid", result.spectral.centroidHz, nullptr);
    tree.setProperty("rolloff", result.spectral.rolloffHz, nullptr);
    tree.setProperty("lowEnd", result.spectral.lowEndBalance, nullptr);
    tree.setProperty("brightness", result.spectral.brightness, nullptr);
    tree.setProperty("mono", result.stereo.isMono, nullptr);
    tree.setProperty("balance", result.stereo.leftRightBalance, nullptr);
    tree.setProperty("width", result.stereo.width, nullptr);
    tree.setProperty("correlation", result.stereo.correlation, nullptr);
    for (size_t i = 0; i < result.stereo.bandWidth.size(); ++i)
        tree.setProperty("widthBand" + juce::String(i), result.stereo.bandWidth[i], nullptr);
    tree.setProperty("onsetDensity", result.rhythm.onsetDensityPerSecond, nullptr);
    tree.setProperty("transientDensity", result.rhythm.transientDensity, nullptr);
    tree.setProperty("kickPulse", result.rhythm.kickPulseStrength, nullptr);
    tree.setProperty("vocal", result.content.vocalLikelihood, nullptr);
    tree.setProperty("drums", result.content.drumActivity, nullptr);
    tree.setProperty("bass", result.content.bassActivity, nullptr);
    tree.setProperty("harmonic", result.content.harmonicActivity, nullptr);
    setRange(tree, "mixIn", result.remix.mixIn);
    setRange(tree, "mixOut", result.remix.mixOut);
    setRange(tree, "hook", result.remix.likelyHook);
    tree.setProperty("introBars", result.remix.introBars, nullptr);
    tree.setProperty("outroBars", result.remix.outroBars, nullptr);
    tree.setProperty("waveMin", encodeFloats(result.waveformMin), nullptr);
    tree.setProperty("waveMax", encodeFloats(result.waveformMax), nullptr);

    juce::ValueTree energyTree("Energy");
    for (const auto& point : result.energy.timeline)
    {
        juce::ValueTree child("Point");
        child.setProperty("t", point.timeSeconds, nullptr);
        child.setProperty("v", point.value, nullptr);
        child.setProperty("b", point.bassActivity, nullptr);
        child.setProperty("x", point.transientActivity, nullptr);
        child.setProperty("h", point.brightness, nullptr);
        energyTree.addChild(child, -1, nullptr);
    }
    tree.addChild(energyTree, -1, nullptr);

    juce::ValueTree sectionTree("Sections");
    for (const auto& section : result.sections)
    {
        juce::ValueTree child("Section");
        child.setProperty("id", section.id, nullptr);
        child.setProperty("start", section.startSeconds, nullptr);
        child.setProperty("end", section.endSeconds, nullptr);
        child.setProperty("label", section.label, nullptr);
        child.setProperty("confidence", section.confidence, nullptr);
        child.setProperty("heuristic", section.semanticLabelIsHeuristic, nullptr);
        sectionTree.addChild(child, -1, nullptr);
    }
    tree.addChild(sectionTree, -1, nullptr);

    juce::ValueTree phraseTree("Phrases");
    for (const auto& phrase : result.phrases)
    {
        juce::ValueTree child("Phrase");
        child.setProperty("start", phrase.startSeconds, nullptr);
        child.setProperty("bars", phrase.bars, nullptr);
        child.setProperty("confidence", phrase.confidence, nullptr);
        phraseTree.addChild(child, -1, nullptr);
    }
    tree.addChild(phraseTree, -1, nullptr);

    // Content regions feed the DJ tab and are re-used by RemixAnalyzer when a
    // manual BPM/downbeat correction re-derives the mix points, so they have to
    // survive a project reload.
    juce::ValueTree contentTree("ContentRegions");
    const auto addRegions = [&contentTree](const std::vector<TimeRange>& ranges, const char* type)
    {
        for (const auto& range : ranges)
        {
            juce::ValueTree child("Region");
            child.setProperty("type", type, nullptr);
            child.setProperty("start", range.startSeconds, nullptr);
            child.setProperty("end", range.endSeconds, nullptr);
            child.setProperty("confidence", range.confidence, nullptr);
            contentTree.addChild(child, -1, nullptr);
        }
    };
    addRegions(result.content.likelyVocalRegions, "vocal");
    addRegions(result.content.likelyInstrumentalRegions, "instrumental");
    tree.addChild(contentTree, -1, nullptr);

    juce::ValueTree warningTree("Warnings");
    for (const auto& warning : result.warnings)
    {
        juce::ValueTree child("Warning");
        child.setProperty("text", warning, nullptr);
        warningTree.addChild(child, -1, nullptr);
    }
    tree.addChild(warningTree, -1, nullptr);
    return tree;
}

AnalysisResult fromValueTree(const juce::ValueTree& tree)
{
    AnalysisResult result;
    if (!tree.isValid() || !tree.hasType("AnalysisResult")) return result;
    result.valid = tree.getProperty("valid", false);
    result.analysisVersion = tree.getProperty("version", "1.0.0").toString();
    result.metadata.filePath = tree.getProperty("path").toString();
    result.metadata.fileName = tree.getProperty("name").toString();
    result.metadata.format = tree.getProperty("format").toString();
    result.metadata.durationSeconds = tree.getProperty("duration", 0.0);
    result.metadata.sourceSampleRate = tree.getProperty("sourceRate", 0.0);
    result.metadata.analysisSampleRate = tree.getProperty("analysisRate", 0.0);
    result.metadata.bitDepth = static_cast<int>(tree.getProperty("bitDepth", 0));
    result.metadata.channels = static_cast<int>(tree.getProperty("channels", 0));
    result.metadata.totalFrames = static_cast<int64_t>(static_cast<juce::int64>(tree.getProperty("frames", 0)));
    result.tempo.bpm = tree.getProperty("bpm", 0.0);
    result.tempo.confidence = tree.getProperty("tempoConfidence", 0.0);
    result.tempo.firstBeatSeconds = tree.getProperty("firstBeat", 0.0);
    result.tempo.downbeatSeconds = tree.getProperty("downbeat", 0.0);
    result.tempo.downbeatConfidence = tree.getProperty("downbeatConfidence", 0.0);
    result.tempo.manuallyCorrected = tree.getProperty("tempoManual", false);
    juce::StringArray candidates;
    candidates.addTokens(tree.getProperty("tempoCandidates").toString(), ";", "");
    for (const auto& candidate : candidates) if (candidate.isNotEmpty()) result.tempo.candidates.push_back(candidate.getDoubleValue());
    result.key.tonicPitchClass = static_cast<int>(tree.getProperty("keyPc", -1));
    result.key.minor = tree.getProperty("keyMinor", false);
    result.key.confidence = tree.getProperty("keyConfidence", 0.0);
    result.key.manuallyCorrected = tree.getProperty("keyManual", false);
    result.key.name = Camelot::keyName(result.key.tonicPitchClass, result.key.minor);
    result.key.camelot = Camelot::fromPitchClass(result.key.tonicPitchClass, result.key.minor);
    result.key.relativeKey = Camelot::relativeKeyName(result.key.tonicPitchClass, result.key.minor);
    result.loudness.integratedLufs = tree.getProperty("lufs", -100.0);
    result.loudness.rmsDbfs = tree.getProperty("rms", -100.0);
    result.loudness.peakDbfs = tree.getProperty("peak", -100.0);
    result.loudness.crestFactorDb = tree.getProperty("crest", 0.0);
    result.loudness.dynamicRangeDb = tree.getProperty("dynamicRange", 0.0);
    result.loudness.clippedSamples = static_cast<int64_t>(static_cast<juce::int64>(tree.getProperty("clipped", 0)));
    result.loudness.excessivePeak = tree.getProperty("excessivePeak", false);
    result.energy.rating = tree.getProperty("energyRating", 0.0);
    result.energy.highest = getRange(tree, "highest", "Highest energy");
    result.energy.lowest = getRange(tree, "lowest", "Lowest energy");
    for (size_t i = 0; i < result.spectral.bandEnergy.size(); ++i)
        result.spectral.bandEnergy[i] = tree.getProperty("band" + juce::String(i), 0.0);
    result.spectral.centroidHz = tree.getProperty("centroid", 0.0);
    result.spectral.rolloffHz = tree.getProperty("rolloff", 0.0);
    result.spectral.lowEndBalance = tree.getProperty("lowEnd", 0.0);
    result.spectral.brightness = tree.getProperty("brightness", 0.0);
    result.stereo.isMono = tree.getProperty("mono", true);
    result.stereo.leftRightBalance = tree.getProperty("balance", 0.0);
    result.stereo.width = tree.getProperty("width", 0.0);
    result.stereo.correlation = tree.getProperty("correlation", 1.0);
    for (size_t i = 0; i < result.stereo.bandWidth.size(); ++i)
        result.stereo.bandWidth[i] = tree.getProperty("widthBand" + juce::String(i), 0.0);
    result.stereo.monoCompatibility = result.stereo.isMono ? "Mono source" : result.stereo.correlation > 0.35f ? "Good" : result.stereo.correlation > 0.0f ? "Check in mono" : "Phase risk";
    result.rhythm.onsetDensityPerSecond = tree.getProperty("onsetDensity", 0.0);
    result.rhythm.transientDensity = tree.getProperty("transientDensity", 0.0);
    result.rhythm.kickPulseStrength = tree.getProperty("kickPulse", 0.0);
    result.content.vocalLikelihood = tree.getProperty("vocal", 0.0);
    result.content.drumActivity = tree.getProperty("drums", 0.0);
    result.content.bassActivity = tree.getProperty("bass", 0.0);
    result.content.harmonicActivity = tree.getProperty("harmonic", 0.0);
    result.remix.mixIn = getRange(tree, "mixIn", "Likely clean mix-in");
    result.remix.mixOut = getRange(tree, "mixOut", "Likely clean mix-out");
    result.remix.likelyHook = getRange(tree, "hook", "Likely hook / high-interest");
    result.remix.introBars = static_cast<int>(tree.getProperty("introBars", 0));
    result.remix.outroBars = static_cast<int>(tree.getProperty("outroBars", 0));
    result.waveformMin = decodeFloats(tree.getProperty("waveMin").toString());
    result.waveformMax = decodeFloats(tree.getProperty("waveMax").toString());

    const auto energyTree = tree.getChildWithName("Energy");
    for (const auto& point : energyTree)
        result.energy.timeline.push_back({ point.getProperty("t", 0.0), static_cast<float>(point.getProperty("v", 0.0)), static_cast<float>(point.getProperty("b", 0.0)), static_cast<float>(point.getProperty("x", 0.0)), static_cast<float>(point.getProperty("h", 0.0)) });
    const auto sections = tree.getChildWithName("Sections");
    for (const auto& section : sections)
        result.sections.push_back({ static_cast<int>(section.getProperty("id", 0)), section.getProperty("start", 0.0), section.getProperty("end", 0.0), section.getProperty("label").toString(), static_cast<float>(section.getProperty("confidence", 0.0)), static_cast<bool>(section.getProperty("heuristic", true)) });
    const auto phrases = tree.getChildWithName("Phrases");
    for (const auto& phrase : phrases)
        result.phrases.push_back({ phrase.getProperty("start", 0.0), static_cast<int>(phrase.getProperty("bars", 0)), static_cast<float>(phrase.getProperty("confidence", 0.0)) });
    const auto contentRegions = tree.getChildWithName("ContentRegions");
    for (const auto& region : contentRegions)
    {
        const auto vocal = region.getProperty("type").toString() == "vocal";
        TimeRange range { region.getProperty("start", 0.0),
                          region.getProperty("end", 0.0),
                          static_cast<float>(region.getProperty("confidence", 0.0)),
                          vocal ? "Vocal likelihood" : "Low-vocal likelihood" };
        (vocal ? result.content.likelyVocalRegions : result.content.likelyInstrumentalRegions).push_back(range);
    }

    const auto warnings = tree.getChildWithName("Warnings");
    for (const auto& warning : warnings) result.warnings.add(warning.getProperty("text").toString());

    const auto beatSeconds = result.tempo.bpm > 0.0 ? 60.0 / result.tempo.bpm : 0.0;
    if (beatSeconds > 0.0)
        for (double beat = result.tempo.firstBeatSeconds; beat < result.metadata.durationSeconds; beat += beatSeconds) result.tempo.beatsSeconds.push_back(beat);
    for (const auto& phrase : result.phrases) result.remix.usefulPhraseStarts.push_back(phrase.startSeconds);
    return result;
}
}
