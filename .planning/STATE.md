# Project State

## Project Reference

See: .planning/PROJECT.md (updated 2026-01-22)

**Core value:** The app must never fail during a live performance
**Current focus:** Phase 5 - Sync Engine

## Current Position

Phase: 5 of 7 (Sync Engine)
Plan: 3 of 4 in current phase
Status: In progress
Last activity: 2026-01-23 - Completed 05-03-PLAN.md

Progress: [█████████████████░░░] ~85%

## Performance Metrics

**Velocity:**
- Total plans completed: 15
- Average duration: 5.3 min
- Total execution time: ~92 min (incl. UAT iterations)

**By Phase:**

| Phase | Plans | Total | Avg/Plan |
|-------|-------|-------|----------|
| 01-audio-foundation | 3 | 27min | 9min |
| 02-dual-decks-mixing | 3 | 13min | 4.3min |
| 03-waveform-visualization | 4 | 23min | 5.8min |
| 04-beat-detection-grids | 4 | ~27min | ~7min |
| 05-sync-engine | 3 | 8min | 2.7min |

**Recent Trend:**
- Last 5 plans: 3min, extended UAT, 2min, 3min, 3min
- Note: 05-03 sync UI integration straightforward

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
- Pre-fader metering: deck levels measured before volume/crossfader applied
- Compare-and-swap for peak accumulation between UI reads
- consumePeak() provides atomic read-and-reset for peak hold display
- Shared AudioThumbnail reference between overview and scrolling views
- 30ms timer for smooth waveform region box sync
- CDJ-style fixed center playhead in scrolling view
- Zoom range 2-30 seconds for scrolling view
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
- SyncButton uses ToggleButton for SYNC and TextButton for Master
- Blue highlight for sync enabled, orange for master
- Quantized launch seeks to track's first downbeat when synced
- 80px width for SyncButton in transport row

### Pending Todos

1. **Improve scrolling waveform rendering** — Remove flickering effect in ScrollingWaveform display (ui)

### Blockers/Concerns

None - Phase 5 plan 03 complete, proceeding to 05-04 (phase indicator and visual sync feedback).

## Session Continuity

Last session: 2026-01-23
Stopped at: Completed 05-03-PLAN.md
Resume file: None
