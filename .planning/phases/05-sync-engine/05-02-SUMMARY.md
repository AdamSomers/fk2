---
phase: "05"
plan: "02"
subsystem: "audio"
tags: ["sync", "tempo", "playback-rate", "lock-free"]
depends_on:
  requires: ["05-01"]
  provides: ["sync-rate-integration", "tempo-matched-playback"]
  affects: ["05-03", "05-04"]
tech_stack:
  added: []
  patterns: ["effective-rate-calculation", "sync-override-manual"]
key_files:
  created: []
  modified:
    - "src/audio/DeckAudioSource.h"
    - "src/audio/DeckAudioSource.cpp"
    - "src/audio/AudioEngine.h"
    - "src/audio/AudioEngine.cpp"
    - "src/audio/SyncManager.h"
decisions:
  - key: "sync-rate-override"
    choice: "syncRate != 1.0 overrides manual rate"
    reason: "Professional DJ behavior - sync controls tempo when active"
  - key: "exact-bpm-ratio"
    choice: "Full double precision BPM ratio, no rounding"
    reason: "Prevents sync drift without phase correction"
metrics:
  duration: "3 min"
  completed: "2026-01-23"
---

# Phase 5 Plan 02: Sync Integration Summary

Wired SyncManager into AudioEngine and DeckAudioSource for tempo-matched playback using exact BPM ratio calculation with sync-rate-override logic (sync != 1.0 controls tempo)

## What Was Built

### DeckAudioSource Sync Rate Support
- Added `syncedPlaybackRate` atomic member for SyncManager control
- Added `setSyncedPlaybackRate(double)` and `getSyncedPlaybackRate()` methods
- Modified `getNextAudioBlock` to calculate effective rate:
  - When `syncRate != 1.0`: sync is active, use sync rate
  - When `syncRate == 1.0`: sync inactive, use manual pitch rate
- All operations use `memory_order_relaxed` for lock-free audio thread

### AudioEngine SyncManager Integration
- Added `#include "SyncManager.h"` and `fk2::SyncManager syncManager` member
- Added `getSyncManager()` accessor methods (const and non-const)
- In `getNextAudioBlock`, before deck audio processing:
  - Check if each deck has sync enabled
  - Get beat grid and calculate synced playback rate
  - Set sync rate on deck (or reset to 1.0 if disabled)
- Sync rate uses exact BPM ratio (masterBpm/slaveBpm) with full double precision

### SyncManager API Enhancement
- Made `getBeatGrid()` public for AudioEngine access (was private)

## Decisions Made

| Decision | Choice | Rationale |
|----------|--------|-----------|
| Sync rate override logic | `syncRate != 1.0` overrides manual | Matches professional DJ software - sync controls tempo when active |
| BPM ratio precision | Full double precision, no rounding | Prevents mathematical drift without phase correction |
| Rate calculation location | AudioEngine.getNextAudioBlock | Every audio callback, ensures immediate response |

## Key Code Changes

**DeckAudioSource.h** - Added sync rate atomic:
```cpp
std::atomic<double> syncedPlaybackRate { 1.0 };
void setSyncedPlaybackRate(double rate);
double getSyncedPlaybackRate() const;
```

**DeckAudioSource.cpp** - Effective rate calculation:
```cpp
double manualRate = playbackRate.load(std::memory_order_relaxed);
double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);
double effectiveRate = (syncRate != 1.0) ? syncRate : manualRate;
resampler->setResamplingRatio(effectiveRate);
```

**AudioEngine.cpp** - Sync rate calculation per deck:
```cpp
if (syncManager.isSyncEnabled(fk2::DeckIndex::A)) {
    const auto* gridA = syncManager.getBeatGrid(fk2::DeckIndex::A);
    if (gridA != nullptr && gridA->getBpm() > 0.0) {
        double syncRateA = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::A, gridA->getBpm());
        deckA.setSyncedPlaybackRate(syncRateA);
    }
} else {
    deckA.setSyncedPlaybackRate(1.0);
}
```

## Commits

| Hash | Type | Description |
|------|------|-------------|
| d502adf | feat | Add sync rate support to DeckAudioSource |
| 2deea69 | feat | Integrate SyncManager into AudioEngine |

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Made getBeatGrid public in SyncManager**
- **Found during:** Task 2
- **Issue:** getBeatGrid was in private section, AudioEngine couldn't access it
- **Fix:** Moved method declaration to public section with documentation
- **Files modified:** src/audio/SyncManager.h
- **Commit:** 2deea69

## Verification Results

- [x] DeckAudioSource.h has syncedPlaybackRate atomic and get/set methods
- [x] DeckAudioSource.cpp uses effective rate (sync overrides manual when active)
- [x] AudioEngine.h includes SyncManager.h and has syncManager member
- [x] AudioEngine.cpp updates sync rates in getNextAudioBlock
- [x] Sync rate uses exact BPM ratio without rounding
- [x] `cmake --build build` succeeds
- [x] App launches without crash

## Next Phase Readiness

**Ready for 05-03:** DeckComponent wiring will register beat grids with SyncManager and expose sync toggle UI. The sync rate calculation will then become active when:
1. Beat grid is registered via `syncManager.setBeatGrid()`
2. Sync is enabled via `syncManager.setSyncEnabled()`
3. Master deck is set (auto or manual)

**Note:** Until 05-03 completes the wiring, sync will have no audible effect because no beat grids are registered.
