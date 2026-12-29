#include "StereoAnalyzer.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace trackanalyzer
{
StereoResult StereoAnalyzer::analyze(const juce::AudioBuffer<float>& audio, double sampleRate) const
{
    StereoResult result;
    result.isMono = audio.getNumChannels() < 2;
    if (result.isMono || audio.getNumSamples() == 0 || sampleRate <= 0.0) return result;

    long double left2 = 0.0, right2 = 0.0, cross = 0.0, mid2 = 0.0, side2 = 0.0;
    std::array<long double, 3> bandMid {}, bandSide {};
    double lowL = 0.0, lowR = 0.0, midLowL = 0.0, midLowR = 0.0;
    const auto lowAlpha = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 180.0 / sampleRate);
    const auto highAlpha = 1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi * 3500.0 / sampleRate);

    const auto* left = audio.getReadPointer(0);
    const auto* right = audio.getReadPointer(1);
    for (int i = 0; i < audio.getNumSamples(); ++i)
    {
        const auto l = static_cast<double>(left[i]);
        const auto r = static_cast<double>(right[i]);
        left2 += l * l; right2 += r * r; cross += l * r;
        const auto mid = (l + r) * 0.5;
        const auto side = (l - r) * 0.5;
        mid2 += mid * mid; side2 += side * side;

        lowL += lowAlpha * (l - lowL); lowR += lowAlpha * (r - lowR);
        midLowL += highAlpha * (l - midLowL); midLowR += highAlpha * (r - midLowR);
        const std::array<double, 3> bandL { lowL, midLowL - lowL, l - midLowL };
        const std::array<double, 3> bandR { lowR, midLowR - lowR, r - midLowR };
        for (size_t band = 0; band < 3; ++band)
        {
            const auto m = (bandL[band] + bandR[band]) * 0.5;
            const auto s = (bandL[band] - bandR[band]) * 0.5;
            bandMid[band] += m * m;
            bandSide[band] += s * s;
        }
    }

    const auto total = left2 + right2;
    result.leftRightBalance = static_cast<float>((right2 - left2) / std::max<long double>(1.0e-20L, total));
    result.correlation = static_cast<float>(cross / std::sqrt(std::max<long double>(1.0e-20L, left2 * right2)));
    result.width = static_cast<float>(std::sqrt(side2 / std::max<long double>(1.0e-20L, mid2 + side2)));
    for (size_t band = 0; band < 3; ++band)
        result.bandWidth[band] = static_cast<float>(std::sqrt(bandSide[band] / std::max<long double>(1.0e-20L, bandMid[band] + bandSide[band])));
    result.monoCompatibility = result.correlation > 0.35f ? "Good" : result.correlation > 0.0f ? "Check in mono" : "Phase risk";
    return result;
}
}
