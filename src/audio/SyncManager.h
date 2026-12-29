#pragma once

#include "BeatGrid.h"
#include <atomic>

namespace fk2 {

/**
 * DeckIndex for sync layer - separate from DeckId used elsewhere.
 * Used for master/slave designation and sync state tracking.
 */
enum class DeckIndex : int {
    A = 0,
    B = 1,
    None = -1
};

/**
 * Central authority for tempo sync coordination.
 *
 * Manages:
 * - Master deck designation (which deck sets the tempo)
 * - Per-deck sync enabled state
 * - Playback rate calculation to match master BPM
 * - Beat/bar phase calculation for visual sync indicators
 *
 * All state is atomic for lock-free access from both UI and audio threads.
 * Uses memory_order_relaxed for reads (audio thread read-heavy pattern).
 */
class SyncManager {
public:
    SyncManager();
    ~SyncManager() = default;

    // Master deck designation
    void setMasterDeck(DeckIndex deck);
    DeckIndex getMasterDeck() const;

    // Per-deck sync toggle
    void setSyncEnabled(DeckIndex deck, bool enabled);
    bool isSyncEnabled(DeckIndex deck) const;

    // Copies the grid's values, so the caller may change or free it afterwards.
    // Call again whenever the grid changes. nullptr clears the deck's grid.
    void setBeatGrid(DeckIndex deck, const BeatGrid* grid);

    /**
     * Calculate playback rate to match master BPM.
     *
     * @param deck The deck requesting rate adjustment
     * @param deckBaseBpm The deck's native track BPM
     * @return Rate multiplier (masterBpm / deckBaseBpm), or 1.0 if no adjustment needed
     *
     * Returns 1.0 if:
     * - deck is master (master defines tempo)
     * - sync not enabled for deck
     * - no master set
     * - invalid BPM values
     */
    double getSyncedPlaybackRate(DeckIndex deck, double deckBaseBpm) const;

    /**
     * Get beat phase for a deck (0.0-1.0).
     * Phase 0.0 is on the beat, 0.5 is halfway between beats.
     */
    double getBeatPhase(DeckIndex deck, double positionSeconds) const;

    /**
     * Get bar phase for a deck (0.0-4.0).
     * Phase 0.0 is on the downbeat, 1.0 is beat 2, etc.
     * Accounts for downbeatPosition offset.
     */
    double getBarPhase(DeckIndex deck, double positionSeconds) const;

    /**
     * Get time of next downbeat on master deck.
     * Used for quantized launch timing.
     */
    double getNextMasterDownbeat(double masterPosition) const;

    /**
     * Get quantized start position for slave deck launch.
     * Returns time of next master downbeat for synchronized starts.
     *
     * @param masterPosition Current master playback position
     * @param slaveStartBeatIndex Reserved for future beat-offset starts (ignored)
     */
    double getQuantizedStartPosition(double masterPosition, int slaveStartBeatIndex = 0) const;

    /**
     * Get a copy of the beat grid for a deck. Safe on the audio thread.
     * hasValidGrid() is false on the copy if no grid is set.
     */
    BeatGrid getBeatGrid(DeckIndex deck) const;

    // Sync launch quantization: beat (fast) vs downbeat (musical)
    void setSyncToDownbeat(bool toDownbeat);
    bool isSyncToDownbeat() const;

    /**
     * Get time of next beat on master deck (not necessarily downbeat).
     * Used for beat-quantized launch timing (faster than downbeat).
     */
    double getNextMasterBeat(double masterPosition) const;

    // =========================================================================
    // Sample-based methods for sample-accurate sync
    // =========================================================================

    /**
     * Get sample position of next beat on master deck.
     * @param masterSamplePosition Current master position in samples
     * @param sampleRate The sample rate for calculations
     * @return Sample position of next master beat
     */
    int64_t getNextMasterBeatSample(int64_t masterSamplePosition, double sampleRate) const;

    /**
     * Get quantized start sample for slave deck launch.
     * Uses syncToDownbeat setting to determine beat vs downbeat quantization.
     * @param masterSamplePosition Current master position in samples
     * @param sampleRate The sample rate for calculations
     * @return Sample position for quantized slave launch
     */
    int64_t getQuantizedStartSample(int64_t masterSamplePosition, double sampleRate) const;

    /**
     * Get sample position of next downbeat on master deck.
     * @param masterSamplePosition Current master position in samples
     * @param sampleRate The sample rate for calculations
     * @return Sample position of next master downbeat
     */
    int64_t getNextMasterDownbeatSample(int64_t masterSamplePosition, double sampleRate) const;

private:

    // All atomic for lock-free UI/audio thread access
    std::atomic<int> masterDeck_;           // Stored as int, cast to DeckIndex
    std::atomic<bool> syncEnabledA_;
    std::atomic<bool> syncEnabledB_;
    struct GridValues {
        std::atomic<double> bpm { 0.0 };  // 0 = no grid
        std::atomic<double> firstBeatTime { 0.0 };
        std::atomic<int> downbeatPosition { 0 };
    };
    GridValues gridA_;
    GridValues gridB_;
    std::atomic<bool> syncToDownbeat_ { false };  // Default: next beat (fast), true = downbeat (musical)
};

} // namespace fk2
