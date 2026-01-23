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
