#pragma once

#include <JuceHeader.h>
#include <functional>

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
 * BPM and first-beat detector for steady 4/4 music.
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
     * Reads up to two minutes, starting a quarter of the way in for longer tracks so a
     * beatless intro does not decide the tempo. Blocking - call off the audio thread.
     * Assumes one steady tempo for the whole track.
     *
     * @param reader The audio format reader to analyze (not owned)
     * @param shouldStop Checked while reading; return true to give up and get an empty result
     * @return BpmResult with estimated BPM, confidence, and first beat time
     */
    BpmResult analyze(juce::AudioFormatReader* reader, const std::function<bool()>& shouldStop = {});

    /**
     * Snap to a whole or half BPM when the measurement is within 0.05 of one.
     * Otherwise keep the measured value to two decimals, so tracks that really are
     * at an odd tempo do not drift.
     */
    static double snapToMusicalBpm(double rawBpm);

private:
    /**
     * Time of the first clearly audible hit in the first 10 seconds.
     */
    double findFirstTransient(juce::AudioFormatReader* reader);

    // DJ music BPM range
    static constexpr double kMinBpm = 55.0;
    static constexpr double kMaxBpm = 190.0;

    // Low confidence threshold
    static constexpr double kLowConfidenceThreshold = 0.7;

    // Longest stretch of audio to analyze
    static constexpr double kMaxAnalysisSeconds = 120.0;

    // First beat detection window (10 seconds)
    static constexpr double kFirstBeatSearchSeconds = 10.0;
};

} // namespace fk2
