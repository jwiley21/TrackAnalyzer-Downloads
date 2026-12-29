#pragma once

#include <JuceHeader.h>

#include <vector>

namespace trackanalyzer::AudioUtils
{
float monoSample(const juce::AudioBuffer<float>& buffer, int sample) noexcept;
double bufferRms(const juce::AudioBuffer<float>& buffer);
double samplePeak(const juce::AudioBuffer<float>& buffer, int64_t& clippedSamples);
std::vector<float> makeWaveform(const juce::AudioBuffer<float>& buffer, int points, bool maxima);
double safeDecibels(double linear, double floorDb = -100.0);
}

