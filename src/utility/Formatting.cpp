#include "Formatting.h"

#include <cmath>

namespace trackanalyzer::Formatting
{
juce::String time(double seconds, bool includeMilliseconds)
{
    seconds = juce::jmax(0.0, seconds);

    // Round to the displayed resolution first, so a value such as 65.9996 shows
    // as 1:06.000 rather than 1:05.1000.
    auto milliseconds = static_cast<int64_t>(std::llround(seconds * 1000.0));
    if (! includeMilliseconds)
        milliseconds = static_cast<int64_t>(std::floor(seconds)) * 1000;

    const auto whole = milliseconds / 1000;
    const auto hours = whole / 3600;
    const auto minutes = (whole / 60) % 60;
    const auto secs = whole % 60;
    juce::String result;
    if (hours > 0)
        result = juce::String(hours) + ":" + juce::String(minutes).paddedLeft('0', 2) + ":";
    else
        result = juce::String(minutes) + ":";
    result += juce::String(secs).paddedLeft('0', 2);
    if (includeMilliseconds)
        result += "." + juce::String(milliseconds % 1000).paddedLeft('0', 3);
    return result;
}

juce::String duration(double seconds) { return time(seconds, false); }

namespace
{
// juce::String(number, 0) does NOT mean "no decimal places" - JUCE falls back to
// its shortest round-trip representation, so a request for 0 places produced
// "88.0405 / 100" and "38.9738%" in the UI. Round explicitly instead.
juce::String fixed(double value, int decimals)
{
    return decimals > 0 ? juce::String(value, decimals)
                        : juce::String(static_cast<juce::int64>(std::llround(value)));
}
}

juce::String decibels(double value, int decimals) { return fixed(value, decimals) + " dB"; }
juce::String percent(float normalized, int decimals) { return fixed(normalized * 100.0f, decimals) + "%"; }

juce::String hertz(double value)
{
    if (value >= 10000.0) return juce::String(value / 1000.0, 1) + " kHz";
    return fixed(value, 0) + " Hz";
}

juce::String rating(float value, int outOf)
{
    return fixed(value, 0) + " / " + juce::String(outOf);
}

juce::String confidence(float normalized)
{
    if (normalized >= 0.78f) return "High";
    if (normalized >= 0.48f) return "Medium";
    return "Low";
}

juce::String sampleRate(double value)
{
    return value >= 1000.0 ? juce::String(value / 1000.0, value >= 100000.0 ? 1 : 2) + " kHz"
                           : fixed(value, 0) + " Hz";
}
}

