#include <JuceHeader.h>
#include "../src/analysis/AnalysisEngine.h"
#include "../src/analysis/AudioFileLoader.h"
#include "../src/analysis/ContentAnalyzer.h"
#include "../src/analysis/EnergyAnalyzer.h"
#include "../src/analysis/KeyAnalyzer.h"
#include "../src/analysis/LoudnessAnalyzer.h"
#include "../src/analysis/RemixAnalyzer.h"
#include "../src/analysis/SpectralAnalyzer.h"
#include "../src/analysis/StereoAnalyzer.h"
#include "../src/analysis/StructureAnalyzer.h"
#include "../src/analysis/TempoAnalyzer.h"
#include "../src/utility/AudioUtils.h"
#include "../src/utility/Camelot.h"
#include "../src/utility/Formatting.h"
#include "../src/utility/Glyphs.h"
#include "../src/utility/MathUtils.h"
#include "../src/utility/Serialization.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>

namespace
{
int failures = 0;

void expect(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

// Same as expect(), but reports the offending value so a failure is diagnosable
// from the CI log without re-running under a debugger.
void expectClose(double actual, double expected, double tolerance, const char* message)
{
    if (std::abs(actual - expected) > tolerance)
    {
        std::cerr << "FAIL: " << message << " (got " << actual
                  << ", expected " << expected << " +/- " << tolerance << ")\n";
        ++failures;
    }
}

void testCamelotAndFormatting()
{
    using namespace trackanalyzer;
    expect(Camelot::fromPitchClass(7, true) == "6A", "G minor maps to 6A");
    expect(Camelot::fromPitchClass(10, false) == "6B", "Bb major maps to 6B");
    expect(Camelot::relativeKeyName(7, true) == "Bb Major", "G minor relative key is Bb major");
    int pc = -1; bool minor = false;
    expect(Camelot::parseKeyName("F# Minor", pc, minor) && pc == 6 && minor, "key parser handles F# minor");
    expect(Formatting::time(65.432, true) == "1:05.432", "millisecond time formatting");
    expect(Formatting::time(3661.0) == "1:01:01", "hour time formatting");
    expect(Formatting::time(65.9996, true) == "1:06.000", "millisecond rounding carries into seconds");
    expect(Formatting::time(65.9996) == "1:05", "whole-second formatting truncates rather than rounds");
    expect(Formatting::confidence(0.9f) == "High" && Formatting::confidence(0.5f) == "Medium"
               && Formatting::confidence(0.1f) == "Low", "confidence categories");

    // juce::String(x, 0) keeps full precision instead of rounding, which leaked
    // values like "38.9738%" and "88.0405 / 100" into the UI.
    expect(Formatting::percent(0.389738f) == "39%", "percent with no decimals rounds to a whole number");
    expect(Formatting::percent(0.0416745f) == "4%", "small percentages round rather than expand");
    expect(Formatting::percent(0.389738f, 1) == "39.0%", "percent honours an explicit decimal count");
    expect(Formatting::rating(88.0405f) == "88 / 100", "energy rating is a whole number out of 100");
    expect(Formatting::hertz(344.531) == "345 Hz", "frequencies below 10 kHz are whole hertz");
    expect(Formatting::hertz(12480.0) == "12.5 kHz", "frequencies from 10 kHz up switch to kHz");
    expect(Formatting::decibels(-18.63) == "-18.6 dB", "decibels keep one decimal");
}

// juce::String(const char*) decodes its argument as ASCII/Latin-1, NOT as UTF-8
// - JUCE requires CharPointer_UTF8 for anything above U+007F. Writing "—"
// directly in a literal therefore yields three junk code points and the UI
// renders mojibake, which is what the summary cards used to show instead of an
// em dash. Every typographic character now comes from Glyphs.
void testTypographicGlyphs()
{
    using namespace trackanalyzer;
    expect(Glyphs::emDash().length() == 1 && Glyphs::emDash()[0] == 0x2014, "em dash is one code point");
    expect(Glyphs::enDash().length() == 1 && Glyphs::enDash()[0] == 0x2013, "en dash is one code point");
    expect(Glyphs::bullet().length() == 1 && Glyphs::bullet()[0] == 0x2022, "bullet is one code point");
    expect(Glyphs::middleDot().length() == 1 && Glyphs::middleDot()[0] == 0x00B7, "middle dot is one code point");
    expect(Glyphs::ellipsis().length() == 1 && Glyphs::ellipsis()[0] == 0x2026, "ellipsis is one code point");
    expect(Glyphs::rangeSeparator().length() == 3, "the range separator is a spaced en dash");
    expect(Glyphs::dotSeparator().length() == 7, "the metadata separator is a spaced middle dot");

    // The exact values the UI shows before an analysis has run. These are the
    // ones that regressed, so assert on them and not just on the constants.
    expect(Camelot::fromPitchClass(-1, false).length() == 1, "the 'no Camelot code' placeholder is one character");
    const KeyResult unknownKey;
    expect(unknownKey.camelot.length() == 1 && unknownKey.relativeKey.length() == 1,
           "default key placeholders are one character");

    // A whole formatted line must contain no stray Latin-1 artefacts. U+00E2
    // ('â') is the first byte of every mis-decoded UTF-8 sequence used here.
    AudioFileLoader loader;
    const auto summary = loader.getSupportedFormatSummary();
    expect(summary.isNotEmpty() && summary.containsIgnoreCase("WAV"), "the format summary lists WAV");
    expect(! summary.containsChar(juce::juce_wchar(0x00E2)), "the format summary is free of mojibake");
    expect(summary.contains(Glyphs::bullet()), "the format summary is bullet separated");
}

// Guards the cross-platform assumptions that actually bit us, rather than
// re-testing the standard library.
void testCrossPlatformBehaviour()
{
    using namespace trackanalyzer;

    // 1. size_t width. The macOS build broke because juce::jmin<size_t> forces
    //    instantiation of SIMDRegister<size_t>, and on macOS size_t
    //    ('unsigned long') is a different type from uint64_t ('unsigned long
    //    long'), so no SIMDNativeOps specialisation exists. Windows and Linux
    //    both have size_t == uint64_t, which is why neither caught it. The code
    //    now uses std::min/std::max throughout; this asserts the arithmetic
    //    those calls guard still behaves at the boundaries.
    expect(sizeof(std::size_t) == 8, "64-bit build");
    expect(std::min(static_cast<std::size_t>(12), static_cast<std::size_t>(0)) == 0,
           "clamping a count to zero elements yields zero");
    expect(std::max(static_cast<std::size_t>(2), static_cast<std::size_t>(0)) == 2,
           "a minimum span of two windows is enforced");

    // 2. Empty input must not underflow through the size_t guards.
    juce::AudioBuffer<float> empty;
    expect(AudioUtils::bufferRms(empty) < 1.0e-12, "RMS of an empty buffer is zero, not a division by zero");
    int64_t clipped = -1;
    expect(AudioUtils::samplePeak(empty, clipped) < 1.0e-12 && clipped == 0, "peak of an empty buffer is safe");

    // 3. Requesting more waveform points than there are samples must not read
    //    out of range - the index arithmetic there is all size_t/int64_t.
    juce::AudioBuffer<float> tiny(1, 3);
    tiny.setSample(0, 0, 0.5f); tiny.setSample(0, 1, -0.25f); tiny.setSample(0, 2, 0.75f);
    const auto oversampled = AudioUtils::makeWaveform(tiny, 64, true);
    expect(oversampled.size() == 64, "waveform honours the point count even when it exceeds the sample count");
    expect(*std::max_element(oversampled.begin(), oversampled.end()) <= 0.75f + 1.0e-6f,
           "oversampled waveform stays within the source range");

    // 4. Path handling must never assume a separator. Windows uses '\', macOS
    //    and Linux use '/', so paths are only ever composed through juce::File.
    const auto root = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const auto nested = root.getChildFile("track-analyzer-portability").getChildFile("song.wav");
    expect(nested.getFileName() == "song.wav", "a composed path round-trips its file name");
    expect(nested.getParentDirectory().getFileName() == "track-analyzer-portability",
           "a composed path round-trips its parent directory");
    expect(nested.getFileExtension() == ".wav", "a composed path round-trips its extension");
    expect(! nested.getFullPathName().contains("//") && ! nested.getFullPathName().contains("\\\\"),
           "composed paths contain no doubled separators");

    // 5. A stored path from another platform must survive serialization intact,
    //    because a project can be saved on Windows and reopened on macOS.
    AnalysisResult source;
    source.valid = true;
    source.metadata.filePath = "/Users/dj/Music/Tracks/song.wav";
    source.metadata.fileName = "song.wav";
    const auto restored = Serialization::fromValueTree(Serialization::toValueTree(source));
    expect(restored.metadata.filePath == source.metadata.filePath,
           "a POSIX source path survives a save/reload cycle unchanged");

    // 6. Numeric formatting must not pick up a locale decimal comma.
    expect(Formatting::decibels(-18.63).contains("."), "decimal separator is a point, not a comma");
    expect(! Formatting::percent(0.5f).contains(","), "percentages contain no locale separator");
}

void testCamelotWheel()
{
    using namespace trackanalyzer;
    const auto names = Camelot::allKeyNames();
    expect(names.size() == 24, "24 key names are offered for manual correction");

    juce::StringArray codes;
    for (bool minor : { false, true })
        for (int pc = 0; pc < 12; ++pc)
        {
            const auto code = Camelot::fromPitchClass(pc, minor);
            expect(! codes.contains(code), "Camelot codes are unique across all 24 keys");
            codes.add(code);

            // A key and its relative share the wheel number and swap letter.
            const auto relativeMinor = ! minor;
            const auto relativePc = minor ? (pc + 3) % 12 : (pc + 9) % 12;
            const auto relativeCode = Camelot::fromPitchClass(relativePc, relativeMinor);
            expect(code.dropLastCharacters(1) == relativeCode.dropLastCharacters(1),
                   "relative major/minor share a Camelot number");
            expect(Camelot::relativeKeyName(pc, minor) == Camelot::keyName(relativePc, relativeMinor),
                   "relative key name matches the wheel");
        }

    // Every name the UI offers must parse back to the pitch class it came from.
    for (int index = 0; index < names.size(); ++index)
    {
        int pc = -1;
        bool minor = false;
        const auto expectedPc = index % 12;
        const auto expectedMinor = index >= 12;
        expect(Camelot::parseKeyName(names[index], pc, minor) && pc == expectedPc && minor == expectedMinor,
               "manual key entry round-trips");
    }

    int pc = -1;
    bool minor = false;
    expect(Camelot::parseKeyName("Am", pc, minor) && pc == 9 && minor, "shorthand 'Am' parses as A minor");
    expect(Camelot::parseKeyName("D#", pc, minor) && pc == 3 && ! minor, "enharmonic D# parses as Eb");
    expect(! Camelot::parseKeyName("H Minor", pc, minor), "an unknown root is rejected");
    expect(Camelot::keyName(-1, false) == "Unknown" && ! codes.contains(Camelot::fromPitchClass(-1, false)),
           "an undetected key yields no key name or Camelot code");
}

void testSection()
{
    trackanalyzer::Section section { 1, 4.0, 12.0, "Verse", 0.5f, true };
    expect(std::abs(section.durationSeconds() - 8.0) < 1.0e-9, "section duration");
    expect(section.contains(4.0) && section.contains(11.999) && !section.contains(12.0), "section containment uses half-open range");
}

void testTempoCandidatesAndClickTrack()
{
    using namespace trackanalyzer;
    const std::vector<std::pair<double, float>> candidates { { 60.0, 0.71f }, { 120.0, 0.70f }, { 180.0, 0.52f } };
    expect(std::abs(TempoAnalyzer::selectMusicalCandidate(candidates) - 120.0) < 0.01, "candidate selector avoids plausible half-time error");

    constexpr double sampleRate = 22050.0;
    constexpr double duration = 24.0;
    juce::AudioBuffer<float> clicks(1, static_cast<int>(sampleRate * duration));
    clicks.clear();
    for (double beat = 0.0; beat < duration; beat += 0.5)
    {
        const auto start = static_cast<int>(beat * sampleRate);
        for (int i = 0; i < 180 && start + i < clicks.getNumSamples(); ++i)
            clicks.setSample(0, start + i, static_cast<float>(0.9 * std::exp(-i / 35.0)));
    }
    const auto result = TempoAnalyzer().analyze(clicks, sampleRate);
    // Sub-frame peak interpolation should land this well inside a single lag
    // step, which at 120 BPM and ~200 fps is about 1.2 BPM wide.
    expectClose(result.bpm, 120.0, 0.4, "120 BPM click track detection");
    expect(result.beatsSeconds.size() >= 44, "click track produces beat grid");
    expect(result.candidates.size() == 3, "half and double time candidates are offered");
    expect(std::abs(result.candidates[0] - result.bpm * 0.5) < 1.0e-9
               && std::abs(result.candidates[2] - result.bpm * 2.0) < 1.0e-9,
           "candidates are the half/double of the reported BPM");
}

void testKeyTriad()
{
    using namespace trackanalyzer;
    constexpr double sampleRate = 22050.0;
    juce::AudioBuffer<float> audio(1, static_cast<int>(sampleRate * 12.0));
    constexpr std::array<double, 3> frequencies { 261.6256, 329.6276, 391.9954 };
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        double sample = 0.0;
        for (auto frequency : frequencies) sample += std::sin(juce::MathConstants<double>::twoPi * frequency * i / sampleRate);
        audio.setSample(0, i, static_cast<float>(sample / 4.0));
    }
    const auto key = KeyAnalyzer().analyze(audio, sampleRate);
    expect(key.tonicPitchClass == 0 && !key.minor, "C major triad key estimate");
    expect(key.camelot == "8B", "C major Camelot output");
}

void testLevelsAndStereo()
{
    using namespace trackanalyzer;
    constexpr double sampleRate = 48000.0;
    juce::AudioBuffer<float> sine(2, static_cast<int>(sampleRate * 3.0));
    for (int i = 0; i < sine.getNumSamples(); ++i)
    {
        const auto value = static_cast<float>(0.5 * std::sin(juce::MathConstants<double>::twoPi * 1000.0 * i / sampleRate));
        sine.setSample(0, i, value); sine.setSample(1, i, value);
    }
    int64_t clipped = 0;
    expect(std::abs(AudioUtils::safeDecibels(AudioUtils::samplePeak(sine, clipped)) + 6.0206) < 0.05, "sample peak measurement");
    expect(std::abs(AudioUtils::safeDecibels(AudioUtils::bufferRms(sine)) + 9.0309) < 0.05, "RMS measurement");
    const auto loudness = LoudnessAnalyzer().analyze(sine, sampleRate);
    expect(std::abs(loudness.peakDbfs + 6.0206) < 0.05 && loudness.clippedSamples == 0, "loudness analyzer peak and clipping");
    const auto stereo = StereoAnalyzer().analyze(sine, sampleRate);
    expect(stereo.correlation > 0.999f && stereo.width < 0.01f, "identical stereo correlation and width");
    for (int i = 0; i < sine.getNumSamples(); ++i) sine.setSample(1, i, -sine.getSample(0, i));
    const auto anti = StereoAnalyzer().analyze(sine, sampleRate);
    expect(anti.correlation < -0.999f && anti.width > 0.99f, "anti-phase stereo detection");
}

void testSerializationAndEdges()
{
    using namespace trackanalyzer;
    AnalysisResult source;
    source.valid = true;
    source.metadata.fileName = "example.wav";
    source.metadata.durationSeconds = 123.5;
    source.metadata.totalFrames = 5'445'350;
    source.tempo.bpm = 126.04;
    source.key.tonicPitchClass = 7; source.key.minor = true;
    source.waveformMin = { -0.5f, -0.25f }; source.waveformMax = { 0.4f, 0.8f };
    source.tempo.firstBeatSeconds = 0.25;
    source.tempo.candidates = { 63.02, 126.04, 252.08 };
    source.sections.push_back({ 1, 0.0, 31.0, "Intro", 1.0f, false });
    source.phrases.push_back({ 0.0, 8, 0.6f });
    source.phrases.push_back({ 15.238, 8, 0.6f });
    source.energy.timeline.push_back({ 0.0, 0.25f, 0.1f, 0.2f, 0.3f });
    source.content.likelyVocalRegions.push_back({ 20.0, 45.0, 0.62f, "Vocal likelihood" });
    source.content.likelyInstrumentalRegions.push_back({ 0.0, 20.0, 0.71f, "Low-vocal likelihood" });
    source.warnings.add("Section names, downbeat, content activity, hook, and mix-point outputs are heuristic estimates.");

    const auto restored = Serialization::fromValueTree(Serialization::toValueTree(source));
    expect(restored.valid && restored.metadata.fileName == source.metadata.fileName, "result serialization metadata");
    expect(std::abs(restored.tempo.bpm - 126.04) < 1.0e-8, "result serialization tempo");
    expect(restored.tempo.candidates.size() == 3 && std::abs(restored.tempo.candidates[2] - 252.08) < 1.0e-4,
           "result serialization tempo candidates");
    expect(restored.sections.size() == 1 && restored.sections[0].label == "Intro", "result serialization sections");
    expect(! restored.sections[0].semanticLabelIsHeuristic, "a user-renamed section stays marked as user-supplied");
    expect(restored.phrases.size() == 2, "result serialization phrases");
    expect(restored.waveformMax.size() == 2 && std::abs(restored.waveformMax[1] - 0.8f) < 1.0e-6f, "result serialization waveform");
    expect(restored.warnings.size() == 1, "result serialization warnings");
    expect(restored.key.camelot == "6A" && restored.key.name == "G Minor", "key display fields are rebuilt on restore");
    expect(restored.content.likelyVocalRegions.size() == 1 && restored.content.likelyInstrumentalRegions.size() == 1,
           "content regions survive a project reload");
    expect(std::abs(restored.content.likelyInstrumentalRegions[0].endSeconds - 20.0) < 1.0e-9,
           "content region bounds survive a project reload");
    expect(restored.remix.usefulPhraseStarts.size() == 2, "phrase cue points are rebuilt on restore");
    expect(! restored.tempo.beatsSeconds.empty(), "the beat grid is rebuilt on restore rather than stored");

    // A DAW project written before this feature existed, or a corrupted node,
    // must restore as "no result" instead of throwing or producing junk.
    expect(! Serialization::fromValueTree({}).valid, "an invalid state tree restores as no result");
    expect(! Serialization::fromValueTree(juce::ValueTree("SomethingElse")).valid, "a foreign state tree is ignored");

    juce::AudioBuffer<float> empty;
    expect(std::abs(TempoAnalyzer().analyze(empty, 44100.0).bpm) < 1.0e-12, "empty tempo input is safe");
    expect(KeyAnalyzer().analyze(empty, 44100.0).tonicPitchClass == -1, "empty key input is safe");
    expect(LoudnessAnalyzer().analyze(empty, 44100.0).clippedSamples == 0, "empty loudness input is safe");
    expect(EnergyAnalyzer().analyze(empty, 44100.0).timeline.empty(), "empty energy input is safe");
    expect(SpectralAnalyzer().analyze(empty, 44100.0).centroidHz < 1.0e-12, "empty spectral input is safe");

    // Shorter than a single analysis window: must return safely, not crash.
    juce::AudioBuffer<float> tiny(1, 64);
    tiny.clear();
    expect(std::abs(TempoAnalyzer().analyze(tiny, 44100.0).bpm) < 1.0e-12, "very short input is safe");
    expect(KeyAnalyzer().analyze(tiny, 44100.0).tonicPitchClass == -1, "very short key input is safe");
}

// Writes a WAV containing a fixed-frequency sine on every channel and returns the file.
juce::File writeTestWav(const juce::String& name, double sampleRate, int channels,
                        int bitDepth, double seconds, double frequency, float amplitude)
{
    const auto file = juce::File::createTempFile(name);
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream(file.createOutputStream().release());
    const auto options = juce::AudioFormatWriterOptions{}
                             .withSampleRate(sampleRate)
                             .withNumChannels(channels)
                             .withBitsPerSample(bitDepth);
    auto writer = format.createWriterFor(stream, options);
    if (writer == nullptr) return {};

    juce::AudioBuffer<float> audio(channels, static_cast<int>(sampleRate * seconds));
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const auto value = static_cast<float>(amplitude * std::sin(juce::MathConstants<double>::twoPi * frequency * i / sampleRate));
        for (int channel = 0; channel < channels; ++channel) audio.setSample(channel, i, value);
    }
    writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
    return file;
}

void testAudioFileRoundTrip()
{
    using namespace trackanalyzer;
    constexpr double sampleRate = 48000.0;
    const auto file = writeTestWav("track-analyzer-test.wav", sampleRate, 2, 24, 1.0, 440.0, 0.3f);
    expect(file.existsAsFile(), "create temporary WAV writer");

    AudioFileLoader loader;
    expect(loader.isSupported(file), "loader reports WAV as supported");
    expect(loader.getWildcardFilter().containsIgnoreCase("*.wav"), "chooser filter advertises WAV");

    LoadedAudio loaded;
    const auto loadResult = loader.load(file, {}, loaded);
    expect(loadResult.wasOk(), "WAV loader round trip");
    expect(loaded.metadata.channels == 2 && loaded.metadata.bitDepth == 24, "WAV metadata inspection");
    expect(loaded.metadata.format.containsIgnoreCase("WAV"), "WAV format name is reported");
    expect(std::abs(loaded.metadata.durationSeconds - 1.0) < 0.01 && loaded.samples.getNumSamples() > 44000, "WAV duration and decoded samples");

    // The decoder is resampled to the analysis rate, but level must survive it.
    int64_t clipped = 0;
    expect(std::abs(AudioUtils::safeDecibels(AudioUtils::samplePeak(loaded.samples, clipped)) + 10.4576) < 0.6,
           "decoded WAV retains its level through resampling");
    expect(clipped == 0, "a -10 dBFS sine reports no clipped samples");

    // A mono file must be reported as mono, not as a zero-width stereo file.
    const auto monoFile = writeTestWav("track-analyzer-mono.wav", 44100.0, 1, 16, 0.5, 220.0, 0.25f);
    LoadedAudio mono;
    expect(loader.load(monoFile, {}, mono).wasOk() && mono.metadata.channels == 1, "mono WAV loads as one channel");
    expect(StereoAnalyzer().analyze(mono.samples, mono.metadata.analysisSampleRate).isMono,
           "mono source is flagged rather than given a fake width");
    monoFile.deleteFile();

    file.deleteFile();
}

void testDecodeFailuresAreHandled()
{
    using namespace trackanalyzer;
    AudioFileLoader loader;
    AudioMetadata metadata;

    const auto missing = juce::File::getSpecialLocation(juce::File::tempDirectory)
                             .getChildFile("track-analyzer-does-not-exist.wav");
    expect(loader.inspect(missing, metadata).failed(), "a missing file fails cleanly");
    expect(! loader.isSupported(missing), "a missing file is not reported as supported");

    // A file with an audio extension but garbage content must produce an error,
    // not a crash and not a bogus result.
    const auto corrupt = juce::File::createTempFile("track-analyzer-corrupt.wav");
    corrupt.replaceWithText("this is definitely not RIFF/WAVE data");
    const auto corruptResult = loader.inspect(corrupt, metadata);
    expect(corruptResult.failed() && corruptResult.getErrorMessage().isNotEmpty(),
           "a corrupt file yields an error message");
    LoadedAudio loaded;
    expect(loader.load(corrupt, {}, loaded).failed(), "loading a corrupt file fails cleanly");
    corrupt.deleteFile();

    const auto unsupported = juce::File::createTempFile("track-analyzer-unsupported.txt");
    unsupported.replaceWithText("plain text");
    expect(! loader.isSupported(unsupported), "an unsupported extension is rejected");
    unsupported.deleteFile();
}

void testWaveformDownsampling()
{
    using namespace trackanalyzer;
    juce::AudioBuffer<float> audio(1, 1000);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        audio.setSample(0, i, i < 500 ? 0.8f : -0.6f);

    const auto maxima = AudioUtils::makeWaveform(audio, 10, true);
    const auto minima = AudioUtils::makeWaveform(audio, 10, false);
    expect(maxima.size() == 10 && minima.size() == 10, "waveform honours the requested point count");
    expect(std::abs(maxima[0] - 0.8f) < 1.0e-5f && std::abs(minima[0] - 0.8f) < 1.0e-5f, "first half captured");
    expect(std::abs(maxima[9] + 0.6f) < 1.0e-5f && std::abs(minima[9] + 0.6f) < 1.0e-5f, "second half captured");

    juce::AudioBuffer<float> empty;
    expect(AudioUtils::makeWaveform(empty, 16, true).size() == 16, "empty input still yields a sized waveform");
}

// Builds an energy curve with a quiet intro, a loud middle and a quiet outro,
// which is the shape the structure/remix heuristics are designed around.
trackanalyzer::EnergyResult makeSyntheticEnergy(double durationSeconds)
{
    using namespace trackanalyzer;
    EnergyResult energy;
    for (double t = 0.0; t < durationSeconds; t += 0.5)
    {
        const auto loud = t > durationSeconds * 0.35 && t < durationSeconds * 0.7;
        energy.timeline.push_back({ t, loud ? 0.9f : 0.15f, loud ? 0.8f : 0.1f, loud ? 0.7f : 0.05f, 0.4f });
    }
    energy.rating = 62.0f;
    energy.highest = { durationSeconds * 0.4, durationSeconds * 0.5, 0.82f, "Highest energy" };
    energy.lowest = { 0.0, durationSeconds * 0.1, 0.82f, "Lowest energy" };
    return energy;
}

void testStructureAndRemixDerivation()
{
    using namespace trackanalyzer;
    constexpr double duration = 240.0;
    TempoResult tempo;
    tempo.bpm = 120.0;              // 2 s per bar, 16 s per 8-bar phrase
    tempo.downbeatSeconds = 0.0;
    tempo.downbeatConfidence = 0.6f;

    const auto energy = makeSyntheticEnergy(duration);
    std::vector<Phrase> phrases;
    std::vector<Section> sections;
    StructureAnalyzer().analyze(duration, tempo, energy, phrases, sections);

    expect(! phrases.empty() && ! sections.empty(), "structure analysis produces phrases and sections");
    expect(std::abs(phrases[0].startSeconds - tempo.downbeatSeconds) < 1.0e-9, "first phrase starts on the downbeat");
    if (phrases.size() > 1)
        expect(std::abs((phrases[1].startSeconds - phrases[0].startSeconds) - 16.0) < 1.0e-6,
               "phrases are spaced by 8 bars at the detected tempo");

    expect(std::abs(sections.front().startSeconds) < 1.0e-9, "sections start at zero");
    expect(std::abs(sections.back().endSeconds - duration) < 1.0e-9, "sections end at the track duration");
    for (size_t i = 1; i < sections.size(); ++i)
    {
        expect(sections[i].startSeconds >= sections[i - 1].endSeconds - 1.0e-9, "sections do not overlap");
        expect(sections[i].id != sections[i - 1].id, "section ids are distinct");
    }
    for (const auto& section : sections)
        expect(section.semanticLabelIsHeuristic, "semantic labels are marked heuristic");

    const auto content = ContentAnalyzer().analyze(energy, SpectralResult{}, StereoResult{}, duration);
    const auto remix = RemixAnalyzer().analyze(duration, tempo, energy, content, phrases, sections);
    expect(remix.heuristic, "remix output is marked heuristic");
    expect(remix.mixIn.isValid() && remix.mixOut.isValid(), "mix-in and mix-out ranges are produced");
    expect(remix.mixIn.startSeconds >= 0.0 && remix.mixOut.endSeconds <= duration + 1.0e-9,
           "mix ranges stay inside the track");
    expect(remix.introBars > 0 && remix.outroBars > 0, "intro and outro bar counts are reported");
    expect(remix.usefulPhraseStarts.size() == phrases.size(), "every phrase start is offered as a cue point");

    // Fully instrumental material yields one "low-vocal" region spanning the
    // whole track. The suggested mix ranges must still be usable windows near
    // the head and tail rather than the entire song.
    ContentResult wholeTrackInstrumental;
    wholeTrackInstrumental.likelyInstrumentalRegions.push_back({ 0.0, duration, 0.7f, "Low-vocal likelihood" });
    const auto clamped = RemixAnalyzer().analyze(duration, tempo, energy, wholeTrackInstrumental, phrases, sections);
    const auto maxRangeSeconds = 32.0 * (240.0 / tempo.bpm);
    expect(clamped.mixIn.endSeconds - clamped.mixIn.startSeconds <= maxRangeSeconds + 1.0e-6,
           "mix-in never spans more than 32 bars");
    expect(clamped.mixOut.endSeconds - clamped.mixOut.startSeconds <= maxRangeSeconds + 1.0e-6,
           "mix-out never spans more than 32 bars");
    expect(clamped.mixIn.endSeconds <= duration * 0.5 + 1.0e-6, "mix-in stays in the first half of the track");
    expect(clamped.mixOut.startSeconds >= duration * 0.5 - 1.0e-6, "mix-out stays in the second half of the track");
    expect(clamped.mixIn.endSeconds <= clamped.mixOut.startSeconds + 1.0e-6, "mix-in and mix-out do not overlap");
    expect(clamped.introBars <= 32 && clamped.outroBars <= 32, "intro/outro bar counts stay musically plausible");

    // A zero-length track must not produce garbage.
    std::vector<Phrase> noPhrases;
    std::vector<Section> noSections;
    StructureAnalyzer().analyze(0.0, tempo, {}, noPhrases, noSections);
    expect(noPhrases.empty() && noSections.empty(), "zero-duration input yields no structure");
    expect(! RemixAnalyzer().analyze(0.0, tempo, {}, {}, noPhrases, noSections).mixIn.isValid(),
           "zero-duration input yields no mix range");
}

void testEnergyAndSpectralOnSyntheticAudio()
{
    using namespace trackanalyzer;
    constexpr double sampleRate = 22050.0;
    juce::AudioBuffer<float> audio(1, static_cast<int>(sampleRate * 20.0));

    // Quiet first half, loud second half: the energy curve must reflect that.
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const auto amplitude = i < audio.getNumSamples() / 2 ? 0.05 : 0.7;
        audio.setSample(0, i, static_cast<float>(amplitude * std::sin(juce::MathConstants<double>::twoPi * 300.0 * i / sampleRate)));
    }
    const auto energy = EnergyAnalyzer().analyze(audio, sampleRate);
    expect(energy.timeline.size() > 4, "energy timeline is populated");
    expect(energy.timeline.front().value < energy.timeline.back().value, "energy rises with the louder half");
    expect(energy.rating > 0.0f && energy.rating <= 100.0f, "energy rating is within 0-100");
    expect(energy.highest.startSeconds > energy.lowest.startSeconds, "highest energy is found in the second half");

    // The reported extremum must be a usable region, not the single analysis
    // window that contained the peak.
    const auto trackSeconds = 20.0;
    const auto minimumSpan = juce::jmin(trackSeconds * 0.5, 8.0);
    const auto maximumSpan = juce::jmax(minimumSpan, trackSeconds * 0.3);
    for (const auto& range : { energy.highest, energy.lowest })
    {
        expect(range.isValid(), "energy extremum ranges are valid");
        expect(range.startSeconds >= 0.0 && range.endSeconds <= trackSeconds + 1.0e-6,
               "energy extremum ranges stay inside the track");
        const auto span = range.endSeconds - range.startSeconds;
        expect(span >= minimumSpan - 1.0e-6, "energy extremum ranges are long enough to cue");
        expect(span <= maximumSpan + 1.0e-6, "energy extremum ranges do not swallow the track");
    }

    // A 300 Hz tone must place the spectral centroid near 300 Hz and put its
    // band energy in the bass band (60-250 Hz is band 1, 250-500 Hz is band 2).
    const auto spectral = SpectralAnalyzer().analyze(audio, sampleRate);
    expect(std::abs(spectral.centroidHz - 300.0) < 60.0, "spectral centroid tracks a pure tone");
    const auto loudest = static_cast<size_t>(std::distance(spectral.bandEnergy.begin(),
                                                           std::max_element(spectral.bandEnergy.begin(), spectral.bandEnergy.end())));
    expect(loudest == 2, "a 300 Hz tone dominates the low-mid band");
    expect(spectral.brightness < 0.1f, "a low tone is not described as bright");

    const auto content = ContentAnalyzer().analyze(energy, spectral, StereoResult{}, 20.0);
    expect(content.heuristic, "content activity is marked heuristic");
    expect(content.vocalLikelihood >= 0.0f && content.vocalLikelihood <= 1.0f, "vocal likelihood is normalised");
    expect(content.bassActivity >= 0.0f && content.bassActivity <= 1.0f, "bass activity is normalised");
}

// Renders a deterministic four-to-the-floor stereo track: a decaying 55 Hz kick
// on every beat, an offbeat hat, and an A minor chord that is re-articulated as
// an offbeat stab. This is the arrangement Track Analyzer targets.
//
// `sustainedPad` replaces the stabs with a perfectly static held drone. That is
// an adversarial input rather than a realistic one - see the note in
// testTempoBiasOnSustainedMaterial().
juce::AudioBuffer<float> renderSyntheticDanceTrack(double bpm, double seconds,
                                                   double sampleRate, bool sustainedPad)
{
    const auto beatSeconds = 60.0 / bpm;
    juce::AudioBuffer<float> audio(2, static_cast<int>(sampleRate * seconds));
    audio.clear();

    constexpr std::array<double, 3> chord { 220.0, 261.6256, 329.6276 }; // A minor
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const auto time = static_cast<double>(i) / sampleRate;
        const auto beatPhase = std::fmod(time, beatSeconds);
        const auto offbeatPhase = std::fmod(time + beatSeconds * 0.5, beatSeconds);
        double value = 0.0;

        // Chord: either a held drone or an offbeat stab with a short attack.
        const auto chordGain = sustainedPad
                                   ? 0.11
                                   : 0.20 * std::exp(-offbeatPhase * 7.0) * juce::jmin(1.0, offbeatPhase / 0.012);
        for (auto frequency : chord)
            value += chordGain * std::sin(juce::MathConstants<double>::twoPi * frequency * time);

        // Kick.
        value += 0.62 * std::sin(juce::MathConstants<double>::twoPi * 55.0 * beatPhase) * std::exp(-beatPhase * 26.0);

        // Offbeat hat: two short high tones rather than pseudo-random noise. A
        // noise burst here swamps the onset detector with broadband energy and
        // destroys the beat periodicity, which would make the fixture - not the
        // analyzer - the thing under test.
        if (offbeatPhase < 0.012)
            value += 0.16 * (std::sin(juce::MathConstants<double>::twoPi * 7000.0 * offbeatPhase)
                             + std::sin(juce::MathConstants<double>::twoPi * 11500.0 * offbeatPhase))
                          * std::exp(-offbeatPhase * 320.0);

        audio.setSample(0, i, static_cast<float>(juce::jlimit(-0.98, 0.98, value)));
        audio.setSample(1, i, static_cast<float>(juce::jlimit(-0.98, 0.98, value * 0.92)));
    }
    return audio;
}

juce::File writeSyntheticDanceTrack(double bpm, double seconds)
{
    constexpr double sampleRate = 44100.0;
    const auto audio = renderSyntheticDanceTrack(bpm, seconds, sampleRate, false);
    const auto file = juce::File::createTempFile("track-analyzer-dance.wav");
    juce::WavAudioFormat format;
    std::unique_ptr<juce::OutputStream> stream(file.createOutputStream().release());
    auto writer = format.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                     .withSampleRate(sampleRate)
                                                     .withNumChannels(2)
                                                     .withBitsPerSample(16));
    if (writer == nullptr) return {};
    writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
    return file;
}

// Documents a known bias rather than hiding it.
//
// The onset envelope is built from frame-to-frame RMS increases. A perfectly
// static sustained chord has no attacks, but the beating between its partials
// (41.6 Hz for this voicing) makes the frame RMS ripple, and that ripple forms
// its own autocorrelation comb. A comb tooth can land near the beat lag and
// outscore it. Real material re-articulates and this does not bite, but the
// estimate is still pulled off the exact tempo on drone-heavy tracks - which is
// one reason BPM is user-correctable in the UI.
void testTempoBiasOnSustainedMaterial()
{
    using namespace trackanalyzer;
    constexpr double bpm = 128.0;
    constexpr double sampleRate = 44100.0;

    const auto articulated = renderSyntheticDanceTrack(bpm, 60.0, sampleRate, false);
    const auto tempo = TempoAnalyzer().analyze(articulated, sampleRate);
    expectClose(tempo.bpm, bpm, 0.6, "re-articulated (realistic) arrangement is measured accurately");

    // The fixture puts a kick exactly on every beat starting at t=0, so the
    // detected grid must line up with multiples of the beat - not merely have
    // the right spacing. A phase search that drifts produces a correct BPM with
    // a grid that sits between the beats, which misaligns everything downstream.
    const auto beatSeconds = 60.0 / bpm;
    const auto phaseError = std::fmod(tempo.firstBeatSeconds + beatSeconds, beatSeconds);
    const auto offBeat = juce::jmin(phaseError, beatSeconds - phaseError);
    expectClose(offBeat, 0.0, 0.05, "the detected beat grid is phase-locked to the kicks");
    expect(! tempo.beatsSeconds.empty(), "a beat grid is produced");

    // Late beats must still land on the music: an integer-stepped comb drifts
    // further out of alignment the longer the track runs.
    if (tempo.beatsSeconds.size() > 100)
    {
        const auto late = tempo.beatsSeconds[100];
        const auto lateError = std::fmod(late + beatSeconds, beatSeconds);
        expectClose(juce::jmin(lateError, beatSeconds - lateError), 0.0, 0.05,
                    "the beat grid stays phase-locked 100 beats in");
    }

    // The drone case must still land in the right tempo octave and stay close
    // enough to be recognisable and hand-correctable - not half or double time.
    const auto drone = renderSyntheticDanceTrack(bpm, 60.0, sampleRate, true);
    const auto droneBpm = TempoAnalyzer().analyze(drone, sampleRate).bpm;
    expectClose(droneBpm, bpm, 5.0, "static-drone arrangement stays in the correct tempo octave");
}

// End-to-end run through AnalysisEngine, which is the exact code path the
// plug-in uses. The analyzers are covered individually above; this checks that
// the engine wires them together, reports honest progress, and terminates.
void testEngineEndToEnd()
{
    using namespace trackanalyzer;
    constexpr double bpm = 128.0;
    const auto file = writeSyntheticDanceTrack(bpm, 75.0);
    expect(file.existsAsFile(), "synthetic dance track was written");
    if (! file.existsAsFile()) return;

    AnalysisEngine engine;
    expect(AnalysisEngine::stageNames().size() == static_cast<int>(AnalysisEngine::Stage::count),
           "every engine stage has a display name");
    expect(engine.getStageIndex() == static_cast<int>(AnalysisEngine::Stage::count),
           "an idle engine reports no active stage");

    AnalysisSettings settings;
    engine.start(file, settings);

    const auto deadline = juce::Time::getMillisecondCounter() + 120000;
    float highestProgress = 0.0f;
    while (engine.isRunning() && juce::Time::getMillisecondCounter() < deadline)
    {
        highestProgress = juce::jmax(highestProgress, engine.getProgress());
        juce::Thread::sleep(20);
    }
    expect(! engine.isRunning(), "the engine finishes rather than hanging");
    expect(engine.getError().isEmpty(), "a valid WAV produces no engine error");

    const auto result = engine.getResult();
    expect(result != nullptr && result->valid, "the engine produces a valid result");
    if (result == nullptr || ! result->valid) { file.deleteFile(); return; }

    expect(std::abs(engine.getProgress() - 1.0f) < 1.0e-6f, "progress reaches 100% on completion");
    expect(engine.getStageIndex() == static_cast<int>(AnalysisEngine::Stage::count), "no stage is left active");
    expect(highestProgress > 0.0f && highestProgress <= 1.0f, "progress was reported while running");

    // Metadata.
    expect(result->metadata.channels == 2 && std::abs(result->metadata.sourceSampleRate - 44100.0) < 1.0e-9,
           "engine reports source metadata");
    expect(result->metadata.analysisSampleRate <= result->metadata.sourceSampleRate, "analysis never upsamples");
    expect(std::abs(result->metadata.durationSeconds - 75.0) < 0.1, "engine reports the track duration");

    const auto detected = result->tempo.bpm;
    expectClose(detected, bpm, 0.6, "engine picks the musically plausible tempo, not half or double time");
    expect(result->tempo.confidence > 0.0f && result->tempo.confidence <= 1.0f, "tempo confidence is normalised");
    expect(result->tempo.candidates.size() == 3, "half/primary/double candidates are offered");
    expect(result->tempo.beatsSeconds.size() > 100, "a full beat grid is produced");
    if (result->tempo.beatsSeconds.size() > 2)
        expect(std::abs((result->tempo.beatsSeconds[1] - result->tempo.beatsSeconds[0]) - 60.0 / detected) < 1.0e-6,
               "beat grid spacing matches the reported BPM");
    expect(result->tempo.downbeatSeconds >= 0.0
               && result->tempo.downbeatSeconds < 60.0 / detected * 4.0 + 1.0e-6,
           "the downbeat falls inside the first bar");

    // Key: a real estimate with consistent display fields.
    expect(result->key.tonicPitchClass >= 0 && result->key.tonicPitchClass < 12, "a key is estimated");
    expect(result->key.camelot == Camelot::fromPitchClass(result->key.tonicPitchClass, result->key.minor),
           "Camelot code matches the detected key");
    expect(result->key.name == Camelot::keyName(result->key.tonicPitchClass, result->key.minor),
           "key name matches the detected key");

    // Levels: a 0.98-limited signal must not report silence or clipping nonsense.
    expect(result->loudness.peakDbfs > -12.0 && result->loudness.peakDbfs <= 0.0, "peak is measured in a sane range");
    expect(result->loudness.integratedLufs > -40.0 && result->loudness.integratedLufs < 0.0, "integrated loudness is plausible");
    expect(result->loudness.crestFactorDb > 0.0, "crest factor is positive");
    expect(result->loudness.method.isNotEmpty(), "the loudness method is documented in the result");

    // Derived views.
    expect(static_cast<int>(result->waveformMin.size()) == settings.waveformPointCount
               && result->waveformMin.size() == result->waveformMax.size(),
           "the cached waveform matches the requested resolution");
    expect(! result->energy.timeline.empty() && result->energy.rating > 0.0f, "an energy timeline and rating are produced");
    expect(! result->sections.empty() && ! result->phrases.empty(), "sections and phrases are produced");
    expect(std::abs(result->sections.back().endSeconds - result->metadata.durationSeconds) < 1.0e-6,
           "sections cover the whole track");
    expect(! result->stereo.isMono && result->stereo.correlation > 0.9f, "the stereo pair is correlated as written");
    expect(result->rhythm.onsetDensityPerSecond > 0.0f, "onsets are detected in a four-to-the-floor track");
    // Every beat of this fixture carries a kick, so the beat-aligned pulse
    // measure has to be clearly non-zero or the metric is not worth showing.
    expectClose(result->rhythm.kickPulseStrength, 0.6f, 0.4f, "kick pulse is detected on a four-to-the-floor track");
    expect(result->remix.mixIn.isValid() && result->remix.mixOut.isValid(), "DJ mix ranges are produced");
    expect(result->content.heuristic && result->remix.heuristic, "heuristic outputs are flagged as such");
    expect(result->warnings.joinIntoString(" ").containsIgnoreCase("heuristic"),
           "the result discloses which outputs are heuristic");
    expect(result->analysisVersion.isNotEmpty(), "the analysis version is recorded");

    // A saved-and-reloaded project must reproduce the same headline numbers.
    const auto restored = Serialization::fromValueTree(Serialization::toValueTree(*result));
    expect(std::abs(restored.tempo.bpm - result->tempo.bpm) < 1.0e-6, "BPM survives a save/reload cycle");
    expect(restored.key.camelot == result->key.camelot, "Camelot code survives a save/reload cycle");
    expect(restored.sections.size() == result->sections.size(), "sections survive a save/reload cycle");
    expect(restored.waveformMax.size() == result->waveformMax.size(), "the waveform survives a save/reload cycle");

    // Re-running on the same engine must replace the result cleanly.
    engine.start(file, settings);
    const auto secondDeadline = juce::Time::getMillisecondCounter() + 120000;
    while (engine.isRunning() && juce::Time::getMillisecondCounter() < secondDeadline)
        juce::Thread::sleep(20);
    const auto second = engine.getResult();
    expect(second != nullptr && second->valid, "the engine can be re-run");
    if (second != nullptr)
        expect(std::abs(second->tempo.bpm - result->tempo.bpm) < 1.0e-9, "analysis is deterministic across runs");

    file.deleteFile();
}

void testEngineRejectsBadInput()
{
    using namespace trackanalyzer;
    AnalysisEngine engine;
    const auto corrupt = juce::File::createTempFile("track-analyzer-engine-corrupt.wav");
    corrupt.replaceWithText("not audio");
    engine.start(corrupt, {});

    const auto deadline = juce::Time::getMillisecondCounter() + 30000;
    while (engine.isRunning() && juce::Time::getMillisecondCounter() < deadline)
        juce::Thread::sleep(20);

    expect(! engine.isRunning(), "the engine stops on a decode failure");
    expect(engine.getError().isNotEmpty(), "a decode failure is reported rather than swallowed");
    expect(engine.getResult() == nullptr, "a decode failure produces no result");
    corrupt.deleteFile();
}
}

int main()
{
    // AnalysisEngine broadcasts change messages from its worker thread, so the
    // MessageManager must exist before any of that runs.
    const juce::ScopedJuceInitialiser_GUI juceInitialiser;

    testTypographicGlyphs();
    testCrossPlatformBehaviour();
    testCamelotAndFormatting();
    testCamelotWheel();
    testSection();
    testTempoCandidatesAndClickTrack();
    testKeyTriad();
    testLevelsAndStereo();
    testSerializationAndEdges();
    testAudioFileRoundTrip();
    testDecodeFailuresAreHandled();
    testWaveformDownsampling();
    testStructureAndRemixDerivation();
    testEnergyAndSpectralOnSyntheticAudio();
    testTempoBiasOnSustainedMaterial();
    testEngineEndToEnd();
    testEngineRejectsBadInput();
    if (failures == 0)
    {
        std::cout << "All Track Analyzer tests passed.\n";
        return 0;
    }
    std::cerr << failures << " test(s) failed.\n";
    return 1;
}
