#include "KeyAnalyzer.h"
#include "../utility/AudioUtils.h"
#include "../utility/Camelot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace trackanalyzer
{
namespace
{
double cosineSimilarity(const std::array<double, 12>& a, const std::array<double, 12>& b)
{
    double dot = 0.0, aa = 0.0, bb = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        dot += a[i] * b[i];
        aa += a[i] * a[i];
        bb += b[i] * b[i];
    }
    return dot / std::sqrt(juce::jmax(1.0e-20, aa * bb));
}
}

KeyResult KeyAnalyzer::analyze(const juce::AudioBuffer<float>& audio,
                               double sampleRate,
                               const std::atomic_bool* shouldCancel) const
{
    KeyResult result;
    if (sampleRate <= 0.0 || audio.getNumSamples() < 4096) return result;

    constexpr int order = 12;
    constexpr int fftSize = 1 << order;
    juce::dsp::FFT fft(order);
    juce::dsp::WindowingFunction<float> window(fftSize, juce::dsp::WindowingFunction<float>::hann, true);
    std::vector<float> fftData(static_cast<size_t>(fftSize * 2), 0.0f);
    std::array<double, 12> chroma {};

    const auto hop = juce::jmax(fftSize, static_cast<int>(sampleRate * 0.45));
    int framesUsed = 0;
    for (int start = 0; start + fftSize <= audio.getNumSamples(); start += hop)
    {
        if (shouldCancel != nullptr && shouldCancel->load()) return {};
        std::fill(fftData.begin(), fftData.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i)
            fftData[static_cast<size_t>(i)] = AudioUtils::monoSample(audio, start + i);
        window.multiplyWithWindowingTable(fftData.data(), fftSize);
        fft.performFrequencyOnlyForwardTransform(fftData.data());

        for (int bin = 1; bin < fftSize / 2; ++bin)
        {
            const auto frequency = static_cast<double>(bin) * sampleRate / fftSize;
            if (frequency < 55.0 || frequency > 5000.0) continue;
            const auto midi = 69.0 + 12.0 * std::log2(frequency / 440.0);
            const auto pitchClass = (static_cast<int>(std::lround(midi)) % 12 + 12) % 12;
            const auto tuningDistance = std::abs(midi - std::round(midi));
            const auto tuningWeight = std::exp(-tuningDistance * tuningDistance * 8.0);
            const auto frequencyWeight = 1.0 / std::sqrt(juce::jmax(1.0, frequency / 220.0));
            const auto magnitude = static_cast<double>(fftData[static_cast<size_t>(bin)]);
            chroma[static_cast<size_t>(pitchClass)] += std::sqrt(juce::jmax(0.0, magnitude)) * tuningWeight * frequencyWeight;
        }
        ++framesUsed;
    }
    if (framesUsed == 0) return result;

    constexpr std::array<double, 12> majorTemplate { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    constexpr std::array<double, 12> minorTemplate { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    struct Candidate { int tonic; bool minor; double score; };
    std::array<Candidate, 24> candidates {};
    size_t candidateIndex = 0;
    for (bool minor : { false, true })
    {
        const auto& keyTemplate = minor ? minorTemplate : majorTemplate;
        for (int tonic = 0; tonic < 12; ++tonic)
        {
            std::array<double, 12> rotated {};
            for (int pc = 0; pc < 12; ++pc)
                rotated[static_cast<size_t>((pc + tonic) % 12)] = keyTemplate[static_cast<size_t>(pc)];
            candidates[candidateIndex++] = { tonic, minor, cosineSimilarity(chroma, rotated) };
        }
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.score > b.score; });

    result.tonicPitchClass = candidates[0].tonic;
    result.minor = candidates[0].minor;
    result.name = Camelot::keyName(result.tonicPitchClass, result.minor);
    result.camelot = Camelot::fromPitchClass(result.tonicPitchClass, result.minor);
    result.relativeKey = Camelot::relativeKeyName(result.tonicPitchClass, result.minor);
    const auto margin = candidates[0].score - candidates[1].score;
    result.confidence = juce::jlimit(0.08f, 0.94f, static_cast<float>(0.18 + margin * 5.2 + (candidates[0].score - 0.72) * 0.7));
    return result;
}
}

