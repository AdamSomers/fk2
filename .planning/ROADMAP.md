# Roadmap: Fk2

## Overview

Fk2 delivers a rock-solid two-deck DJ application built on JUCE with a lock-free audio architecture as its foundation. The roadmap progresses from stable single-deck playback through dual-deck mixing, visualization, beat detection, sync, and session management, culminating in MIDI controller support and comprehensive error handling. Every phase builds on the lock-free foundation established in Phase 1 to ensure the app never fails during live performance.

## Phases

**Phase Numbering:**
- Integer phases (1, 2, 3): Planned milestone work
- Decimal phases (2.1, 2.2): Urgent insertions (marked with INSERTED)

Decimal phases appear between their surrounding integers in numeric order.

- [x] **Phase 1: Audio Foundation** - Lock-free single-deck playback with pitch control
- [x] **Phase 2: Dual Decks + Mixing** - Two-deck mixing with crossfader and volume
- [x] **Phase 3: Waveform Visualization** - Waveform display with playhead and meters
- [x] **Phase 4: Beat Detection + Grids** - BPM detection and editable beat grids
- [x] **Phase 5: Sync Engine** - Phase-locked tempo sync between decks
- [x] **Phase 5.1: Refine Sync Features** - (INSERTED) Sync refinements discovered during Phase 5
- [x] **Phase 5.2: Sample-Accurate Sync** - (INSERTED) Audio-rate sync to eliminate phasing artifacts
- [x] **Phase 6: Session Management** - Cue points, sidecar files, session save/load
- [ ] **Phase 7: MIDI + Stability** - MIDI learn and comprehensive error handling

## Phase Details

### Phase 1: Audio Foundation
**Goal**: User can play a single lossless audio track with pitch adjustment using a lock-free architecture that prevents glitches
**Depends on**: Nothing (first phase)
**Requirements**: DECK-01, DECK-02, DECK-03, DECK-05, AUD-01, AUD-02, AUD-03
**Success Criteria** (what must be TRUE):
  1. User can load a WAV, AIFF, or FLAC file into a deck
  2. User can play, pause, and stop playback
  3. User can adjust playback speed via pitch fader (no time-stretching)
  4. Audio streams from disk without loading entire file into memory
  5. User can select audio output device
**Plans**: 3 plans

Plans:
- [x] 01-01-PLAN.md - JUCE project setup + core audio engine with lock-free DeckAudioSource
- [x] 01-02-PLAN.md - UI components (transport controls, pitch fader, file loading with drag-drop)
- [x] 01-03-PLAN.md - Audio device selection + error handling with educational messages

### Phase 2: Dual Decks + Mixing
**Goal**: User can mix two tracks together using crossfader and per-deck volume controls
**Depends on**: Phase 1
**Requirements**: MIX-01, MIX-03, MIX-04 (MIX-02 master volume deferred)
**Success Criteria** (what must be TRUE):
  1. User can load and play tracks on two independent decks
  2. User can adjust volume per deck via fader
  3. User can blend between decks using crossfader
  4. User can mute individual decks
**Plans**: 3 plans in 3 waves

Plans:
- [x] 02-01-PLAN.md — Lock-free mixer engine with two DeckAudioSources and atomic parameters
- [x] 02-02-PLAN.md — Mixer UI components (VolumeFader, MixerComponent with crossfader)
- [x] 02-03-PLAN.md — Dual-deck layout integration and human verification

### Phase 3: Waveform Visualization
**Goal**: User has visual feedback for mixing with waveforms, playhead, time display, and level meters
**Depends on**: Phase 2
**Requirements**: VIS-01, VIS-03, VIS-04, VIS-05, VIS-06
**Success Criteria** (what must be TRUE):
  1. User sees waveform display with playhead for each deck
  2. User sees current BPM adjusted for playback rate
  3. User sees elapsed and remaining time per deck
  4. User sees level meters per deck with peak hold
  5. User sees master level meter with clip indicator
**Plans**: 4 plans in 3 waves

Plans:
- [x] 03-01-PLAN.md — Lock-free MeterLevels struct and AudioEngine level calculation integration
- [x] 03-02-PLAN.md — Waveform components (WaveformView, OverviewWaveform, ScrollingWaveform) with AudioThumbnail
- [x] 03-03-PLAN.md — Visual feedback components (LevelMeter with peak hold, TimeDisplay, BPMDisplay)
- [x] 03-04-PLAN.md — DeckComponent and MainComponent integration with human verification

### Phase 4: Beat Detection + Grids
**Goal**: Tracks are automatically analyzed for BPM on load, with user-editable beat grids
**Depends on**: Phase 3
**Requirements**: BEAT-01, BEAT-02, BEAT-03, BEAT-04, VIS-02
**Success Criteria** (what must be TRUE):
  1. BPM is detected automatically when track loads
  2. Beat grid is generated from detected BPM and displayed on waveform
  3. User can edit beat grid markers and adjust spacing
  4. User can set downbeat (beat 1) position
**Plans**: 4 plans in 4 waves

Plans:
- [x] 04-01-PLAN.md — MiniBPM integration, BpmDetector, TrackMetadata, BeatGrid data model
- [x] 04-02-PLAN.md — BPM detection integration in DeckComponent, beat grid rendering in ScrollingWaveform
- [x] 04-03-PLAN.md — BPMDisplay editing, beat marker drag interaction, context menu, reset button
- [x] 04-04-PLAN.md — Human verification checkpoint

### Phase 5: Sync Engine
**Goal**: User can sync decks with phase-locked tempo matching aligned to downbeats
**Depends on**: Phase 4
**Requirements**: SYNC-01, SYNC-02, SYNC-03
**Success Criteria** (what must be TRUE):
  1. User can toggle sync on a deck to slave it to master tempo
  2. User can designate which deck is tempo master
  3. Synced deck playback starts on master's next downbeat
  4. Synced decks maintain phase alignment over extended playback
**Plans**: 4 plans in 4 waves

Plans:
- [x] 05-01-PLAN.md — SyncManager with atomic state, playback rate calculation, beat/bar phase tracking
- [x] 05-02-PLAN.md — DeckAudioSource sync rate support, AudioEngine SyncManager integration
- [x] 05-03-PLAN.md — SyncButton UI component, DeckComponent integration, quantized launch
- [x] 05-04-PLAN.md — Human verification checkpoint

### Phase 5.1: Refine Sync Features (INSERTED)
**Goal**: Refine BPM display, rate slider UX, sync options, and beat grid alignment based on user feedback
**Depends on**: Phase 5
**Requirements**: BPM UI refactoring (Track vs Playback tempo), rate slider double-click reset, sync mode toggle, Master button clarity, improved first-beat detection
**Success Criteria** (what must be TRUE):
  1. User sees Track Tempo and Playback Tempo as separate values
  2. User can double-click rate slider to reset to 0%
  3. User can toggle between beat sync and downbeat sync modes
  4. Master button clearly labeled "Master"
  5. Beat grid aligns to first transient, not sample 0 for tracks with silence
**Plans**: 5 plans in 2 waves

Plans:
- [x] 05.1-01-PLAN.md — BPM UI refactoring for dual Track/Playback tempo display
- [x] 05.1-02-PLAN.md — Rate slider double-click reset, remove reset button
- [x] 05.1-03-PLAN.md — Master button text change, sync mode toggle
- [x] 05.1-04-PLAN.md — First-beat detection improvement (skip silence)
- [x] 05.1-05-PLAN.md — Human verification checkpoint

### Phase 5.2: Sample-Accurate Sync (INSERTED)
**Goal**: Eliminate phasing/flamming artifacts by replacing timer-based sync with audio-rate calculations for sample-accurate beat alignment
**Depends on**: Phase 5.1
**Requirements**: Sample-accurate slave start position, audio-rate beat calculations, eliminate timer-based sync timing
**Success Criteria** (what must be TRUE):
  1. Slave deck starts exactly on master's beat grid (no audible phase offset)
  2. Beat sync calculations happen at audio rate, not timer rate
  3. No phasing or flamming artifacts during synced playback
  4. Quantized launch positions are sample-accurate
**Plans**: 3 plans in 3 waves

Plans:
- [x] 05.2-01-PLAN.md — Sample-based position tracking infrastructure (sample positions instead of time)
- [x] 05.2-02-PLAN.md — Sub-buffer audio rendering with buffer-splitting at trigger sample
- [x] 05.2-03-PLAN.md — Human verification checkpoint

### Phase 6: Session Management
**Goal**: User can save/load sessions and track metadata persists via sidecar files
**Depends on**: Phase 5
**Requirements**: DECK-04, SESS-01, SESS-02, SESS-03, SESS-04, SESS-05
**Success Criteria** (what must be TRUE):
  1. User can set and recall cue point on each deck
  2. User can save session to file (.fk2session)
  3. User can load session from file with deck states restored
  4. Track metadata (BPM, cue, grid) persists in sidecar files (.fk2)
  5. User can add tracks via drag-drop and reorder/remove them from list
**Plans**: 5 plans in 3 waves

Plans:
- [x] 06-01-PLAN.md — Cue point data model and sidecar persistence
- [x] 06-02-PLAN.md — Track list model and component with drag-drop
- [x] 06-03-PLAN.md — Cue point UI (CUE button + waveform markers)
- [x] 06-04-PLAN.md — Session model and JSON persistence
- [x] 06-05-PLAN.md — Integration and human verification

### Phase 7: MIDI + Stability
**Goal**: User can map hardware MIDI controllers and the app handles errors gracefully without crashing
**Depends on**: Phase 6
**Requirements**: MIDI-01, MIDI-02, AUD-04, STAB-01, STAB-02, STAB-03, STAB-04, STAB-05
**Success Criteria** (what must be TRUE):
  1. User can MIDI-learn any control via right-click
  2. MIDI mappings are saved with session file
  3. User can route decks to specific output channel pairs
  4. App handles missing audio files gracefully (no crash)
  5. App handles corrupt audio files without crashing
  6. App handles audio device disconnection gracefully
  7. Errors display user-friendly messages and log to file
**Plans**: TBD

Plans:
- [ ] 07-01: TBD
- [ ] 07-02: TBD

## Progress

**Execution Order:**
Phases execute in numeric order: 1 -> 2 -> 3 -> 4 -> 5 -> 5.1 -> 5.2 -> 6 -> 7

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 1. Audio Foundation | 3/3 | Complete | 2026-01-22 |
| 2. Dual Decks + Mixing | 3/3 | Complete | 2026-01-22 |
| 3. Waveform Visualization | 4/4 | Complete | 2026-01-23 |
| 4. Beat Detection + Grids | 4/4 | Complete | 2026-01-23 |
| 5. Sync Engine | 4/4 | Complete | 2026-01-23 |
| 5.1 Refine Sync Features | 5/5 | Complete | 2026-01-24 |
| 5.2 Sample-Accurate Sync | 3/3 | Complete | 2026-01-24 |
| 6. Session Management | 5/5 | Complete | 2026-01-26 |
| 7. MIDI + Stability | 0/TBD | Not started | - |

---
*Roadmap created: 2026-01-22*
*Last updated: 2026-01-26 - Phase 6 complete (5 plans)*
