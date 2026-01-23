#pragma once

#include <JuceHeader.h>

namespace fk2 {

/**
 * Result of BPM detection analysis.
 */
struct BpmResult {
    double bpm = 0.0;           ///< Estimated BPM (e.g., 145.0)
    double confidence = 0.0;    ///< 0.0-1.0 derived from candidate spread
    bool lowConfidence = true;  ///< True if user should verify
    double firstBeatTime = 0.0; ///< Estimated first beat position in seconds
};

/**
 * BPM detector wrapper around MiniBPM library.
 *
 * Usage:
 *   BpmDetector detector;
 *   auto result = detector.analyze(reader);
 *   // result.bpm contains estimated tempo
 *   // result.confidence indicates reliability
 */
class BpmDetector {
public:
    BpmDetector() = default;
    ~BpmDetector() = default;

    /**
     * Analyze audio for BPM estimation.
     * Reads first 60 seconds into mono buffer for memory optimization.
     * This is a blocking operation - call from message thread during file load.
     * Result is snapped to nearest musical BPM (whole number or 0.5).
     *
     * @param reader The audio format reader to analyze (not owned)
     * @return BpmResult with estimated BPM, confidence, and first beat time
     */
    BpmResult analyze(juce::AudioFormatReader* reader);

    /**
     * Snap raw BPM to nearest musical value.
     * Most music is produced at whole BPMs (128, 140, 174) or halves (87.5).
     * Rounds to nearest 0.5 if within tolerance, otherwise to nearest integer.
     *
     * @param rawBpm The raw detected BPM
     * @return Snapped BPM value
     */
    static double snapToMusicalBpm(double rawBpm);

private:
    /**
     * Derive confidence from getTempoCandidates() spread.
     * High confidence = clear winner, low confidence = ambiguous candidates.
     */
    double calculateConfidence(const std::vector<double>& candidates);

    /**
     * Find first beat position using energy spike detection in first 10 seconds.
     * Returns time in seconds.
     */
    double findFirstBeat(juce::AudioFormatReader* reader, double bpm);

    // DJ music BPM range
    static constexpr float kMinBpm = 55.0f;
    static constexpr float kMaxBpm = 190.0f;

    // Low confidence threshold
    static constexpr double kLowConfidenceThreshold = 0.7;

    // Maximum samples to analyze (60 seconds at any sample rate)
    static constexpr double kMaxAnalysisSeconds = 60.0;

    // First beat detection window (10 seconds)
    static constexpr double kFirstBeatSearchSeconds = 10.0;
};

} // namespace fk2
