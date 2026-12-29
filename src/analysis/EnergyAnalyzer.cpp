#include "EnergyAnalyzer.h"
#include "../utility/AudioUtils.h"
#include "../utility/MathUtils.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

namespace trackanalyzer
{
EnergyResult EnergyAnalyzer::analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const
{
    EnergyResult result;
    if (sampleRate <= 0.0 || audio.getNumSamples() == 0) return result;

    const auto window = juce::jmax(256, static_cast<int>(sampleRate));
    const auto hop = juce::jmax(128, window / 2);
    const auto lowPassCoefficient = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 160.0 / sampleRate);
    std::vector<float> rawEnergy;
    double lowPass = 0.0;

    for (int start = 0; start < audio.getNumSamples(); start += hop)
    {
        const auto end = juce::jmin(audio.getNumSamples(), start + window);
        double square = 0.0, bassSquare = 0.0, difference = 0.0;
        double previous = AudioUtils::monoSample(audio, start);
        int transients = 0;
        for (int sample = start; sample < end; ++sample)
        {
            const auto value = static_cast<double>(AudioUtils::monoSample(audio, sample));
            square += value * value;
            lowPass += lowPassCoefficient * (value - lowPass);
            bassSquare += lowPass * lowPass;
            const auto delta = std::abs(value - previous);
            difference += delta;
            if (delta > 0.18) ++transients;
            previous = value;
        }
        const auto count = juce::jmax(1, end - start);
        const auto rms = std::sqrt(square / count);
        const auto bass = std::sqrt(bassSquare / count);
        const auto brightness = difference / count;
        const auto transientDensity = static_cast<double>(transients) / count;
        rawEnergy.push_back(static_cast<float>(std::log1p(rms * 18.0) * 0.57
                                               + std::log1p(bass * 22.0) * 0.19
                                               + std::log1p(brightness * 34.0) * 0.14
                                               + std::log1p(transientDensity * 180.0) * 0.10));
        result.timeline.push_back({ static_cast<double>(start) / sampleRate,
                                    0.0f,
                                    static_cast<float>(bass),
                                    static_cast<float>(transientDensity),
                                    static_cast<float>(brightness) });
    }

    MathUtils::normalize(rawEnergy);
    for (size_t i = 0; i < result.timeline.size(); ++i)
        result.timeline[i].value = rawEnergy[i];

    result.rating = juce::jlimit(0.0f, 100.0f, MathUtils::percentile(rawEnergy, 0.75f) * 75.0f
                                                   + MathUtils::mean(rawEnergy) * 25.0f);
    if (rawEnergy.empty()) return result;

    const auto maxIt = std::max_element(rawEnergy.begin(), rawEnergy.end());
    const auto minIt = std::min_element(rawEnergy.begin(), rawEnergy.end());
    const auto rangeSeconds = static_cast<double>(window) / sampleRate;
    const auto duration = static_cast<double>(audio.getNumSamples()) / sampleRate;

    // Report the region around the extremum, not the single analysis window that
    // happened to contain it. A one-window answer ("0:22 - 0:23") is technically
    // the peak but useless as a cue point, and it also feeds the hook estimate.
    const auto minimumSpan = juce::jmin(duration * 0.5, 8.0);
    const auto maximumSpan = juce::jmax(minimumSpan, duration * 0.3);
    const auto setRange = [&](TimeRange& range, size_t index, bool maxima, const juce::String& label)
    {
        const auto tolerance = 0.12f;
        const auto extremum = rawEnergy[index];
        auto first = index, last = index;
        const auto withinBand = [&](size_t i)
        {
            return maxima ? rawEnergy[i] >= extremum - tolerance
                          : rawEnergy[i] <= extremum + tolerance;
        };
        while (first > 0 && withinBand(first - 1)) --first;
        while (last + 1 < rawEnergy.size() && withinBand(last + 1)) ++last;

        auto start = result.timeline[first].timeSeconds;
        auto end = juce::jmin(duration, result.timeline[last].timeSeconds + rangeSeconds);
        if (end - start < minimumSpan)
        {
            start = juce::jmax(0.0, start - (minimumSpan - (end - start)) * 0.5);
            end = juce::jmin(duration, start + minimumSpan);
        }
        if (end - start > maximumSpan) end = start + maximumSpan;
        range = { start, end, 0.82f, label };
    };
    setRange(result.highest, static_cast<size_t>(std::distance(rawEnergy.begin(), maxIt)), true, "Highest energy");
    setRange(result.lowest, static_cast<size_t>(std::distance(rawEnergy.begin(), minIt)), false, "Lowest energy");

    // std::max, not juce::jmax<size_t>: an explicit template argument on
    // juce::jmin/jmax also forms the signature of JUCE's SIMDRegister<Type>
    // overload, and on macOS size_t is 'unsigned long' while uint64_t is
    // 'unsigned long long', so SIMDNativeOps<size_t> does not exist and the
    // build fails. See the portability note in TRACK_ANALYZER_BUILD_REPORT.md.
    const auto span = std::max(static_cast<size_t>(2), static_cast<size_t>(8.0 * sampleRate / hop));
    for (size_t i = span; i < rawEnergy.size(); i += span)
    {
        const auto change = rawEnergy[i] - rawEnergy[i - span];
        if (std::abs(change) < 0.32f) continue;
        TimeRange range { result.timeline[i - span].timeSeconds, result.timeline[i].timeSeconds, juce::jlimit(0.35f, 0.9f, std::abs(change)), change > 0.0f ? "Rising energy" : "Falling energy" };
        (change > 0.0f ? result.risingRegions : result.fallingRegions).push_back(range);
    }
    return result;
}
}

