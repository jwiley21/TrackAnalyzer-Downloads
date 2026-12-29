#include "AudioUtils.h"

#include <algorithm>
#include <cmath>

namespace trackanalyzer::AudioUtils
{
float monoSample(const juce::AudioBuffer<float>& buffer, int sample) noexcept
{
    if (buffer.getNumChannels() <= 0 || sample < 0 || sample >= buffer.getNumSamples()) return 0.0f;
    double value = 0.0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        value += buffer.getSample(channel, sample);
    return static_cast<float>(value / static_cast<double>(buffer.getNumChannels()));
}

double bufferRms(const juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0) return 0.0;
    long double sum = 0.0;
    int64_t count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto value = static_cast<double>(data[i]);
            sum += value * value;
        }
        count += buffer.getNumSamples();
    }
    // std::max rather than juce::jmax<int64_t> - see the portability note in
    // EnergyAnalyzer.cpp. int64_t happens to be safe today, but the explicit
    // template form is the pattern that breaks on macOS, so it is avoided
    // everywhere rather than case by case.
    return std::sqrt(static_cast<double>(sum / static_cast<long double>(std::max(static_cast<int64_t>(1), count))));
}

double samplePeak(const juce::AudioBuffer<float>& buffer, int64_t& clippedSamples)
{
    double peak = 0.0;
    clippedSamples = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto magnitude = std::abs(static_cast<double>(data[i]));
            peak = juce::jmax(peak, magnitude);
            if (magnitude >= 0.999999) ++clippedSamples;
        }
    }
    return peak;
}

std::vector<float> makeWaveform(const juce::AudioBuffer<float>& buffer, int points, bool maxima)
{
    points = juce::jmax(1, points);
    std::vector<float> output(static_cast<size_t>(points), 0.0f);
    if (buffer.getNumSamples() == 0) return output;

    for (int point = 0; point < points; ++point)
    {
        const auto start = static_cast<int>((static_cast<int64_t>(point) * buffer.getNumSamples()) / points);
        const auto end = static_cast<int>((static_cast<int64_t>(point + 1) * buffer.getNumSamples()) / points);
        auto value = maxima ? -1.0f : 1.0f;
        for (int i = start; i < juce::jmax(start + 1, end); ++i)
        {
            const auto mono = monoSample(buffer, juce::jmin(i, buffer.getNumSamples() - 1));
            value = maxima ? juce::jmax(value, mono) : juce::jmin(value, mono);
        }
        output[static_cast<size_t>(point)] = value;
    }
    return output;
}

double safeDecibels(double linear, double floorDb)
{
    return linear > 0.0 ? juce::jmax(floorDb, 20.0 * std::log10(linear)) : floorDb;
}
}

