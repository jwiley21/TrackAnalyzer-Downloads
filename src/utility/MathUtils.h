#pragma once

#include <JuceHeader.h>

#include <algorithm>
#include <numeric>
#include <vector>

namespace trackanalyzer::MathUtils
{
template <typename T>
T mean(const std::vector<T>& values)
{
    return values.empty() ? T{} : std::accumulate(values.begin(), values.end(), T{}) / static_cast<T>(values.size());
}

float percentile(std::vector<float> values, float proportion);
float normalizedCorrelation(const std::vector<float>& data, int lag);
void normalize(std::vector<float>& values);
std::vector<float> movingAverage(const std::vector<float>& values, int radius);
}

