#pragma once

#include <JuceHeader.h>
#include "BpmDetector.h"

namespace fk2 {

/**
 * Track metadata stored in .fk2 sidecar JSON files.
 *
 * Sidecar files travel with audio files and store:
 * - BPM and beat grid information
 * - User edits and confidence scores
 * - Reserved fields for future features (cue points, etc.)
 *
 * File format includes version field for forward compatibility.
 */
struct TrackMetadata {
    // BPM and beat grid
    double bpm = 0.0;               ///< Detected or user-entered BPM
    double firstBeatTime = 0.0;     ///< First beat position in seconds
    int downbeatPosition = 0;       ///< Which beat (0-3) is "beat 1"
    bool bpmUserEdited = false;     ///< True if user manually entered BPM
    double bpmConfidence = 0.0;     ///< Detection confidence (0.0-1.0)

    /** Format version of the file this was read from. 0 = no file. */
    int version = 0;

    /**
     * True if there is no BPM yet, or it came from the old detector (before version 3),
     * which misplaced the first beat, and nobody has corrected it by hand since.
     */
    bool needsAnalysis() const { return !hasValidBpm() || (!bpmUserEdited && version < 3); }

    /** Replace the BPM and grid with a detector result. The cue point is kept. */
    void setDetected(const BpmResult& result);

    // Cue point
    double cuePoint = -1.0;         ///< Cue point position in seconds (-1.0 = use first beat)

    /**
     * Get sidecar file path for an audio file.
     * Returns audio file path with .fk2 extension.
     *
     * Example: /music/track.wav -> /music/track.fk2
     */
    static juce::File getSidecarPath(const juce::File& audioFile);

    /**
     * Load metadata from sidecar file.
     * Returns default metadata if file doesn't exist or is corrupt.
     */
    static TrackMetadata loadFromFile(const juce::File& sidecarFile);

    /**
     * Save metadata to sidecar file.
     * Includes format version for forward compatibility.
     * Writes to temp file then renames for atomic operation.
     */
    void saveToFile(const juce::File& sidecarFile) const;

    /**
     * Check if metadata has valid BPM (non-zero).
     */
    bool hasValidBpm() const { return bpm > 0.0; }

private:
    // Current sidecar format version
    static constexpr int kFormatVersion = 3;
};

} // namespace fk2
