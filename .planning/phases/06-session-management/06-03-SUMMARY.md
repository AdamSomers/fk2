---
phase: 06-session-management
plan: 03
subsystem: ui
tags: [cue, transport, waveform, cdj, markers]

# Dependency graph
requires:
  - phase: 06-01
    provides: TrackMetadata.cuePoint field with sidecar persistence
provides:
  - CUE button with CDJ-style set/recall behavior
  - Cue marker rendering on ScrollingWaveform
  - Cue marker rendering on OverviewWaveform
  - Cue point propagation through WaveformView
affects: [06-04, 06-05, future hot cue implementation]

# Tech tracking
tech-stack:
  added: []
  patterns:
    - "Cue set behavior: paused + CUE = set, playing + CUE = jump and pause"
    - "Beat snap by default, Cmd modifier bypasses snap"
    - "Cue marker: red vertical line with 'CUE' label"

key-files:
  created: []
  modified:
    - src/ui/DeckComponent.h
    - src/ui/DeckComponent.cpp
    - src/ui/ScrollingWaveform.h
    - src/ui/ScrollingWaveform.cpp
    - src/ui/OverviewWaveform.h
    - src/ui/OverviewWaveform.cpp
    - src/ui/WaveformView.h
    - src/ui/WaveformView.cpp

key-decisions:
  - "CDJ-style cue: paused=set, playing=jump+pause"
  - "Beat snap by default, Cmd modifier bypasses"
  - "Cue marker: 2px red line with label box"
  - "Default cue = first beat when no saved cue"

patterns-established:
  - "Cue point sentinel: -1.0 means use first beat"
  - "Modifier key pattern: Cmd bypasses snap behavior"
  - "Marker rendering: after waveform/beat grid, before playhead"

# Metrics
duration: 4min
completed: 2026-01-26
---

# Phase 6 Plan 3: CUE Button and Markers Summary

**CDJ-style CUE button with set/recall behavior, red cue markers on both waveforms, beat snap with Cmd bypass**

## Performance

- **Duration:** 4 min
- **Started:** 2026-01-26T20:57:03Z
- **Completed:** 2026-01-26T21:00:36Z
- **Tasks:** 4
- **Files modified:** 8

## Accomplishments
- CUE button on each deck with dark red styling
- CDJ-style behavior: paused + CUE = set cue, playing + CUE = jump to cue and pause
- Beat snap by default with Cmd modifier to bypass
- Red cue marker with "CUE" label on scrolling waveform
- Red cue marker with "CUE" label on overview waveform
- Cue point persists in .fk2 sidecar file
- Default cue = first beat on track load

## Task Commits

Each task was committed atomically:

1. **Task 1: Add CUE button to DeckComponent with cue state** - `4624404` (feat)
2. **Task 2: Add cue marker rendering to ScrollingWaveform** - `f7765a1` (feat)
3. **Task 3: Add cue marker rendering to OverviewWaveform** - `37a95d8` (feat)
4. **Task 4: Wire WaveformView to pass cue point to both waveforms** - `147870b` (feat)

## Files Created/Modified
- `src/ui/DeckComponent.h` - Added cueButton, cuePoint member, handleCueButton(), saveCuePointToSidecar()
- `src/ui/DeckComponent.cpp` - CUE button setup, cue set/recall logic, sidecar persistence
- `src/ui/ScrollingWaveform.h` - Added setCuePoint(), getCuePoint(), cuePoint member
- `src/ui/ScrollingWaveform.cpp` - drawCueMarker() with red line and label box
- `src/ui/OverviewWaveform.h` - Added setCuePoint(), cuePoint member
- `src/ui/OverviewWaveform.cpp` - Cue marker drawing in paint()
- `src/ui/WaveformView.h` - setCuePoint() declaration
- `src/ui/WaveformView.cpp` - setCuePoint() propagates to both waveforms

## Decisions Made
- CDJ-style cue behavior: paused + CUE = set, playing + CUE = jump and pause (industry standard)
- Beat snap by default, Cmd modifier bypasses snap (consistent with existing grid edit pattern)
- Cue marker styling: 2px red vertical line with small "CUE" label in rounded box
- Default cue = first beat when loading track with no saved cue point

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] BeatGrid API mismatch**
- **Found during:** Task 1 (DeckComponent implementation)
- **Issue:** Plan referenced hasValidGrid() and getNearestBeatTime() which don't exist
- **Fix:** Used getBpm() > 0.0 for validity check, getBeatTimeAt(getBeatIndexAtTime(pos)) for nearest beat
- **Files modified:** src/ui/DeckComponent.cpp
- **Verification:** Build compiles, cue snap works correctly
- **Committed in:** 4624404 (Task 1 commit)

---

**Total deviations:** 1 auto-fixed (1 bug)
**Impact on plan:** API method names adjusted to match actual BeatGrid interface. No scope change.

## Issues Encountered
None - straightforward UI implementation following established patterns.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- CUE functionality complete, ready for session persistence (06-04)
- Cue point saved to sidecar enables track state recall
- UI patterns established for future hot cue implementation

---
*Phase: 06-session-management*
*Completed: 2026-01-26*
