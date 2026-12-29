#include "MathUtils.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace trackanalyzer::MathUtils
{
float percentile(std::vector<float> values, float proportion)
{
    if (values.empty()) return 0.0f;
    const auto index = static_cast<size_t>(juce::jlimit(0.0f, 1.0f, proportion) * static_cast<float>(values.size() - 1));
    std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(index), values.end());
    return values[index];
}

float normalizedCorrelation(const std::vector<float>& data, int lag)
{
    if (lag <= 0 || static_cast<size_t>(lag) >= data.size()) return 0.0f;
    double sum = 0.0, a2 = 0.0, b2 = 0.0;
    for (size_t i = static_cast<size_t>(lag); i < data.size(); ++i)
    {
        const auto a = static_cast<double>(data[i]);
        const auto b = static_cast<double>(data[i - static_cast<size_t>(lag)]);
        sum += a * b;
        a2 += a * a;
        b2 += b * b;
    }
    return static_cast<float>(sum / std::sqrt(juce::jmax(1.0e-18, a2 * b2)));
}

void normalize(std::vector<float>& values)
{
    if (values.empty()) return;
    const auto low = percentile(values, 0.05f);
    const auto high = percentile(values, 0.95f);
    const auto range = juce::jmax(1.0e-6f, high - low);
    for (auto& value : values)
        value = juce::jlimit(0.0f, 1.0f, (value - low) / range);
}

std::vector<float> movingAverage(const std::vector<float>& values, int radius)
{
    std::vector<float> output(values.size());
    if (values.empty()) return output;
    std::vector<double> prefix(values.size() + 1, 0.0);
    for (size_t i = 0; i < values.size(); ++i)
    {
        prefix[i + 1] = prefix[i] + values[i];
    }
    for (size_t i = 0; i < values.size(); ++i)
    {
        const auto left = i > static_cast<size_t>(radius) ? i - static_cast<size_t>(radius) : 0;
        const auto right = juce::jmin(values.size() - 1, i + static_cast<size_t>(radius));
        const auto count = right - left + 1;
        output[i] = static_cast<float>((prefix[right + 1] - prefix[left]) / static_cast<double>(count));
    }
    return output;
}
}
