#pragma once

#include <JuceHeader.h>

namespace trackanalyzer::Formatting
{
juce::String time(double seconds, bool includeMilliseconds = false);
juce::String duration(double seconds);
juce::String decibels(double value, int decimals = 1);
juce::String percent(float normalized, int decimals = 0);
juce::String confidence(float normalized);
juce::String sampleRate(double value);

/** A frequency for display: "1238 Hz", or "12.4 kHz" from 10 kHz up. */
juce::String hertz(double value);

/** A score out of a maximum: "88 / 100". */
juce::String rating(float value, int outOf = 100);
}

