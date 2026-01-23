---
phase: 04-beat-detection-grids
plan: 01
subsystem: audio
tags: [bpm-detection, minibpm, beat-grid, sidecar-files, track-metadata]
requires: []
provides:
  - BpmDetector class for tempo estimation
  - TrackMetadata for .fk2 sidecar file I/O
  - BeatGrid data model for beat calculations
  - MiniBPM library integration
affects:
  - 04-02 (will integrate BPM detection into file loading)
  - 04-03 (will display beat grid on waveform)
  - 04-04 (will use TrackMetadata for auto-save)
tech-stack:
  added:
    - MiniBPM 1.0 (GPL-2.0, lib/minibpm/)
  patterns:
    - Listener pattern for BeatGrid change notifications
    - Atomic file writes for sidecar persistence
key-files:
  created:
    - lib/minibpm/MiniBpm.h
    - lib/minibpm/MiniBpm.cpp
    - src/audio/BpmDetector.h
    - src/audio/BpmDetector.cpp
    - src/audio/TrackMetadata.h
    - src/audio/TrackMetadata.cpp
    - src/audio/BeatGrid.h
    - src/audio/BeatGrid.cpp
  modified:
    - CMakeLists.txt
decisions:
  - 55-190 BPM range for DJ music tempo detection
  - 60 second max analysis for memory optimization on long tracks
  - Confidence derived from candidate spread with half/double detection
  - Energy-based first beat detection in first 10 seconds
  - JSON sidecar format with version field for forward compatibility
  - Atomic file writes via temp file rename
  - Epsilon tolerance for float comparisons (0.001 BPM, 0.0001 seconds)
metrics:
  duration: 3min
  completed: 2026-01-23
---

# Phase 4 Plan 1: Core Data Structures Summary

MiniBPM library integration with BpmDetector wrapper, TrackMetadata for .fk2 sidecar files, and BeatGrid data model for beat calculations.

## What Was Built

### BpmDetector (src/audio/BpmDetector.*)
Wrapper around MiniBPM library for tempo estimation:
- `analyze(AudioFormatReader*)` returns `BpmResult` with bpm, confidence, lowConfidence, firstBeatTime
- Analyzes first 60 seconds only for memory optimization on long tracks
- Confidence derived from `getTempoCandidates()` spread - detects half/double tempo ambiguity
- Low confidence threshold: < 0.7
- First beat detection using energy spike analysis in first 10 seconds
- BPM range: 55-190 (suitable for DJ music including psytrance 140-150)

### TrackMetadata (src/audio/TrackMetadata.*)
Sidecar file (.fk2) persistence for track metadata:
- Fields: bpm, firstBeatTime, downbeatPosition, bpmUserEdited, bpmConfidence
- `getSidecarPath()` converts audio path to .fk2 path
- `loadFromFile()` with graceful handling of missing/corrupt files
- `saveToFile()` with version field (v1) for forward compatibility
- Atomic writes via temp file + rename

### BeatGrid (src/audio/BeatGrid.*)
Beat grid data model with calculation methods:
- Core: getBpm(), getFirstBeatTime(), getDownbeatPosition()
- Setters: setBpm(), setFirstBeatTime(), setDownbeatPosition(), shiftGrid()
- Calculation: getBeatTimeAt(), getBeatIndexAtTime(), getBeatsInRange()
- isDownbeat() for bar detection (4/4 time assumed)
- Listener interface for change notifications (enables auto-save)

### MiniBPM Library (lib/minibpm/*)
Third-party BPM estimation library:
- Single C++ file, zero external dependencies
- GPL-2.0 (commercial license available)
- `setBPMRange()`, `estimateTempoOfSamples()`, `getTempoCandidates()`

## Key Decisions

| Decision | Rationale |
|----------|-----------|
| 60 second max analysis | Memory optimization for 10+ minute tracks |
| Epsilon float comparison | Avoid -Wfloat-equal warnings, prevents spurious listener notifications |
| Half/double detection in confidence | Most common BPM detection failure mode |
| Energy-based first beat | Simple, sufficient for tracks with clear intro |
| JSON sidecar format | Forward-compatible, portable, human-readable |
| Atomic file writes | Prevent corruption on crash during save |

## Commits

| Hash | Type | Description |
|------|------|-------------|
| 42e5031 | feat | Add MiniBPM library and BpmDetector wrapper |
| 50df451 | feat | Add TrackMetadata for sidecar file I/O |
| f8914f7 | feat | Add BeatGrid model and update CMakeLists.txt |

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Fixed float comparison warnings**
- **Found during:** Task 3 verification build
- **Issue:** -Wfloat-equal warnings on direct == comparison of doubles
- **Fix:** Use epsilon tolerance (std::abs() > threshold)
- **Files modified:** src/audio/BeatGrid.cpp
- **Commit:** f8914f7

## Verification Results

- [x] lib/minibpm/ contains MiniBPM source files
- [x] src/audio/ contains BpmDetector.*, TrackMetadata.*, BeatGrid.*
- [x] CMakeLists.txt includes all new files
- [x] `cmake --build build` succeeds with no errors

## Next Phase Readiness

Plan 04-02 can proceed to integrate BPM detection into DeckComponent file loading.

Dependencies available:
- BpmDetector.analyze() for tempo estimation
- TrackMetadata.loadFromFile()/saveToFile() for persistence
- BeatGrid for beat position calculations

---

*Duration: 3min | Completed: 2026-01-23*
