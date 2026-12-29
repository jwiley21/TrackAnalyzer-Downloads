#include "LoudnessAnalyzer.h"
#include "../utility/AudioUtils.h"
#include "../utility/MathUtils.h"

#include <cmath>
#include <vector>

namespace trackanalyzer
{
LoudnessResult LoudnessAnalyzer::analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const
{
    LoudnessResult result;
    if (sampleRate <= 0.0 || audio.getNumSamples() == 0) return result;

    int64_t clipped = 0;
    const auto peak = AudioUtils::samplePeak(audio, clipped);
    const auto rms = AudioUtils::bufferRms(audio);
    result.peakDbfs = AudioUtils::safeDecibels(peak);
    result.rmsDbfs = AudioUtils::safeDecibels(rms);
    result.crestFactorDb = result.peakDbfs - result.rmsDbfs;
    result.clippedSamples = clipped;
    result.excessivePeak = peak >= 0.988553 || clipped > 0; // -0.1 dBFS

    const auto channelCount = juce::jmin(2, audio.getNumChannels());
    std::vector<juce::dsp::IIR::Filter<double>> highPass(static_cast<size_t>(channelCount));
    std::vector<juce::dsp::IIR::Filter<double>> shelf(static_cast<size_t>(channelCount));
    const auto hpCoefficients = juce::dsp::IIR::Coefficients<double>::makeHighPass(sampleRate, 38.0, 0.5);
    const auto shelfCoefficients = juce::dsp::IIR::Coefficients<double>::makeHighShelf(sampleRate, 1681.974, 0.707, juce::Decibels::decibelsToGain(4.0));
    for (int channel = 0; channel < channelCount; ++channel)
    {
        highPass[static_cast<size_t>(channel)].coefficients = hpCoefficients;
        shelf[static_cast<size_t>(channel)].coefficients = shelfCoefficients;
    }

    const auto blockSamples = juce::jmax(1, static_cast<int>(std::round(sampleRate * 0.4)));
    const auto hopSamples = juce::jmax(1, static_cast<int>(std::round(sampleRate * 0.1)));
    std::vector<double> ring(static_cast<size_t>(blockSamples), 0.0);
    std::vector<float> blockLoudness;
    double runningEnergy = 0.0;
    int ringPosition = 0;

    for (int sample = 0; sample < audio.getNumSamples(); ++sample)
    {
        double weightedEnergy = 0.0;
        for (int channel = 0; channel < channelCount; ++channel)
        {
            auto value = static_cast<double>(audio.getSample(channel, sample));
            value = shelf[static_cast<size_t>(channel)].processSample(highPass[static_cast<size_t>(channel)].processSample(value));
            weightedEnergy += value * value;
        }
        runningEnergy -= ring[static_cast<size_t>(ringPosition)];
        ring[static_cast<size_t>(ringPosition)] = weightedEnergy;
        runningEnergy += weightedEnergy;
        ringPosition = (ringPosition + 1) % blockSamples;

        if (sample + 1 >= blockSamples && ((sample + 1 - blockSamples) % hopSamples) == 0)
        {
            const auto meanSquare = runningEnergy / blockSamples;
            blockLoudness.push_back(static_cast<float>(-0.691 + 10.0 * std::log10(juce::jmax(1.0e-20, meanSquare))));
        }
    }

    std::vector<float> absoluteGated;
    for (const auto lufs : blockLoudness)
        if (lufs > -70.0f) absoluteGated.push_back(lufs);

    auto powerMeanLufs = [](const std::vector<float>& values)
    {
        if (values.empty()) return -100.0;
        double energy = 0.0;
        for (auto value : values) energy += std::pow(10.0, (value + 0.691) / 10.0);
        return -0.691 + 10.0 * std::log10(energy / values.size());
    };

    const auto preliminary = powerMeanLufs(absoluteGated);
    std::vector<float> relativeGated;
    for (const auto lufs : absoluteGated)
        if (lufs > preliminary - 10.0) relativeGated.push_back(lufs);
    result.integratedLufs = powerMeanLufs(relativeGated);

    if (!absoluteGated.empty())
        result.dynamicRangeDb = juce::jmax(0.0f, MathUtils::percentile(absoluteGated, 0.95f)
                                                  - MathUtils::percentile(absoluteGated, 0.10f));
    return result;
}
}

