#include "SpectralAnalyzer.h"
#include "../utility/AudioUtils.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <vector>

namespace trackanalyzer
{
SpectralResult SpectralAnalyzer::analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const
{
    SpectralResult result;
    if (sampleRate <= 0.0 || audio.getNumSamples() < 2048) return result;
    constexpr int order = 11;
    constexpr int fftSize = 1 << order;
    constexpr std::array<double, 7> edges { 20.0, 60.0, 250.0, 500.0, 2000.0, 6000.0, 20000.0 };
    juce::dsp::FFT fft(order);
    juce::dsp::WindowingFunction<float> window(fftSize, juce::dsp::WindowingFunction<float>::hann, true);
    std::vector<float> data(static_cast<size_t>(fftSize * 2), 0.0f);
    std::array<double, 6> bands {};
    double weightedFrequency = 0.0, totalMagnitude = 0.0;
    std::vector<double> accumulatedSpectrum(static_cast<size_t>(fftSize / 2), 0.0);

    const auto hop = juce::jmax(fftSize, static_cast<int>(sampleRate * 0.5));
    for (int start = 0; start + fftSize <= audio.getNumSamples(); start += hop)
    {
        std::fill(data.begin(), data.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i) data[static_cast<size_t>(i)] = AudioUtils::monoSample(audio, start + i);
        window.multiplyWithWindowingTable(data.data(), fftSize);
        fft.performFrequencyOnlyForwardTransform(data.data());
        for (int bin = 1; bin < fftSize / 2; ++bin)
        {
            const auto frequency = static_cast<double>(bin) * sampleRate / fftSize;
            const auto magnitude = static_cast<double>(data[static_cast<size_t>(bin)]);
            if (frequency < 20.0 || frequency > 20000.0) continue;
            weightedFrequency += frequency * magnitude;
            totalMagnitude += magnitude;
            accumulatedSpectrum[static_cast<size_t>(bin)] += magnitude;
            for (size_t band = 0; band < bands.size(); ++band)
                if (frequency >= edges[band] && frequency < edges[band + 1]) bands[band] += magnitude * magnitude;
        }
    }

    const auto maxBand = *std::max_element(bands.begin(), bands.end());
    for (size_t band = 0; band < bands.size(); ++band)
        result.bandEnergy[band] = static_cast<float>(std::sqrt(bands[band] / juce::jmax(1.0e-20, maxBand)));
    result.centroidHz = weightedFrequency / juce::jmax(1.0e-20, totalMagnitude);

    const auto target = totalMagnitude * 0.85;
    double cumulative = 0.0;
    for (int bin = 1; bin < fftSize / 2; ++bin)
    {
        const auto frequency = static_cast<double>(bin) * sampleRate / fftSize;
        const auto magnitude = accumulatedSpectrum[static_cast<size_t>(bin)];
        cumulative += magnitude;
        if (cumulative >= target) { result.rolloffHz = frequency; break; }
    }
    const auto lows = bands[0] + bands[1];
    const auto all = std::accumulate(bands.begin(), bands.end(), 0.0);
    result.lowEndBalance = static_cast<float>(lows / juce::jmax(1.0e-20, all));
    result.brightness = juce::jlimit(0.0f, 1.0f, static_cast<float>((result.centroidHz - 500.0) / 4500.0));
    return result;
}
}
