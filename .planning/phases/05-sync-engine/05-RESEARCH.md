# Phase 5: Sync Engine - Research

**Researched:** 2026-01-23
**Domain:** DJ tempo synchronization, phase-locked beat alignment, master/follower architecture
**Confidence:** HIGH

## Summary

This phase implements phase-locked tempo synchronization between decks: users can designate a deck as tempo master, toggle sync on other decks to slave them to the master tempo, and synced deck playback starts aligned to the master's next downbeat. The implementation builds on the existing lock-free architecture (atomic parameters, no locks in audio callback) and leverages the BeatGrid data model from Phase 4.

The sync engine has three core components: (1) playback rate calculation to match BPMs, (2) phase tracking to know beat positions in real-time, and (3) quantized launch to start playback on beat boundaries. The playback rate formula is straightforward: `slaveBPM * playbackRate = masterBPM`, so `playbackRate = masterBPM / slaveBPM`. Phase tracking requires converting the current audio position to a beat phase using the BeatGrid's offset and BPM. Quantized launch calculates when the master's next downbeat occurs and schedules the slave's playback start accordingly.

Professional DJ software (Mixxx, Serato, VirtualDJ, djay Pro) all implement sync with similar patterns: a master deck provides the reference tempo and phase, follower decks adjust their playback rate to match, and the beat position indicator shows where each deck is within the current bar. The key UX insight is that sync should "just work" when enabled - matching tempo instantly and aligning to the next downbeat on play.

**Primary recommendation:** Implement a SyncManager class that owns atomic sync state (master deck ID, per-deck sync enabled), provides lock-free tempo/phase queries, calculates slave playback rates, and determines quantized play times. Keep the audio thread completely lock-free - all sync calculations use atomic reads of BeatGrid data and current positions.

## Standard Stack

The established libraries/tools for this domain:

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| std::atomic | C++17 | Lock-free sync state | Audio thread must never block - atomics proven in Phase 1-2 |
| BeatGrid (existing) | - | Beat position calculation | Phase 4 provides getBeatTimeAt(), getBeatIndexAtTime(), isDownbeat() |
| ResamplingAudioSource | JUCE 8.x | Playback rate adjustment | Already used in DeckAudioSource, setResamplingRatio() for tempo match |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| juce::ToggleButton | 8.x | Sync toggle UI | Per-deck sync enable/disable button |
| juce::TextButton | 8.x | Master designation | Click to set deck as master |
| juce::Timer | 8.x | UI update polling | Refresh sync status indicators at 30Hz |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Custom SyncManager | Ableton Link | Link is network-oriented, overkill for local 2-deck sync |
| Atomic state | Message queue | Atomics simpler for read-heavy sync state, no queue overhead |
| Instant tempo match | Gradual pitch drift | User expects instant sync per professional DJ software UX |

**Installation:**
No additional libraries needed - builds entirely on existing JUCE and Phase 1-4 components.

## Architecture Patterns

### Recommended Project Structure

```
src/
├── audio/
│   ├── SyncManager.h/cpp       # NEW: Owns sync state, calculates rates
│   ├── DeckAudioSource.h/cpp   # Extended: sync-aware playback rate
│   ├── BeatGrid.h/cpp          # Existing: beat position calculations
│   └── AudioEngine.h/cpp       # Extended: owns SyncManager, coordinates decks
├── ui/
│   ├── SyncButton.h/cpp        # NEW: Per-deck sync toggle with master indicator
│   └── DeckComponent.h/cpp     # Extended: sync controls integration
```

### Pattern 1: SyncManager with Atomic State

**What:** Centralized sync state management with lock-free access
**When to use:** All sync operations - the single source of truth for sync state

```cpp
// SyncManager.h
#pragma once

#include <atomic>
#include "BeatGrid.h"

namespace fk2 {

enum class DeckIndex { A = 0, B = 1, None = -1 };

/**
 * SyncManager - Lock-free tempo/phase synchronization coordinator
 *
 * Owns:
 * - Which deck is master (or none)
 * - Which decks have sync enabled
 *
 * Provides:
 * - Playback rate for synced decks
 * - Phase offset for quantized launch
 * - Current beat phase for each deck
 */
class SyncManager {
public:
    SyncManager() = default;

    //=========================================================================
    // Master designation (call from UI thread)

    void setMasterDeck(DeckIndex deck);
    DeckIndex getMasterDeck() const;

    //=========================================================================
    // Per-deck sync enable (call from UI thread)

    void setSyncEnabled(DeckIndex deck, bool enabled);
    bool isSyncEnabled(DeckIndex deck) const;

    //=========================================================================
    // Beat grid references (set when tracks load)

    void setBeatGrid(DeckIndex deck, const BeatGrid* grid);

    //=========================================================================
    // Playback rate calculation (call from audio thread - lock-free)

    /**
     * Calculate the playback rate for a synced deck to match master tempo.
     * Returns 1.0 if deck is master, not synced, or no valid grids.
     */
    double getSyncedPlaybackRate(DeckIndex deck, double deckBaseBpm) const;

    //=========================================================================
    // Phase/beat position queries (lock-free)

    /**
     * Get current beat phase (0.0-1.0) for a deck at given position.
     * Phase 0.0 = on beat, 0.5 = between beats, etc.
     */
    double getBeatPhase(DeckIndex deck, double positionSeconds) const;

    /**
     * Get current bar phase (0.0-4.0) for 4/4 time.
     * Phase 0.0 = on downbeat, 1.0 = beat 2, etc.
     */
    double getBarPhase(DeckIndex deck, double positionSeconds) const;

    /**
     * Calculate time of next downbeat for master deck.
     * Used for quantized launch of synced decks.
     */
    double getNextMasterDownbeat(double currentMasterPosition) const;

    //=========================================================================
    // Quantized launch calculation

    /**
     * Calculate the position offset needed to start slave deck aligned
     * with master's next downbeat.
     *
     * @param masterPosition Current master deck position in seconds
     * @param slaveStartBeatIndex Beat index to start slave on (usually 0 or downbeat)
     * @return Position in seconds where slave should start, or -1 if can't calculate
     */
    double getQuantizedStartPosition(double masterPosition, int slaveStartBeatIndex = 0) const;

private:
    std::atomic<int> masterDeck_ { static_cast<int>(DeckIndex::None) };
    std::atomic<bool> syncEnabledA_ { false };
    std::atomic<bool> syncEnabledB_ { false };

    // Beat grid pointers - set from UI thread, read from audio thread
    // Using atomic for pointer to ensure visibility (not for synchronization)
    std::atomic<const BeatGrid*> beatGridA_ { nullptr };
    std::atomic<const BeatGrid*> beatGridB_ { nullptr };

    const BeatGrid* getBeatGrid(DeckIndex deck) const;
};

} // namespace fk2
```

### Pattern 2: Playback Rate Calculation for Tempo Match

**What:** Calculate the resampling ratio to match slave BPM to master BPM
**When to use:** Every time sync parameters or BPM changes

```cpp
// In SyncManager.cpp

double SyncManager::getSyncedPlaybackRate(DeckIndex deck, double deckBaseBpm) const {
    // If this deck is master, no adjustment needed
    if (static_cast<DeckIndex>(masterDeck_.load(std::memory_order_relaxed)) == deck) {
        return 1.0;
    }

    // If sync not enabled for this deck, no adjustment
    if (!isSyncEnabled(deck)) {
        return 1.0;
    }

    // Get master deck
    DeckIndex master = static_cast<DeckIndex>(masterDeck_.load(std::memory_order_relaxed));
    if (master == DeckIndex::None) {
        return 1.0;
    }

    // Get master BPM from beat grid
    const BeatGrid* masterGrid = getBeatGrid(master);
    if (masterGrid == nullptr || masterGrid->getBpm() <= 0.0) {
        return 1.0;
    }

    // Slave base BPM required
    if (deckBaseBpm <= 0.0) {
        return 1.0;
    }

    // Formula: targetBPM / sourceBPM = playbackRate
    // e.g., master at 140 BPM, slave at 145 BPM base:
    //       140 / 145 = 0.9655 playback rate (slow down slave)
    double masterBpm = masterGrid->getBpm();
    return masterBpm / deckBaseBpm;
}
```

### Pattern 3: Beat Phase Tracking

**What:** Calculate current beat phase (0.0-1.0) from playback position
**When to use:** UI beat indicators, phase alignment calculations

```cpp
// In SyncManager.cpp

double SyncManager::getBeatPhase(DeckIndex deck, double positionSeconds) const {
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return 0.0;
    }

    // Get beat period
    double beatPeriod = 60.0 / grid->getBpm();

    // Calculate position relative to first beat
    double relativePosition = positionSeconds - grid->getFirstBeatTime();

    // Get fractional beat position (0.0-1.0)
    // Handle negative positions (before first beat) correctly
    double beatPhase = std::fmod(relativePosition / beatPeriod, 1.0);
    if (beatPhase < 0.0) {
        beatPhase += 1.0;
    }

    return beatPhase;
}

double SyncManager::getBarPhase(DeckIndex deck, double positionSeconds) const {
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return 0.0;
    }

    // Get beat period
    double beatPeriod = 60.0 / grid->getBpm();
    double barPeriod = beatPeriod * 4.0;  // 4/4 time

    // Calculate position relative to first beat, accounting for downbeat position
    double downbeatOffset = grid->getDownbeatPosition() * beatPeriod;
    double relativePosition = positionSeconds - grid->getFirstBeatTime() + downbeatOffset;

    // Get fractional bar position (0.0-4.0)
    double barPhase = std::fmod(relativePosition / beatPeriod, 4.0);
    if (barPhase < 0.0) {
        barPhase += 4.0;
    }

    return barPhase;
}
```

### Pattern 4: Quantized Launch (Start on Next Downbeat)

**What:** Calculate when to start slave deck so it aligns with master's downbeat
**When to use:** When play is pressed on a synced deck

```cpp
// In SyncManager.cpp

double SyncManager::getNextMasterDownbeat(double currentMasterPosition) const {
    DeckIndex master = static_cast<DeckIndex>(masterDeck_.load(std::memory_order_relaxed));
    if (master == DeckIndex::None) {
        return currentMasterPosition;  // No master, start immediately
    }

    const BeatGrid* masterGrid = getBeatGrid(master);
    if (masterGrid == nullptr || masterGrid->getBpm() <= 0.0) {
        return currentMasterPosition;
    }

    // Get current beat index (rounded down)
    int currentBeatIndex = masterGrid->getBeatIndexAtTime(currentMasterPosition);

    // Find next downbeat
    // Downbeat is beat 0, 4, 8, 12, etc. adjusted by downbeatPosition
    int downbeatOffset = masterGrid->getDownbeatPosition();
    int beatsUntilNextDownbeat = 4 - ((currentBeatIndex - downbeatOffset) % 4);
    if (beatsUntilNextDownbeat == 0) {
        beatsUntilNextDownbeat = 4;  // If exactly on downbeat, go to next
    }

    int nextDownbeatIndex = currentBeatIndex + beatsUntilNextDownbeat;
    return masterGrid->getBeatTimeAt(nextDownbeatIndex);
}

double SyncManager::getQuantizedStartPosition(double masterPosition,
                                               int slaveStartBeatIndex) const {
    // This returns the position where slave should be cued
    // When play is pressed, calculate time until master's next downbeat,
    // then seek slave to appropriate position so they align

    double nextMasterDownbeat = getNextMasterDownbeat(masterPosition);
    // Slave should start at slaveStartBeatIndex (typically 0 or first downbeat)
    // The slave deck controller handles scheduling the play at the right moment

    return nextMasterDownbeat;  // Time when both should be on downbeat
}
```

### Pattern 5: Sync-Aware DeckAudioSource

**What:** Extend DeckAudioSource to apply synced playback rate
**When to use:** In getNextAudioBlock() when sync is enabled

```cpp
// In DeckAudioSource (extended)

// Add member:
std::atomic<double> syncedPlaybackRate { 1.0 };  // Set by AudioEngine from SyncManager

// In getNextAudioBlock():
void DeckAudioSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) {
    auto* resampler = resamplingSource.get();
    if (resampler == nullptr) {
        bufferToFill.clearActiveBufferRegion();
        return;
    }

    // Get manual pitch fader rate
    double manualRate = playbackRate.load(std::memory_order_relaxed);

    // Get sync rate (set by AudioEngine/SyncManager)
    double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);

    // When synced: syncRate provides tempo match, manualRate is ignored for tempo
    // When not synced: syncRate is 1.0, manualRate provides tempo
    // Combined: for now, sync overrides manual pitch (like professional DJ software)
    double effectiveRate = (syncRate != 1.0) ? syncRate : manualRate;

    resampler->setResamplingRatio(effectiveRate);
    resampler->getNextAudioBlock(bufferToFill);
}
```

### Pattern 6: Sync Button UI Component

**What:** Toggle button that shows sync state and master status
**When to use:** Per-deck sync control

```cpp
// SyncButton.h
class SyncButton : public juce::Component {
public:
    SyncButton();

    void setSyncEnabled(bool enabled);
    void setIsMaster(bool isMaster);

    std::function<void(bool)> onSyncToggled;
    std::function<void()> onMasterClicked;

private:
    juce::ToggleButton syncToggle { "SYNC" };
    juce::TextButton masterButton { "M" };
    bool isMaster_ = false;
};

// Usage in DeckComponent:
syncButton.onSyncToggled = [this](bool enabled) {
    audioEngine->getSyncManager().setSyncEnabled(deckId, enabled);
};

syncButton.onMasterClicked = [this]() {
    audioEngine->getSyncManager().setMasterDeck(deckId);
};
```

### Anti-Patterns to Avoid

- **Calculating sync in audio callback:** Never compute BPM ratios or phase offsets on every audio block. Pre-calculate when parameters change, store result in atomic for audio thread to read.

- **Blocking on sync state changes:** Don't use mutex to protect sync state. Use atomics for all sync parameters.

- **Continuous phase correction during playback:** Unlike video/audio sync, DJ sync should snap to alignment then maintain tempo match. Continuous nudging creates audible artifacts. Match tempo correctly and trust the math.

- **Ignoring edge cases:** Handle cases where beat grids aren't loaded, BPM is zero, or master deck changes during playback.

- **Complex sync state machines:** Keep sync logic simple: enabled/disabled, master/follower. Don't over-engineer sync modes.

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Playback rate adjustment | Custom interpolation | juce::ResamplingAudioSource | Already integrated, high-quality resampling |
| Beat time calculation | Manual tempo math | BeatGrid::getBeatTimeAt() | Existing, tested, handles edge cases |
| Beat index lookup | Manual division | BeatGrid::getBeatIndexAtTime() | Rounds correctly, handles negative times |
| Downbeat detection | Manual modulo | BeatGrid::isDownbeat() | Accounts for downbeat position offset |
| Atomic state | Mutex-protected struct | std::atomic per value | Lock-free, proven pattern in Phase 1-4 |

**Key insight:** The sync engine is fundamentally arithmetic: BPM ratio for tempo match, modulo for phase position. The complexity is in the UX (when to apply sync, how to handle play/pause) and edge cases (missing beat grids, zero BPM). Use existing components, focus effort on integration.

## Common Pitfalls

### Pitfall 1: Audio Glitches on Sync Enable

**What goes wrong:** Audible click or pitch jump when user toggles sync
**Why it happens:** Abrupt playback rate change creates discontinuity
**How to avoid:**
- Apply playback rate change with ramping (use SmoothedValue for rate transition)
- Consider brief mute (50ms fade like mute button) during rate change
- Or accept instant rate change (most DJ software does this - users expect it)
**Warning signs:** Audio artifacts when pressing SYNC button

### Pitfall 2: Sync Drift Over Long Playback

**What goes wrong:** Synced decks slowly drift apart after 10+ minutes
**Why it happens:** Floating-point accumulation errors, slight BPM mismatches
**How to avoid:**
- Use exact BPM ratio calculation, not rounded values
- If drift occurs, add periodic phase check and micro-adjustment
- For this project's scope (psytrance, fixed tempo), drift should be negligible with correct BPM match
**Warning signs:** Phase indicator shows growing offset during long mix

### Pitfall 3: Wrong Downbeat Alignment

**What goes wrong:** Synced deck starts but beat grid is offset by 1-3 beats
**Why it happens:** Downbeat position not accounted for in quantized launch
**How to avoid:**
- Always use downbeatPosition from BeatGrid in phase calculations
- Test with tracks where downbeat is on beat 2, 3, or 4
- Show bar phase indicator (1-2-3-4) so user can verify alignment
**Warning signs:** Kick drums don't land together even though SYNC is on

### Pitfall 4: Master Deck Changes Mid-Playback

**What goes wrong:** Erratic tempo jumps when master designation changes
**Why it happens:** New master has different BPM, follower rate changes instantly
**How to avoid:**
- When master changes, follower should smoothly transition to new rate
- Consider: if both decks synced, which becomes master when current master is unloaded?
- Option: first deck to have sync enabled becomes master, or manual-only master assignment
**Warning signs:** Wild tempo swings during set

### Pitfall 5: Sync Button State Confusion

**What goes wrong:** User unclear whether deck is master, follower, or unsynced
**Why it happens:** Poor UI feedback for sync state
**How to avoid:**
- Clear visual distinction: Master = lit button, Synced Follower = different color, Unsynced = dim
- Show current effective BPM on each deck
- Show beat phase indicator (4-beat counter) on synced decks
**Warning signs:** User repeatedly toggles sync trying to understand state

### Pitfall 6: Quantized Launch Timing Issues

**What goes wrong:** Slave deck starts but is off by a few milliseconds
**Why it happens:** Timing calculation doesn't account for audio buffer latency
**How to avoid:**
- Account for output latency in quantized launch calculation
- Consider: slave deck should be cued slightly early, then release at exact moment
- Test with different buffer sizes (128, 256, 512 samples)
**Warning signs:** Slight flamming between kick drums on sync start

## Code Examples

Verified patterns from official sources and existing codebase:

### Complete SyncManager Implementation

```cpp
// SyncManager.cpp

#include "SyncManager.h"
#include <cmath>

namespace fk2 {

void SyncManager::setMasterDeck(DeckIndex deck) {
    masterDeck_.store(static_cast<int>(deck), std::memory_order_relaxed);
}

DeckIndex SyncManager::getMasterDeck() const {
    return static_cast<DeckIndex>(masterDeck_.load(std::memory_order_relaxed));
}

void SyncManager::setSyncEnabled(DeckIndex deck, bool enabled) {
    if (deck == DeckIndex::A) {
        syncEnabledA_.store(enabled, std::memory_order_relaxed);
    } else if (deck == DeckIndex::B) {
        syncEnabledB_.store(enabled, std::memory_order_relaxed);
    }

    // Auto-assign master: first synced deck becomes master if no master set
    if (enabled && getMasterDeck() == DeckIndex::None) {
        setMasterDeck(deck);
    }
}

bool SyncManager::isSyncEnabled(DeckIndex deck) const {
    if (deck == DeckIndex::A) {
        return syncEnabledA_.load(std::memory_order_relaxed);
    } else if (deck == DeckIndex::B) {
        return syncEnabledB_.load(std::memory_order_relaxed);
    }
    return false;
}

void SyncManager::setBeatGrid(DeckIndex deck, const BeatGrid* grid) {
    if (deck == DeckIndex::A) {
        beatGridA_.store(grid, std::memory_order_release);
    } else if (deck == DeckIndex::B) {
        beatGridB_.store(grid, std::memory_order_release);
    }
}

const BeatGrid* SyncManager::getBeatGrid(DeckIndex deck) const {
    if (deck == DeckIndex::A) {
        return beatGridA_.load(std::memory_order_acquire);
    } else if (deck == DeckIndex::B) {
        return beatGridB_.load(std::memory_order_acquire);
    }
    return nullptr;
}

double SyncManager::getSyncedPlaybackRate(DeckIndex deck, double deckBaseBpm) const {
    // Return 1.0 for master deck (no rate change needed)
    DeckIndex master = getMasterDeck();
    if (master == deck || master == DeckIndex::None) {
        return 1.0;
    }

    // Return 1.0 if sync not enabled
    if (!isSyncEnabled(deck)) {
        return 1.0;
    }

    // Get master BPM
    const BeatGrid* masterGrid = getBeatGrid(master);
    if (masterGrid == nullptr || masterGrid->getBpm() <= 0.0) {
        return 1.0;
    }

    // Validate slave BPM
    if (deckBaseBpm <= 0.0) {
        return 1.0;
    }

    // Calculate rate: target / source
    return masterGrid->getBpm() / deckBaseBpm;
}

double SyncManager::getBeatPhase(DeckIndex deck, double positionSeconds) const {
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return 0.0;
    }

    double beatPeriod = 60.0 / grid->getBpm();
    double relativePosition = positionSeconds - grid->getFirstBeatTime();
    double beatPhase = std::fmod(relativePosition / beatPeriod, 1.0);
    if (beatPhase < 0.0) {
        beatPhase += 1.0;
    }
    return beatPhase;
}

double SyncManager::getBarPhase(DeckIndex deck, double positionSeconds) const {
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return 0.0;
    }

    double beatPeriod = 60.0 / grid->getBpm();
    int downbeat = grid->getDownbeatPosition();
    double downbeatOffset = downbeat * beatPeriod;
    double relativePosition = positionSeconds - grid->getFirstBeatTime() + downbeatOffset;

    double barPhase = std::fmod(relativePosition / beatPeriod, 4.0);
    if (barPhase < 0.0) {
        barPhase += 4.0;
    }
    return barPhase;
}

double SyncManager::getNextMasterDownbeat(double currentMasterPosition) const {
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None) {
        return currentMasterPosition;
    }

    const BeatGrid* masterGrid = getBeatGrid(master);
    if (masterGrid == nullptr || masterGrid->getBpm() <= 0.0) {
        return currentMasterPosition;
    }

    int currentBeatIndex = masterGrid->getBeatIndexAtTime(currentMasterPosition);
    int downbeatOffset = masterGrid->getDownbeatPosition();

    // Find beats until next downbeat (0, 4, 8, etc. relative to downbeat position)
    int beatsIntoCurrent = (currentBeatIndex - downbeatOffset) % 4;
    if (beatsIntoCurrent < 0) beatsIntoCurrent += 4;

    int beatsUntilNext = (4 - beatsIntoCurrent) % 4;
    if (beatsUntilNext == 0) beatsUntilNext = 4;  // If on downbeat, go to next

    int nextDownbeatIndex = currentBeatIndex + beatsUntilNext;
    return masterGrid->getBeatTimeAt(nextDownbeatIndex);
}

double SyncManager::getQuantizedStartPosition(double masterPosition,
                                               int slaveStartBeatIndex) const {
    return getNextMasterDownbeat(masterPosition);
}

} // namespace fk2
```

### AudioEngine Integration

```cpp
// In AudioEngine.h - add member:
fk2::SyncManager syncManager;

// In AudioEngine::getNextAudioBlock() - add sync rate calculation:
void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) {
    // ... existing buffer setup ...

    // Calculate synced playback rates before getting audio
    if (syncManager.isSyncEnabled(fk2::DeckIndex::A)) {
        double baseA = /* get deck A base BPM from beat grid */;
        double syncRateA = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::A, baseA);
        deckA.setSyncedPlaybackRate(syncRateA);
    } else {
        deckA.setSyncedPlaybackRate(1.0);
    }

    if (syncManager.isSyncEnabled(fk2::DeckIndex::B)) {
        double baseB = /* get deck B base BPM from beat grid */;
        double syncRateB = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::B, baseB);
        deckB.setSyncedPlaybackRate(syncRateB);
    } else {
        deckB.setSyncedPlaybackRate(1.0);
    }

    // ... rest of existing mixing code ...
}
```

### Quantized Play Handler

```cpp
// In DeckComponent or AudioEngine - handle play with sync

void DeckComponent::handlePlayWithSync() {
    if (!syncManager.isSyncEnabled(deckId)) {
        // No sync - play immediately
        deckAudioSource->play();
        return;
    }

    // Get master deck and check if playing
    DeckIndex master = syncManager.getMasterDeck();
    if (master == deckId || master == DeckIndex::None) {
        // This deck is master or no master - play immediately
        deckAudioSource->play();
        return;
    }

    // Get master's current position and next downbeat
    double masterPosition = masterDeck->getPosition();
    double nextDownbeat = syncManager.getNextMasterDownbeat(masterPosition);

    // Calculate time until next downbeat
    double timeUntilDownbeat = nextDownbeat - masterPosition;

    if (timeUntilDownbeat < 0.05) {  // Less than 50ms - play now
        // Seek slave to its downbeat position
        double slaveDownbeatTime = beatGrid->getBeatTimeAt(
            beatGrid->getDownbeatPosition());
        deckAudioSource->setPosition(slaveDownbeatTime);
        deckAudioSource->play();
    } else {
        // Schedule play for next downbeat using Timer
        // Store pending play state
        pendingQuantizedPlay = true;
        quantizedPlayTargetTime = nextDownbeat;
        startTimer(10);  // Check every 10ms
    }
}

void DeckComponent::timerCallback() {
    if (pendingQuantizedPlay) {
        double masterPosition = masterDeck->getPosition();
        if (masterPosition >= quantizedPlayTargetTime - 0.01) {  // Within 10ms
            double slaveDownbeatTime = beatGrid->getBeatTimeAt(
                beatGrid->getDownbeatPosition());
            deckAudioSource->setPosition(slaveDownbeatTime);
            deckAudioSource->play();
            pendingQuantizedPlay = false;
            stopTimer();
        }
    }
}
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| Manual beatmatching | Automatic tempo sync | CDJ-2000 (2009), Traktor 2 (2011) | Freed DJs to focus on track selection |
| BPM-only sync | Phase-locked sync with quantize | ~2012 | Enabled one-button mixing |
| Single master deck | Intelligent master selection | Mixxx, Serato ~2015 | Less manual master management |
| Fixed sync (no nudge) | Sync with manual override | Universal | Users can fine-tune even when synced |

**Deprecated/outdated:**

- Vinyl-only purist attitude: Modern DJs use sync as a tool. The debate is settled.
- Complex sync state machines: Simple master/follower is sufficient for 2-deck setup.
- Continuous phase correction: Set tempo match correctly once, don't nudge.

## Open Questions

Things that couldn't be fully resolved:

1. **Sync behavior when pitch fader moves**
   - What we know: Most DJ software ignores pitch fader when sync is on
   - What's unclear: Should FK2 allow pitch override, or lock fader position?
   - Recommendation: Lock fader when synced (show disabled state), like Serato

2. **Master deck auto-assignment policy**
   - What we know: First deck to enable sync could become master
   - What's unclear: What if master deck's track ends? Auto-switch or drop master?
   - Recommendation: Manual master only for v1; auto-switch adds complexity

3. **Latency compensation for quantized launch**
   - What we know: Audio buffer introduces latency (buffer size / sample rate)
   - What's unclear: Exact compensation needed for JUCE's ResamplingAudioSource chain
   - Recommendation: Start with no compensation, add if testing reveals offset

4. **Phase indicator visual design**
   - What we know: Need to show current beat (1-2-3-4) and phase alignment
   - What's unclear: Best visual representation for compact UI
   - Recommendation: Implement simple 4-segment indicator, iterate based on use

## Sources

### Primary (HIGH confidence)

- Existing codebase: DeckAudioSource, BeatGrid, MixerParameters patterns
- [JUCE ResamplingAudioSource](https://docs.juce.com/master/classResamplingAudioSource.html) - setResamplingRatio() API
- [Ableton Link Documentation](https://ableton.github.io/link/) - Phase/quantum concepts, though not using Link itself
- [Mixxx Master Sync Wiki](https://github.com/mixxxdj/mixxx/wiki/Master-Sync) - Open source DJ sync implementation patterns

### Secondary (MEDIUM confidence)

- [DJ TechTools Serato Beatgrids](https://djtechtools.com/amp/2014/04/23/how-to-set-beatgrids-and-use-sync-properly-in-serato-dj/) - User expectations for sync behavior
- [Algoriddim djay Sync Help](https://help.algoriddim.com/topic/using-djay/how-does-sync-work) - BPM vs Beat sync modes
- [BPM to Speed Converter](https://diamondaudiocity.com/dj-music-production-tools/bpm-to-speed/) - Confirmed playback rate formula

### Tertiary (LOW confidence)

- [Rice University Phase Alignment](https://www.clear.rice.edu/elec301/Projects01/beat_sync/phasealign.html) - Academic beat detection approach
- WebSearch results for DJ software sync implementations

## Metadata

**Confidence breakdown:**

- Standard stack: HIGH - Builds entirely on proven Phase 1-4 patterns
- Architecture: HIGH - SyncManager pattern follows established atomic state management
- Pitfalls: MEDIUM - Based on professional DJ software behavior, not production-tested
- Code examples: MEDIUM - Synthesized from architecture patterns and existing codebase

**Research date:** 2026-01-23
**Valid until:** ~90 days (sync patterns are stable, core architecture locked)
