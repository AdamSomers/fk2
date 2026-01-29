# Project State

## Project Reference

See: .planning/PROJECT.md (updated 2026-01-22)

**Core value:** The app must never fail during a live performance
**Current focus:** Phase 6 - Session Management (IN PROGRESS)

## Current Position

Phase: 6 of 7 (Session Management)
Plan: 5 of 5 in current phase
Status: Phase 6 COMPLETE
Last activity: 2026-01-29 - Completed quick task 007: Smaller header + Settings menu

Progress: [████████████████████] 100% (32/34 plans)

## Performance Metrics

**Velocity:**
- Total plans completed: 31
- Average duration: 6.2 min
- Total execution time: ~192 min (incl. UAT iterations)

**By Phase:**

| Phase | Plans | Total | Avg/Plan |
|-------|-------|-------|----------|
| 01-audio-foundation | 3 | 27min | 9min |
| 02-dual-decks-mixing | 3 | 13min | 4.3min |
| 03-waveform-visualization | 4 | 23min | 5.8min |
| 04-beat-detection-grids | 4 | ~27min | ~7min |
| 05-sync-engine | 4 | ~17min | ~4min |
| 05.1-refine-sync-features | 5 | ~60min | ~12min |
| 05.2-sample-accurate-sync | 3 | ~51min | ~17min |
| 06-session-management | 5 | ~60min | ~12min |

**Recent Trend:**
- Last 5 plans: 3min, 4min, 6min, ~45min (with UAT)
- Note: 06-05 required extensive UAT iteration for sample-accurate cue and drag behavior

*Updated after each plan completion*

## Accumulated Context

### Decisions

Decisions are logged in PROJECT.md Key Decisions table.
Recent decisions affecting current work:

- AudioSource chain order: ReaderSource -> TransportSource -> ResamplingSource
- std::atomic<double> with memory_order_relaxed for playback rate
- 32768 sample read-ahead buffer for disk streaming
- Stop pauses in place (not reset to beginning) - Cue handles jump-to-cue separately
- Timer-based UI updates at 100ms interval for play state sync
- Lossy format rejection with educational messaging explaining lossless philosophy
- Thread-safe file loading with std::mutex to prevent race conditions
- Linear crossfader curve: -1.0=full A, 0.0=both full, +1.0=full B
- memory_order_relaxed for all atomic mixer parameters
- Backward compatibility getDeck() alias to getDeckA()
- VolumeFader skew factor 0.5 (midpoint 0.25) for more resolution at lower volumes
- dB display shows -inf for values below -60dB threshold
- DeckId enum for deck identity rather than string labels
- 40%/20%/40% layout proportions for deck/mixer/deck
- Post-fader metering: deck levels measured after volume fader applied (before crossfader)
- Default volume fader position unity (1.0 linear gain) - DJs expect faders at top
- Constant power crossfader curve: cos/sin, -3dB per channel at center
- Compare-and-swap for peak accumulation between UI reads
- consumePeak() provides atomic read-and-reset for peak hold display
- Shared AudioThumbnail reference between overview and scrolling views
- 30ms timer for smooth waveform region box sync
- CDJ-style fixed center playhead in scrolling view
- Zoom range 0.5-30 seconds for scrolling view
- Peak hold ~3 seconds (90 frames at 30Hz timer)
- Remaining time adjusts for playback rate (visual countdown speed)
- Elapsed time is rate-independent (actual file position)
- Single play/pause toggle button (removed separate pause/stop)
- Hover tooltip on overview waveform only
- Click-to-seek only on overview waveform
- All level meters in mixer component (deck A, master, deck B)
- Pitch slider spans both waveforms vertically
- Crossfader anchored to bottom of mixer
- Mute buttons removed from mixer
- 55-190 BPM range for DJ music tempo detection
- 60 second max BPM analysis for memory optimization
- Confidence derived from candidate spread with half/double detection
- JSON sidecar format (.fk2) with version field for forward compatibility
- Epsilon tolerance for float comparisons in BeatGrid
- Beat grid render order: after waveform, before playhead
- Low confidence indicator: orange text + "?" suffix for confidence < 0.7
- Beat visual styling: downbeats 3px/0.9 alpha, regular 1px/0.5 alpha
- BPM range 55-190 validated on manual entry
- Fine-tune step 0.1 BPM per +/- button click
- 5px hit zone for beat marker selection
- Clear low confidence when user manually edits
- All grid edits auto-save immediately to sidecar
- BPM display shows 2 decimal places
- Modifier keys: no mod=seek, Cmd=grid move, Shift+Cmd=BPM adjust
- Playhead always centered (CDJ-style, no clamping at track edges)
- Ballistics damping factor: 0.92 for momentum scrolling
- BPM snaps to nearest whole or 0.5 (musical values)
- DeckIndex enum (A=0, B=1, None=-1) separate from DeckId for sync layer isolation
- memory_order_release/acquire for BeatGrid pointer stores in SyncManager
- Auto-assign master when first deck enables sync
- Return 1.0 playback rate for all edge cases (master, no sync, invalid BPM)
- Sync rate override: syncRate != 1.0 overrides manual pitch rate
- Exact BPM ratio with full double precision (no rounding for drift prevention)
- SyncButton uses TextButton for SYNC (not ToggleButton, to avoid truncation) and TextButton for Master
- Blue highlight for sync enabled, orange for master
- Floor-based beat calculation for accurate quantized launch timing
- Latency compensation: offset slave start by masterOvershoot for perfect alignment
- Quantized launch plays from slave's next beat (not first beat of track)
- Silence threshold 5% of max energy for leading silence detection in first-beat detection
- Transient threshold 30% of max energy for first meaningful beat
- Two-phase beat detection: silence skip then transient find
- Default sync mode is beat (fast), not downbeat - toggling 'Bar' enables downbeat sync
- Sync mode is global preference, not per-deck - both deck toggles show same state
- Master button text changed from 'M' to 'Master' for clarity
- Track Tempo (lightgrey) vs Playback Tempo (blue) dual display in BPMDisplay
- isUpdating_ guard pattern for callback loop prevention in bidirectional UI
- Sample-based position tracking: int64_t for sample counts, accumulated in audio callback
- Output sample rate (AudioEngine::getSampleRate()) for consistent sample calculations
- Sub-buffer rendering: getNextAudioBlockFrom() for mid-buffer audio start
- Buffer splitting: silence before offset, audio after offset for sample-accurate launch
- resetMasterSamplePosition() for sync on seeks/loads/master changes
- File sample rate (not output rate) for slave source position conversion
- std::round() for all sample conversions to minimize truncation errors
- UI thread pre-seek to prime BufferingAudioSource cache before audio callback trigger
- Cue point default -1.0 means use first beat (sentinel value pattern)
- Sidecar format version 2 for cue point field backward compatibility
- Track list columns: Filename (flex), BPM (60px), Duration (60px)
- Deck badge [A]/[B] prefix on filename in track list
- Track list row height 24px for compact display
- Only lossless formats in track list (.wav, .aiff, .aif, .flac)
- CDJ-style cue: paused + CUE = set, playing + CUE = jump and pause
- Beat snap by default for cue set, Cmd modifier bypasses snap
- Cue marker: 2px red line with "CUE" label box
- Session format version 1 in JSON for forward compatibility
- Atomic write pattern (temp file + rename) for session file crash safety
- Missing file detection sets isMissing flag per TrackEntry on load
- playbackRate defaults to 1.0 if zero in JSON
- Session keyboard shortcuts: Cmd+S save, Cmd+Shift+S save-as, Cmd+O load, Cmd+N new
- Double-click track loads to first non-playing deck (prefer A)
- Auto-save triggers when session file exists
- isLoadingSession flag prevents auto-save during session load
- setPositionAndFlush() for sample-accurate cue jumps (flushes resampler buffers)
- Drag indicator line for track list reorder feedback
- Fixed 336px deck height constant (kDeckHeight) for consistent layout
- Decks+mixer fixed height, track list flex-grow for remaining space

### Pending Todos

1. **Improve scrolling waveform rendering** - Remove flickering effect in ScrollingWaveform display (ui)

### Blockers/Concerns

None - Phase 6 complete. Ready for Phase 7 (Final Polish and Release Preparation).

### Roadmap Evolution

- Phase 5.1 inserted after Phase 5: Refine Sync Features (INSERTED) - sync refinements discovered during Phase 5 work
- Phase 5.2 inserted after Phase 5.1: Sample-Accurate Sync (VERIFIED COMPLETE) - sub-buffer triggering eliminates phasing artifacts

## Session Continuity

Last session: 2026-01-29
Stopped at: Completed quick task 007: Smaller header + Settings menu
Resume file: None
Next: Phase 7 (Final Polish and Release Preparation)

## Quick Tasks Completed

| ID | Name | Date | Summary |
|----|------|------|---------|
| 001 | UI Sizing Fixes | 2026-01-24 | Window height 700->600, SYNC button truncation fixed |
| 002 | Scrolling Waveform Zoom Range | 2026-01-24 | Extended zoom range from 2-30s to 0.5-30s for finer beat alignment |
| 003 | Deck Level Meters Post-Fader | 2026-01-24 | Post-fader metering, -6dB default fader position |
| 004 | Unity Faders + Constant Power Crossfader | 2026-01-25 | Unity gain defaults, cos/sin crossfader curve |
| 005 | Remove Text Labels Under Rate Slider | 2026-01-24 | Removed bpmLabel from PitchFader, slider takes full height |
| 006 | UI Layout Alignment | 2026-01-27 | Fixed mixer/deck alignment, track list flex-grow |
| 007 | Smaller Header + Settings Menu | 2026-01-29 | Header 40->15px, Settings in menu bar with Cmd+, |
