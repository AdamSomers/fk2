#pragma once
#include <atomic>

//==============================================================================
/**
 * MeterLevels - Lock-free audio level storage for UI/audio thread communication
 *
 * This follows the producer-consumer pattern established in MixerParameters:
 * - Audio thread (producer): Updates levels via atomic writes
 * - UI thread (consumer): Reads levels via atomic reads
 *
 * All operations use std::memory_order_relaxed since:
 * - We only need eventual visibility, not strict ordering
 * - Peak values use compare-and-swap to preserve maximum
 * - consumePeak() atomically reads and resets for proper peak hold behavior
 *
 * No locks, no allocations - safe for real-time audio thread use.
 */

//==============================================================================
/**
 * ChannelLevels - Per-channel peak and RMS storage
 *
 * Peak: Instantaneous maximum sample magnitude (0.0 to 1.0+)
 *       Uses compare-and-swap to only update if new value is higher
 *       consumePeak() reads and resets for UI peak hold display
 *
 * RMS: Root mean square level (0.0 to 1.0+)
 *      Simple store/load for continuous level display
 */
struct ChannelLevels
{
    std::atomic<float> peak { 0.0f };
    std::atomic<float> rms { 0.0f };

    //--------------------------------------------------------------------------
    // Audio thread: Update levels (called every audio block)
    void update(float newPeak, float newRms)
    {
        // RMS: simple relaxed store (latest value wins)
        rms.store(newRms, std::memory_order_relaxed);

        // Peak: compare-and-swap to keep maximum value
        // This allows peak to accumulate between UI reads
        float currentPeak = peak.load(std::memory_order_relaxed);
        while (newPeak > currentPeak)
        {
            if (peak.compare_exchange_weak(currentPeak, newPeak, std::memory_order_relaxed))
                break;
            // currentPeak updated by compare_exchange_weak on failure
        }
    }

    //--------------------------------------------------------------------------
    // UI thread: Read and reset peak (for peak hold meters)
    float consumePeak()
    {
        return peak.exchange(0.0f, std::memory_order_relaxed);
    }

    //--------------------------------------------------------------------------
    // UI thread: Read current RMS level
    float getRms() const
    {
        return rms.load(std::memory_order_relaxed);
    }
};

//==============================================================================
/**
 * MeterLevels - Complete metering state for dual-deck mixer
 *
 * Provides stereo level storage for:
 * - Deck A (post-fader levels)
 * - Deck B (post-fader levels)
 * - Master output (post-mix levels)
 * - Clip detection flag
 *
 * Array indices: 0 = Left, 1 = Right
 */
struct MeterLevels
{
    //--------------------------------------------------------------------------
    // Per-deck levels (post-fader, shows deck output after volume fader applied)
    ChannelLevels deckA[2];  // [0]=L, [1]=R
    ChannelLevels deckB[2];  // [0]=L, [1]=R

    //--------------------------------------------------------------------------
    // Master output levels (post-mix, what goes to speakers)
    ChannelLevels master[2]; // [0]=L, [1]=R

    //--------------------------------------------------------------------------
    // Clip detection: true if master output >= 1.0
    // UI should display warning when true, then reset after displaying
    std::atomic<bool> masterClipped { false };

    //--------------------------------------------------------------------------
    // UI thread: Check and reset clip flag
    bool consumeClipped()
    {
        return masterClipped.exchange(false, std::memory_order_relaxed);
    }
};
