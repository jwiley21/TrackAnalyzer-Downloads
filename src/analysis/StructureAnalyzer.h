#pragma once

#include "AnalysisResult.h"

#include <vector>

namespace trackanalyzer
{
class StructureAnalyzer
{
public:
    void analyze(double durationSeconds,
                 const TempoResult& tempo,
                 const EnergyResult& energy,
                 std::vector<Phrase>& phrases,
                 std::vector<Section>& sections) const;
};
}

