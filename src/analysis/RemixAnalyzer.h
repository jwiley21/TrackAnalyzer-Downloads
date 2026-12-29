#pragma once

#include "AnalysisResult.h"

#include <vector>

namespace trackanalyzer
{
class RemixAnalyzer
{
public:
    RemixResult analyze(double durationSeconds,
                        const TempoResult& tempo,
                        const EnergyResult& energy,
                        const ContentResult& content,
                        const std::vector<Phrase>& phrases,
                        const std::vector<Section>& sections) const;
};
}

