#pragma once

#include <JuceHeader.h>
#include <vector>

namespace fk2 {

/**
 * Beat grid data model for a track.
 *
 * Stores BPM, first beat offset, and downbeat position.
 * Calculates beat times on demand rather than storing all positions.
 * Always assumes 4/4 time signature (beatsPerBar = 4).
 *
 * Listener interface allows auto-save when grid changes.
 */
class BeatGrid {
public:
    BeatGrid() = default;
    BeatGrid(double bpm, double firstBeatTime = 0.0, int downbeatPosition = 0);
    ~BeatGrid() = default;

    // Core properties
    double getBpm() const { return bpm_; }
    double getFirstBeatTime() const { return firstBeatTime_; }
    int getDownbeatPosition() const { return downbeatPosition_; }

    // Setters (trigger listener callbacks)
    void setBpm(double newBpm);
    void setFirstBeatTime(double time);
    void setDownbeatPosition(int position);

    /**
     * Shift entire grid by deltaSeconds.
     * Positive = shift later, negative = shift earlier.
     */
    void shiftGrid(double deltaSeconds);

    /**
     * Get the time in seconds for a specific beat index.
     * Beat 0 is at firstBeatTime, beat 1 is one beat period later, etc.
     * Negative indices are valid (before first beat).
     */
    double getBeatTimeAt(int beatIndex) const;

    /**
     * Get the nearest beat index for a given time.
     * Rounds to nearest beat.
     */
    int getBeatIndexAtTime(double time) const;

    /**
     * Get the last beat at or before a given time (never rounds up).
     * Use this, not getBeatIndexAtTime, when looking for the next beat.
     */
    int getBeatIndexAtOrBefore(double time) const;

    /**
     * Get the sample position for a specific beat index.
     * @param beatIndex The beat index (0 = first beat, negative allowed)
     * @param sampleRate The sample rate for conversion
     * @return Sample position as int64_t for sample-accurate timing
     */
    int64_t getBeatSampleAt(int beatIndex, double sampleRate) const;

    /**
     * Get the beat index at a given sample position.
     * @param samplePosition The sample position
     * @param sampleRate The sample rate for conversion
     * @return The nearest beat index
     */
    int getBeatIndexAtSample(int64_t samplePosition, double sampleRate) const;

    /**
     * Get all beat times within a time range (inclusive).
     * Efficient for rendering visible beat markers.
     */
    std::vector<double> getBeatsInRange(double startTime, double endTime) const;

    /**
     * Check if a beat index is a downbeat (beat 1 of a bar).
     * Accounts for downbeatPosition offset.
     */
    bool isDownbeat(int beatIndex) const;

    /**
     * Check if the grid has valid BPM data.
     * Returns true if BPM is greater than zero.
     */
    bool hasValidGrid() const { return bpm_ > 0.0; }

    /**
     * Get the nearest beat time to a given time.
     * Convenience method that combines getBeatIndexAtTime and getBeatTimeAt.
     */
    double getNearestBeatTime(double time) const;

    /**
     * Listener interface for beat grid changes.
     * Implement to auto-save changes to sidecar file.
     */
    struct Listener {
        virtual ~Listener() = default;
        virtual void beatGridChanged(const BeatGrid& grid) = 0;
    };

    void addListener(Listener* listener);
    void removeListener(Listener* listener);

private:
    void notifyListeners();

    double bpm_ = 120.0;
    double firstBeatTime_ = 0.0;  ///< Phase offset in seconds
    int downbeatPosition_ = 0;    ///< Which beat (0-3) is "beat 1"

    static constexpr int kBeatsPerBar = 4; ///< Always 4/4 time

    std::vector<Listener*> listeners_;
};

} // namespace fk2
