#include "TempoAnalyzer.h"
#include "../utility/AudioUtils.h"
#include "../utility/MathUtils.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

namespace trackanalyzer
{
TempoAnalyzer::OnsetData TempoAnalyzer::onsetEnvelope(const juce::AudioBuffer<float>& audio, double sampleRate)
{
    OnsetData result;
    if (sampleRate <= 0.0 || audio.getNumSamples() < 64) return result;

    // Aim for ~200 analysis frames per second, then report the rate the integer
    // hop actually produces. Assuming exactly 200 biased every tempo estimate by
    // sampleRate/(200*hop) - about +0.23% (0.3 BPM at 128) at 44.1 kHz.
    constexpr double targetFramesPerSecond = 200.0;
    const auto hop = juce::jmax(16, static_cast<int>(std::round(sampleRate / targetFramesPerSecond)));
    result.framesPerSecond = sampleRate / hop;
    const auto window = hop * 2;
    const auto frames = audio.getNumSamples() / hop;
    result.envelope.resize(static_cast<size_t>(frames));

    double previousRms = 0.0;
    for (int frame = 0; frame < frames; ++frame)
    {
        const auto start = frame * hop;
        double square = 0.0;
        double highFrequency = 0.0;
        const auto end = juce::jmin(audio.getNumSamples(), start + window);
        // Reset per frame: carrying the previous frame's last sample across the
        // 50%-overlapped boundary injects a spurious step into every frame.
        auto previousSample = static_cast<double>(AudioUtils::monoSample(audio, start));
        for (int sample = start; sample < end; ++sample)
        {
            const auto value = static_cast<double>(AudioUtils::monoSample(audio, sample));
            square += value * value;
            highFrequency += std::abs(value - previousSample);
            previousSample = value;
        }
        const auto count = juce::jmax(1, end - start);
        const auto rms = std::sqrt(square / count);
        const auto flux = juce::jmax(0.0, rms - previousRms) * 5.0 + highFrequency / count * 0.18;
        result.envelope[static_cast<size_t>(frame)] = static_cast<float>(flux);
        previousRms = rms;
    }

    const auto smooth = MathUtils::movingAverage(result.envelope, 1);
    const auto localMean = MathUtils::movingAverage(smooth, 24);
    for (size_t i = 0; i < result.envelope.size(); ++i)
        result.envelope[i] = juce::jmax(0.0f, smooth[i] - localMean[i] * 0.72f);
    MathUtils::normalize(result.envelope);
    return result;
}

double TempoAnalyzer::selectMusicalCandidate(const std::vector<std::pair<double, float>>& candidates)
{
    double bestBpm = 0.0;
    float bestScore = -1.0f;
    for (const auto& [bpm, rawScore] : candidates)
    {
        auto score = rawScore;
        if (bpm >= 78.0 && bpm <= 165.0) score *= 1.08f;
        if (bpm < 70.0 || bpm > 190.0) score *= 0.83f;
        if (bpm >= 118.0 && bpm <= 140.0) score *= 1.025f;
        if (score > bestScore)
        {
            bestScore = score;
            bestBpm = bpm;
        }
    }
    return bestBpm;
}

TempoResult TempoAnalyzer::analyze(const juce::AudioBuffer<float>& audio,
                                   double sampleRate,
                                   const std::atomic_bool* shouldCancel) const
{
    TempoResult result;
    const auto onset = onsetEnvelope(audio, sampleRate);
    if (onset.envelope.size() < 128 || onset.framesPerSecond <= 0.0) return result;

    const auto minLag = static_cast<int>(std::floor(onset.framesPerSecond * 60.0 / 210.0));
    const auto maxLag = static_cast<int>(std::ceil(onset.framesPerSecond * 60.0 / 55.0));

    // Low-pass the envelope before correlating. The fastest tempo we look for is
    // 210 BPM (3.5 beats/s), but the raw envelope also carries much faster
    // ripple - most importantly the amplitude beating between the partials of
    // sustained material, which for a held chord sits in the tens of Hz. That
    // ripple builds its own autocorrelation comb, and a comb tooth near the beat
    // lag can outscore the beat itself. A ~30 ms average leaves a 128 BPM beat
    // period at ~97% while cutting a 40 Hz ripple to ~10%. The unsmoothed
    // envelope is kept for the beat/bar phase search below, which needs the
    // sharper transients.
    const auto smoothingRadius = juce::jmax(1, static_cast<int>(std::lround(onset.framesPerSecond * 0.03)));
    const auto tempoEnvelope = MathUtils::movingAverage(onset.envelope, smoothingRadius);

    std::vector<std::pair<double, float>> scored;
    std::vector<float> scoreByLag(static_cast<size_t>(maxLag - minLag + 1), 0.0f);
    scored.reserve(static_cast<size_t>(maxLag - minLag + 1));
    for (int lag = minLag; lag <= maxLag; ++lag)
    {
        if (shouldCancel != nullptr && shouldCancel->load()) return {};
        auto score = MathUtils::normalizedCorrelation(tempoEnvelope, lag);
        if (lag * 2 <= maxLag) score += 0.32f * MathUtils::normalizedCorrelation(tempoEnvelope, lag * 2);
        if (lag / 2 >= minLag) score += 0.12f * MathUtils::normalizedCorrelation(tempoEnvelope, lag / 2);
        scoreByLag[static_cast<size_t>(lag - minLag)] = score;
        scored.emplace_back(60.0 * onset.framesPerSecond / lag, score);
    }

    std::sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    std::vector<std::pair<double, float>> peaks;
    for (const auto& candidate : scored)
    {
        const auto unique = std::none_of(peaks.begin(), peaks.end(), [&](const auto& p)
        {
            return std::abs(std::log2(candidate.first / p.first)) < 0.018;
        });
        if (unique) peaks.push_back(candidate);
        if (peaks.size() == 8) break;
    }

    const auto coarseBpm = selectMusicalCandidate(peaks);
    if (coarseBpm <= 0.0) return result;
    result.bpm = coarseBpm;

    // Confidence is scored against the coarse candidate list, before the peak is
    // interpolated below - otherwise the refined BPM no longer matches any entry.
    auto selectedScore = 0.0f;
    for (const auto& candidate : peaks)
        if (std::abs(candidate.first - coarseBpm) < 0.5) selectedScore = candidate.second;
    const auto nextScore = peaks.size() > 1 ? peaks[1].second : 0.0f;
    const auto separation = juce::jmax(0.0f, selectedScore - nextScore * 0.78f);
    result.confidence = juce::jlimit(0.12f, 0.96f, 0.22f + selectedScore * 0.48f + separation * 0.45f);

    // Autocorrelation only samples integer lags, so the raw estimate is
    // quantised: near 128 BPM at ~200 fps, neighbouring lags are ~1.4 BPM apart,
    // which is far too coarse to be useful for beatmatching. Fit a parabola
    // through the winning lag and its two neighbours to recover a sub-frame
    // period, which is what makes a two-decimal BPM meaningful.
    const auto coarseLag = static_cast<int>(std::lround(60.0 * onset.framesPerSecond / coarseBpm));
    if (coarseLag > minLag && coarseLag < maxLag)
    {
        const auto index = static_cast<size_t>(coarseLag - minLag);
        const auto before = static_cast<double>(scoreByLag[index - 1]);
        const auto centre = static_cast<double>(scoreByLag[index]);
        const auto after = static_cast<double>(scoreByLag[index + 1]);
        const auto curvature = before - 2.0 * centre + after;
        if (curvature < -1.0e-9) // concave, i.e. a genuine maximum
        {
            const auto offset = juce::jlimit(-0.5, 0.5, 0.5 * (before - after) / curvature);
            const auto refinedLag = static_cast<double>(coarseLag) + offset;
            if (refinedLag > 0.0) result.bpm = 60.0 * onset.framesPerSecond / refinedLag;
        }
    }

    for (double multiplier : { 0.5, 1.0, 2.0 })
    {
        const auto candidate = result.bpm * multiplier;
        if (candidate >= 35.0 && candidate <= 300.0)
            result.candidates.push_back(candidate);
    }

    // Beat phase search. The beat period is almost never a whole number of
    // analysis frames (93.54 at 128 BPM and ~200 fps), so the comb must advance
    // by the fractional period. Stepping by a rounded integer instead drifts by
    // the rounding error on every beat - over a three-minute track that is more
    // than a full beat of accumulated error, which flattens the phase scores and
    // makes the chosen first beat effectively arbitrary. That in turn misaligns
    // the downbeat, the bar grid, the phrase grid and every section boundary.
    const auto framesPerBeat = onset.framesPerSecond * 60.0 / result.bpm;
    const auto phaseCandidates = juce::jmax(1, static_cast<int>(std::ceil(framesPerBeat)));
    double bestPhaseScore = -1.0;
    int bestPhase = 0;
    for (int phase = 0; phase < phaseCandidates; ++phase)
    {
        double score = 0.0;
        for (double position = phase; position < static_cast<double>(onset.envelope.size()); position += framesPerBeat)
        {
            const auto index = static_cast<size_t>(std::lround(position));
            if (index < onset.envelope.size()) score += onset.envelope[index];
        }
        if (score > bestPhaseScore) { bestPhaseScore = score; bestPhase = phase; }
    }

    result.firstBeatSeconds = bestPhase / onset.framesPerSecond;
    const auto beatSeconds = 60.0 / result.bpm;
    while (result.firstBeatSeconds > beatSeconds) result.firstBeatSeconds -= beatSeconds;
    for (double beat = result.firstBeatSeconds; beat < static_cast<double>(audio.getNumSamples()) / sampleRate; beat += beatSeconds)
        result.beatsSeconds.push_back(beat);

    std::array<double, 4> barPhaseScores {};
    for (size_t beat = 0; beat < result.beatsSeconds.size(); ++beat)
    {
        const auto frame = static_cast<size_t>(std::round(result.beatsSeconds[beat] * onset.framesPerSecond));
        if (frame < onset.envelope.size())
            barPhaseScores[beat % 4] += onset.envelope[frame];
    }
    const auto phase = static_cast<int>(std::distance(barPhaseScores.begin(), std::max_element(barPhaseScores.begin(), barPhaseScores.end())));
    result.downbeatSeconds = result.firstBeatSeconds + phase * beatSeconds;
    result.downbeatConfidence = juce::jlimit(0.15f, 0.78f, result.confidence * 0.72f);
    return result;
}
}

