---
phase: 04-beat-detection-grids
plan: 02
subsystem: ui-integration
tags: [bpm, beat-grid, waveform, detection]
dependency-graph:
  requires: [04-01]
  provides: [bpm-detection-ui, beat-grid-waveform]
  affects: [04-03, 04-04]
tech-stack:
  added: []
  patterns: ["sidecar-metadata-load-save", "component-data-flow"]
key-files:
  created: []
  modified:
    - src/ui/DeckComponent.h
    - src/ui/DeckComponent.cpp
    - src/ui/ScrollingWaveform.h
    - src/ui/ScrollingWaveform.cpp
    - src/ui/WaveformView.h
    - src/ui/WaveformView.cpp
    - src/ui/BPMDisplay.h
    - src/ui/BPMDisplay.cpp
decisions:
  - id: beat-grid-render-order
    choice: "Draw beat grid after waveform but before playhead"
    why: "Playhead should always be visible on top"
  - id: low-confidence-indicator
    choice: "Orange text color + '?' suffix for confidence < 0.7"
    why: "Clear visual feedback without being obtrusive"
  - id: beat-visual-styling
    choice: "Downbeats 3px/0.9 alpha, regular beats 1px/0.5 alpha"
    why: "Easy visual distinction without overwhelming waveform"
metrics:
  duration: "6 min"
  completed: "2026-01-23"
---

# Phase 4 Plan 02: Beat Detection UI Integration Summary

**One-liner:** BPM auto-detection on track load with sidecar persistence and beat grid rendering on scrolling waveform.

## What Was Built

### Task 1: BPM Detection Integration in DeckComponent

Modified DeckComponent::loadTrack() to:
- Check for existing .fk2 sidecar file on track load
- If no BPM in sidecar: run BpmDetector::analyze() to detect tempo
- Save detected BPM, confidence, and firstBeatTime to sidecar immediately
- Create BeatGrid instance from metadata
- Update BPMDisplay with detected BPM and low confidence indicator
- Added resetBeatGrid() method for manual re-analysis

Key code pattern:
```cpp
auto sidecarPath = fk2::TrackMetadata::getSidecarPath(file);
auto metadata = fk2::TrackMetadata::loadFromFile(sidecarPath);

if (!metadata.hasValidBpm()) {
    fk2::BpmDetector detector;
    auto result = detector.analyze(reader.get());
    metadata.bpm = result.bpm;
    metadata.bpmConfidence = result.confidence;
    metadata.saveToFile(sidecarPath);
}
```

### Task 2: Beat Grid Rendering in ScrollingWaveform

Added drawBeatGrid() method that:
- Gets visible range using getVisibleStart()/getVisibleEnd()
- Calls beatGrid->getBeatsInRange() to get beat times
- Renders vertical lines at each beat position
- Downbeats: 3px thick, white at 0.9 alpha
- Regular beats: 1px thick, white at 0.5 alpha
- Draw order: waveform -> beat grid -> playhead

### Task 3: Data Flow Wiring

Connected components so beat grid flows:
- DeckComponent owns BeatGrid (std::unique_ptr)
- WaveformView::setBeatGrid() forwards to ScrollingWaveform
- ScrollingWaveform stores raw pointer (non-owning)
- Clear beat grid on file load failure

### Additional: BPMDisplay Low Confidence Indicator

Added setLowConfidence() method to BPMDisplay:
- Orange text color (0xffff9933) when low confidence
- "?" suffix on BPM value (e.g., "143.5?")
- Gray text when confidence is normal

## Decisions Made

1. **Beat grid render order:** Draw after waveform but before playhead so playhead always visible
2. **Low confidence visual:** Orange text + "?" suffix - clear but not alarming
3. **Beat visual styling:** Downbeats 3px/0.9 alpha, regular 1px/0.5 alpha for clear distinction

## Deviations from Plan

### Auto-added Missing Critical Functionality

**1. [Rule 2 - Missing Critical] BPMDisplay.setLowConfidence()**
- **Found during:** Task 1
- **Issue:** Plan called for low confidence indicator but BPMDisplay lacked the method
- **Fix:** Added setLowConfidence() with visual feedback (orange color, "?" suffix)
- **Files modified:** src/ui/BPMDisplay.h, src/ui/BPMDisplay.cpp
- **Commit:** 1e6ec71 (combined with Task 1)

## Commit History

| Hash | Message |
|------|---------|
| 1e6ec71 | feat(04-02): integrate BPM detection into DeckComponent loadTrack |
| b01ddfc | feat(04-02): add beat grid rendering to ScrollingWaveform |
| f972096 | feat(04-02): wire beat grid from DeckComponent to WaveformView |

## Verification Results

- Build succeeds with no errors (1 warning about unused field)
- BpmDetector and TrackMetadata includes verified in DeckComponent
- drawBeatGrid and setBeatGrid methods verified in ScrollingWaveform
- Data flow wiring verified from DeckComponent through WaveformView

## Next Phase Readiness

Ready for 04-03 (Manual BPM Controls):
- BeatGrid instance available via DeckComponent::beatGrid
- resetBeatGrid() method ready for "reset" button
- BPMDisplay ready for manual BPM entry (isEditing field exists but unused)
- Sidecar save/load infrastructure complete
