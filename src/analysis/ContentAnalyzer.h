#pragma once

#include "AnalysisResult.h"

namespace trackanalyzer
{
class ContentAnalyzer
{
public:
    ContentResult analyze(const EnergyResult& energy,
                          const SpectralResult& spectral,
                          const StereoResult& stereo,
                          double durationSeconds) const;
};
}

