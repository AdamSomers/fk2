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

    juce::AudioBuffer<float> buffer(1, windowSizeSamples);
    std::vector<float> energyProfile;
    energyProfile.reserve(static_cast<size_t>(maxSamples / hopSizeSamples));

    // Build energy profile
    for (int startSample = 0;
         startSample + windowSizeSamples < maxSamples &&
         startSample + windowSizeSamples < static_cast<int>(reader->lengthInSamples);
         startSample += hopSizeSamples)
    {
        buffer.clear();
        reader->read(&buffer, 0, windowSizeSamples, startSample, true, false);
        float energy = buffer.getRMSLevel(0, 0, windowSizeSamples);
        energyProfile.push_back(energy);
    }

    if (energyProfile.empty()) {
        return 0.0;
    }

    // Establish thresholds
    float maxEnergy = *std::max_element(energyProfile.begin(), energyProfile.end());

    // Silence threshold: anything below 5% of max is considered silence
    float silenceThreshold = maxEnergy * 0.05f;

    // Transient threshold: significant spike is 30% of max
    float transientThreshold = maxEnergy * 0.3f;

    // Phase 1: Find first non-silent frame
    size_t firstNonSilent = 0;
    for (size_t i = 0; i < energyProfile.size(); ++i) {
        if (energyProfile[i] > silenceThreshold) {
            firstNonSilent = i;
            break;
        }
    }

    // Phase 2: From first non-silent frame, find first significant transient
    for (size_t i = firstNonSilent; i < energyProfile.size(); ++i) {
        if (energyProfile[i] > transientThreshold) {
            // Found first meaningful transient (likely the first kick)
            double timeSeconds = (static_cast<double>(i) * hopSizeSamples) / sampleRate;

            // Quantize to beat grid
            double beatPeriod = 60.0 / bpm;
            double quantizedTime = std::round(timeSeconds / beatPeriod) * beatPeriod;

            // Ensure we don't return negative time
            return std::max(0.0, quantizedTime);
        }
    }

    // Fallback: if no transient above threshold found, use first non-silent frame
    if (firstNonSilent > 0) {
        double timeSeconds = (static_cast<double>(firstNonSilent) * hopSizeSamples) / sampleRate;
        double beatPeriod = 60.0 / bpm;
        return std::max(0.0, std::round(timeSeconds / beatPeriod) * beatPeriod);
    }

    // Track starts immediately (no leading silence detected)
    return 0.0;
}

} // namespace fk2
