#pragma once

namespace trackanalyzer
{
struct AnalysisSettings
{
    double preferredSampleRate = 44100.0;
    double longTrackSampleRate = 22050.0;
    double longTrackThresholdSeconds = 20.0 * 60.0;
    int waveformPointCount = 2400;
    bool assumeFourFour = true;
};
}

