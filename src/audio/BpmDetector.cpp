#include "BpmDetector.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace fk2 {

namespace {

constexpr int kHop = 64;  // envelope resolution in samples (about 1.5 ms at 44.1 kHz)

/** How much louder each hop is than the one before it: high at the start of a hit. */
std::vector<float> readOnsetEnvelope(juce::AudioFormatReader& reader, int64_t start, int64_t numSamples,
                                       const std::function<bool()>& shouldStop = {})
{
    constexpr int kChunk = kHop * 1024;
    juce::AudioBuffer<float> buffer(2, kChunk);
    std::vector<float> onsets;
    onsets.reserve(static_cast<size_t>(numSamples / kHop));

    float smoothed = 0.0f;
    for (int64_t pos = 0; pos + kChunk <= numSamples; pos += kChunk) {
        if (shouldStop && shouldStop())
            return {};
        if (!reader.read(&buffer, 0, kChunk, start + pos, true, true))
            break;

        const float* left = buffer.getReadPointer(0);
        const float* right = buffer.getReadPointer(reader.numChannels > 1 ? 1 : 0);
        for (int hop = 0; hop < kChunk; hop += kHop) {
            float energy = 0.0f;
            for (int i = hop; i < hop + kHop; ++i)
                energy += left[i] * left[i] + right[i] * right[i];

            const float level = std::sqrt(energy / (2.0f * kHop));
            onsets.push_back(std::max(0.0f, level - smoothed));
            smoothed += 0.3f * (level - smoothed);
        }
    }
    return onsets;
}

/** Strength and phase of a steady pulse at one tempo. */
std::complex<double> pulseAt(const std::vector<float>& onsets, double hopsPerSecond, double bpm)
{
    const double step = -juce::MathConstants<double>::twoPi * bpm / 60.0 / hopsPerSecond;
    const std::complex<double> rotation(std::cos(step), std::sin(step));
    std::complex<double> phasor(1.0, 0.0), sum(0.0, 0.0);
    for (const float onset : onsets) {
        sum += static_cast<double>(onset) * phasor;
        phasor *= rotation;
    }
    return sum;
}

} // namespace

BpmResult BpmDetector::analyze(juce::AudioFormatReader* reader, const std::function<bool()>& shouldStop)
{
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return {};

    const double sampleRate = reader->sampleRate;
    const int64_t total = reader->lengthInSamples;
    const int64_t length = std::min(total, static_cast<int64_t>(kMaxAnalysisSeconds * sampleRate));
    const int64_t start = std::min(total / 4, total - length);
    const double hopsPerSecond = sampleRate / kHop;

    const auto onsets = readOnsetEnvelope(*reader, start, length, shouldStop);
    double onsetSum = 0.0;
    for (const float onset : onsets)
        onsetSum += onset;
    if (onsets.empty() || onsetSum <= 0.0)
        return {};

    // Coarse search on a thinned-out envelope. The step is finer than the width of a
    // tempo peak (60 / seconds analysed), so no tempo can fall between two steps.
    constexpr int kThin = 8;
    std::vector<float> thin(onsets.size() / kThin, 0.0f);
    for (size_t i = 0; i < thin.size() * kThin; ++i)
        thin[i / kThin] += onsets[i];

    constexpr double kCoarseStep = 0.2;
    const int numSteps = static_cast<int>((kMaxBpm - kMinBpm) / kCoarseStep) + 1;
    std::vector<double> strength(static_cast<size_t>(numSteps));
    for (int i = 0; i < numSteps; ++i)
        strength[static_cast<size_t>(i)] = std::abs(pulseAt(thin, hopsPerSecond / kThin, kMinBpm + i * kCoarseStep));

    const auto best = std::max_element(strength.begin(), strength.end());
    const double coarseBpm = kMinBpm + kCoarseStep * static_cast<double>(best - strength.begin());

    // Fine search around the winner
    double rawBpm = coarseBpm, bestStrength = 0.0;
    for (double step : { 0.02, 0.002 }) {
        const double centre = rawBpm;
        for (int i = -10; i <= 10; ++i) {
            const double bpm = centre + i * step;
            const double s = std::abs(pulseAt(onsets, hopsPerSecond, bpm));
            if (s > bestStrength) {
                bestStrength = s;
                rawBpm = bpm;
            }
        }
    }
    const double bpm = snapToMusicalBpm(rawBpm);

    // Confidence: how far the winner stands above the best unrelated tempo
    double runnerUp = 0.0;
    for (int i = 0; i < numSteps; ++i) {
        if (std::abs(kMinBpm + i * kCoarseStep - rawBpm) > 3.0)
            runnerUp = std::max(runnerUp, strength[static_cast<size_t>(i)]);
    }
    const double confidence = juce::jlimit(0.0, 1.0, 2.0 * (1.0 - runnerUp / *best));

    // Fold the envelope onto one beat. Hits that repeat every beat pile up, and the
    // tallest pile is the kick.
    const double hopsPerBeat = hopsPerSecond * 60.0 / bpm;
    const int bins = std::max(1, static_cast<int>(hopsPerBeat));
    std::vector<double> folded(static_cast<size_t>(bins), 0.0);
    for (size_t i = 0; i < onsets.size(); ++i) {
        const double phase = std::fmod(static_cast<double>(i), hopsPerBeat) / hopsPerBeat;
        folded[static_cast<size_t>(std::min(bins - 1, static_cast<int>(phase * bins)))] += onsets[i];
    }
    const auto peak = std::max_element(folded.begin(), folded.end()) - folded.begin();

    // A hit spreads over a few bins. Walk back to where it starts.
    auto attack = peak;
    for (int back = 1; back < 8; ++back) {
        const auto bin = (peak - back + bins) % bins;
        if (folded[static_cast<size_t>(bin)] < 0.3 * folded[static_cast<size_t>(peak)])
            break;
        attack = peak - back;
    }

    const double beatPeriod = 60.0 / bpm;
    const double beatTime = static_cast<double>(start) / sampleRate
                          + static_cast<double>(attack) / bins * beatPeriod;

    // Of all the beats on that grid, call the one nearest the first audible hit beat one
    const double firstHit = findFirstTransient(reader);
    double firstBeat = beatTime + std::round((firstHit - beatTime) / beatPeriod) * beatPeriod;
    if (firstBeat < -0.005)
        firstBeat += beatPeriod;
    firstBeat = std::max(0.0, firstBeat);

    return { bpm, confidence, confidence < kLowConfidenceThreshold, firstBeat };
}

double BpmDetector::snapToMusicalBpm(double rawBpm)
{
    const double nearestHalf = std::round(rawBpm * 2.0) / 2.0;
    if (std::abs(rawBpm - nearestHalf) <= 0.05)
        return nearestHalf;

    return std::round(rawBpm * 100.0) / 100.0;
}

double BpmDetector::findFirstTransient(juce::AudioFormatReader* reader)
{
    const auto length = std::min(static_cast<int64_t>(reader->lengthInSamples),
                                 static_cast<int64_t>(kFirstBeatSearchSeconds * reader->sampleRate));
    const auto onsets = readOnsetEnvelope(*reader, 0, length);
    if (onsets.empty())
        return 0.0;

    const float threshold = 0.3f * *std::max_element(onsets.begin(), onsets.end());
    for (size_t i = 0; i < onsets.size(); ++i) {
        if (onsets[i] > threshold)
            return static_cast<double>(i) * kHop / reader->sampleRate;
    }
    return 0.0;
}

} // namespace fk2
