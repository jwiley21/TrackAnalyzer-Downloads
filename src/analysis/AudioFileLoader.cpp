#include "AudioFileLoader.h"
#include "../utility/Glyphs.h"

#include <cmath>
#include <limits>
#include <memory>
#include <utility>

namespace trackanalyzer
{
AudioFileLoader::AudioFileLoader()
{
    formats.registerBasicFormats();
}

bool AudioFileLoader::isSupported(const juce::File& file) const
{
    return file.existsAsFile() && formats.findFormatForFileExtension(file.getFileExtension()) != nullptr;
}

juce::String AudioFileLoader::getWildcardFilter() const
{
    return formats.getWildcardForAllFormats();
}

juce::String AudioFileLoader::getSupportedFormatSummary() const
{
    // Deduplicate and upper-case the registered extensions. On Windows the
    // Media Foundation reader also brings .wma/.asf/.wmv; on macOS Core Audio
    // brings .m4a/.aac. Showing what is really registered keeps the empty state
    // honest across platforms.
    juce::StringArray names;
    for (auto* format : formats)
        for (const auto& extension : format->getFileExtensions())
        {
            const auto name = extension.removeCharacters(".").toUpperCase();
            if (name.isNotEmpty() && ! names.contains(name)) names.add(name);
        }
    return names.joinIntoString("  " + Glyphs::bullet() + "  ");
}

juce::Result AudioFileLoader::inspect(const juce::File& file, AudioMetadata& metadata) const
{
    if (!file.existsAsFile())
        return juce::Result::fail("The selected audio file does not exist.");

    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return juce::Result::fail("This file could not be decoded. Try WAV, AIFF, FLAC, or MP3.");

    metadata.filePath = file.getFullPathName();
    metadata.fileName = file.getFileName();
    metadata.format = reader->getFormatName();
    metadata.durationSeconds = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
    metadata.sourceSampleRate = reader->sampleRate;
    metadata.analysisSampleRate = reader->sampleRate;
    metadata.bitDepth = static_cast<int>(reader->bitsPerSample);
    metadata.channels = static_cast<int>(reader->numChannels);
    metadata.totalFrames = reader->lengthInSamples;
    return juce::Result::ok();
}

juce::Result AudioFileLoader::load(const juce::File& file,
                                   const AnalysisSettings& settings,
                                   LoadedAudio& destination,
                                   const Progress& progress,
                                   const std::atomic_bool* shouldCancel) const
{
    AudioMetadata metadata;
    if (auto result = inspect(file, metadata); result.failed())
        return result;

    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        return juce::Result::fail("The audio decoder could not be opened.");

    auto targetRate = juce::jmin(metadata.sourceSampleRate, settings.preferredSampleRate);
    if (metadata.durationSeconds > settings.longTrackThresholdSeconds)
        targetRate = juce::jmin(targetRate, settings.longTrackSampleRate);
    if (metadata.durationSeconds > 45.0 * 60.0)
        targetRate = juce::jmin(targetRate, 16000.0);

    const auto outputFrames64 = static_cast<int64_t>(std::ceil(metadata.durationSeconds * targetRate));
    if (outputFrames64 <= 0 || outputFrames64 > std::numeric_limits<int>::max())
        return juce::Result::fail("This audio file is too long to analyze safely in V1.");

    const auto channels = juce::jlimit(1, 2, metadata.channels);
    destination.samples.setSize(channels, static_cast<int>(outputFrames64), false, true, false);
    destination.samples.clear();

    juce::AudioFormatReaderSource source(reader.release(), true);
    juce::ResamplingAudioSource resampler(&source, false, channels);
    resampler.setResamplingRatio(metadata.sourceSampleRate / targetRate);
    constexpr int blockSize = 32768;
    resampler.prepareToPlay(blockSize, targetRate);

    auto writePosition = 0;
    while (writePosition < destination.samples.getNumSamples())
    {
        if (shouldCancel != nullptr && shouldCancel->load())
        {
            resampler.releaseResources();
            destination.samples.setSize(0, 0);
            return juce::Result::fail("Analysis cancelled.");
        }

        const auto count = juce::jmin(blockSize, destination.samples.getNumSamples() - writePosition);
        juce::AudioSourceChannelInfo info(&destination.samples, writePosition, count);
        resampler.getNextAudioBlock(info);
        writePosition += count;
        if (progress)
            progress(static_cast<float>(writePosition) / static_cast<float>(destination.samples.getNumSamples()));
    }

    resampler.releaseResources();
    metadata.analysisSampleRate = targetRate;
    destination.metadata = std::move(metadata);
    return juce::Result::ok();
}
}

