#include "BpmDetector.h"
#include "../../lib/minibpm/MiniBpm.h"

#include <cmath>
#include <algorithm>

namespace fk2 {

BpmResult BpmDetector::analyze(juce::AudioFormatReader* reader) {
    if (reader == nullptr) {
        return {};
    }

    const auto sampleRate = static_cast<float>(reader->sampleRate);
    const auto totalSamples = static_cast<int64_t>(reader->lengthInSamples);

    // Limit analysis to first 60 seconds for memory optimization
    const int64_t maxSamples = static_cast<int64_t>(kMaxAnalysisSeconds * sampleRate);
    const int samplesToRead = static_cast<int>(std::min(totalSamples, maxSamples));

    // Read into mono buffer (MiniBPM requires single channel)
    juce::AudioBuffer<float> buffer(1, samplesToRead);

    // Read left channel only (or mono if single channel source)
    if (!reader->read(&buffer, 0, samplesToRead, 0, true, false)) {
        return {};
    }

    // If stereo, we already only read left channel which is fine for tempo estimation

    // Create MiniBPM estimator
    breakfastquay::MiniBPM bpm(sampleRate);
    bpm.setBPMRange(kMinBpm, kMaxBpm);

    // Process the audio
    double estimatedBpm = bpm.estimateTempoOfSamples(
        buffer.getReadPointer(0), samplesToRead);

    // Get candidates for confidence calculation
    std::vector<double> candidates = bpm.getTempoCandidates();

    // Calculate confidence
    double conf = calculateConfidence(candidates);
    bool lowConf = conf < kLowConfidenceThreshold;

    // Find first beat position
    double firstBeat = findFirstBeat(reader, estimatedBpm);

    // Snap to nearest musical BPM value
    double snappedBpm = snapToMusicalBpm(estimatedBpm);

    return { snappedBpm, conf, lowConf, firstBeat };
}

double BpmDetector::snapToMusicalBpm(double rawBpm) {
    // Most music is at whole BPMs (128, 140, 174) or occasionally halves (87.5, 174.5)
    // Round to nearest 0.5, then check if close enough to a whole number

    // Round to nearest 0.5
    double snappedToHalf = std::round(rawBpm * 2.0) / 2.0;

    // If the half value is very close to a whole number (within 0.1), use the whole
    double nearestWhole = std::round(rawBpm);
    if (std::abs(snappedToHalf - nearestWhole) < 0.1) {
        return nearestWhole;
    }

    return snappedToHalf;
}

double BpmDetector::calculateConfidence(const std::vector<double>& candidates) {
    // Single or no candidates = high confidence (clear result)
    if (candidates.size() < 2) {
        return 1.0;
    }

    // Compare top candidate to runner-up
    double top = candidates[0];
    double second = candidates[1];

    // Check if second is likely a half/double tempo error
    // These are problematic cases that should lower confidence
    double ratio = (second > top) ? (second / top) : (top / second);
    bool isHarmonicRelation = (std::abs(ratio - 2.0) < 0.1) || (std::abs(ratio - 0.5) < 0.05);

    if (isHarmonicRelation) {
        // Half/double relationship indicates tempo ambiguity
        return 0.5;
    }

    // If difference is small (<2% of BPM), tempos are similar = lower confidence
    // If difference is large (>10% of BPM), clear winner = high confidence
    double diff = std::abs(top - second);
    double avgBpm = (top + second) / 2.0;
    double normalizedDiff = diff / avgBpm;

    // Scale to 0-1 range: 0% diff -> 0.0, 10%+ diff -> 1.0
    return juce::jlimit(0.0, 1.0, normalizedDiff * 10.0);
}

double BpmDetector::findFirstBeat(juce::AudioFormatReader* reader, double bpm) {
    if (reader == nullptr || bpm <= 0.0) {
        return 0.0;
    }

    const double sampleRate = reader->sampleRate;
    const int windowSizeSamples = 1024;
    const int hopSizeSamples = 256;

    // Scan first 10 seconds
    const int maxSamples = static_cast<int>(kFirstBeatSearchSeconds * sampleRate);
    const int numWindows = maxSamples / hopSizeSamples;

    juce::AudioBuffer<float> buffer(1, windowSizeSamples);
    std::vector<float> energyProfile;
    energyProfile.reserve(static_cast<size_t>(numWindows));

    for (int i = 0; i < numWindows; ++i) {
        const int startSample = i * hopSizeSamples;

        // Ensure we don't read past file length
        if (startSample + windowSizeSamples > static_cast<int>(reader->lengthInSamples)) {
            break;
        }

        buffer.clear();
        reader->read(&buffer, 0, windowSizeSamples, startSample, true, false);

        const float energy = buffer.getRMSLevel(0, 0, windowSizeSamples);
        energyProfile.push_back(energy);
    }

    if (energyProfile.empty()) {
        return 0.0;
    }

    // Find first significant spike (above threshold)
    const float maxEnergy = *std::max_element(energyProfile.begin(), energyProfile.end());
    const float threshold = maxEnergy * 0.3f; // 30% of max

    for (size_t i = 0; i < energyProfile.size(); ++i) {
        if (energyProfile[i] > threshold) {
            // This is roughly where the first beat is
            const double timeSeconds = (static_cast<double>(i) * hopSizeSamples) / sampleRate;

            // Quantize to beat grid
            const double beatPeriod = 60.0 / bpm;
            const double quantizedTime = std::round(timeSeconds / beatPeriod) * beatPeriod;

            return quantizedTime;
        }
    }

    return 0.0; // Default to track start
}

} // namespace fk2
