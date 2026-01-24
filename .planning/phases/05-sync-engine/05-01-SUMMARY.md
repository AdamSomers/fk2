---
phase: 05-sync-engine
plan: 01
subsystem: audio
tags: [sync, atomic, lock-free, tempo, bpm, beat-phase]

# Dependency graph
requires:
  - phase: 04-beat-detection-grids
    provides: BeatGrid class for beat/bar phase calculations
provides:
  - SyncManager class with atomic state for master/slave sync
  - Playback rate calculation (masterBpm / slaveBpm)
  - Beat phase (0.0-1.0) and bar phase (0.0-4.0) calculation
  - Quantized launch helpers for downbeat alignment
affects: [05-02, 05-03, 05-04, ui-sync-controls, deck-integration]

# Tech tracking
tech-stack:
  added: []
  patterns:
    - "Atomic state with memory_order_relaxed for read-heavy audio patterns"
    - "release/acquire ordering for pointer stores to ensure object visibility"
    - "DeckIndex enum separate from DeckId for sync layer isolation"

key-files:
  created:
    - src/audio/SyncManager.h
    - src/audio/SyncManager.cpp
  modified:
    - CMakeLists.txt

key-decisions:
  - "DeckIndex enum (A=0, B=1, None=-1) separate from DeckId used elsewhere"
  - "memory_order_relaxed for atomic reads (audio thread read-heavy pattern)"
  - "memory_order_release/acquire for BeatGrid pointer to ensure contents visible"
  - "Auto-assign master when first deck enables sync"
  - "Return 1.0 playback rate for all edge cases (master, no sync, invalid BPM)"

patterns-established:
  - "Atomic state pattern: store as int, cast to enum on load"
  - "Phase calculation: fmod with negative normalization"
  - "Downbeat finding: (beatIndex - downbeatPosition) % 4 == 0"

# Metrics
duration: 2min
completed: 2026-01-24
---

# Phase 5 Plan 01: SyncManager Atomic State Summary

**Lock-free SyncManager with atomic master/slave state, playback rate calculation (masterBpm/slaveBpm), and beat/bar phase getters for sync visualization**

## Performance

- **Duration:** 2 min
- **Started:** 2026-01-24T03:56:43Z
- **Completed:** 2026-01-24T03:58:34Z
- **Tasks:** 3
- **Files modified:** 3

## Accomplishments
- SyncManager class with complete atomic state for lock-free UI/audio thread access
- Playback rate calculation returns masterBpm/slaveBpm for tempo matching
- Beat phase (0.0-1.0) and bar phase (0.0-4.0) calculation using BeatGrid
- Quantized launch helpers for downbeat-aligned sync starts

## Task Commits

Each task was committed atomically:

1. **Task 1: Create SyncManager header** - `5e1f590` (feat)
2. **Task 2: Implement SyncManager** - `220ceab` (feat)
3. **Task 3: Update CMakeLists.txt and verify build** - `cd2952a` (chore)

## Files Created/Modified
- `src/audio/SyncManager.h` - Class declaration with DeckIndex enum, atomic members, sync API
- `src/audio/SyncManager.cpp` - Full implementation: rate calc, phase calc, downbeat finding
- `CMakeLists.txt` - Added SyncManager.h/.cpp to build

## Decisions Made
- **DeckIndex enum separate from DeckId:** Sync layer has its own deck identity (A=0, B=1, None=-1) to avoid coupling with UI/deck layer
- **memory_order_relaxed for reads:** Audio thread is read-heavy, relaxed ordering sufficient
- **release/acquire for BeatGrid pointers:** Ensures grid contents visible when pointer is read
- **Auto-master assignment:** First deck to enable sync becomes master if none set
- **Return 1.0 for edge cases:** Master deck, sync disabled, no master, invalid BPM all return 1.0 playback rate

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

None

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness
- SyncManager ready for integration with DeckAudioSource (plan 05-02)
- Beat phase getters ready for sync visualization (plan 05-03)
- Quantized launch ready for sync button UI (plan 05-04)

---
*Phase: 05-sync-engine*
*Completed: 2026-01-24*
