# Fk2

## What This Is

A DJ application for mixing audio tracks using playback rate adjustment only — no time stretching. Built for a psytrance DJ who tours internationally and demands lossless audio fidelity and rock-solid stability over fancy features. Successor to a Max patch called "Fuck" that worked but required tedious manual file preparation.

## Core Value

**The app must never fail during a live performance.** Stability trumps features. If it crashes on stage, nothing else matters.

## Requirements

### Validated

(None yet — ship to validate)

### Active

- [ ] Two-deck mixing with play/pause/stop/cue controls
- [ ] Playback rate adjustment for tempo matching (no time stretching)
- [ ] Sync toggle that locks a deck to the master deck's tempo
- [ ] Downbeat-aligned playback start when sync is enabled
- [ ] Waveform display with playhead and beat grid overlay
- [ ] Beat detection on file load with BPM estimation
- [ ] User-editable beat markers and downbeat position
- [ ] Sidecar files (.fk2) storing BPM, cue point, beat grid per track
- [ ] Track list with drag-and-drop file/folder import
- [ ] Mixer with per-deck faders, mute, cue send
- [ ] Master fader and crossfader
- [ ] Cue/headphone output routable to any output pair
- [ ] Configurable audio routing for multi-channel interfaces
- [ ] Session save/load (.fk2session)
- [ ] MIDI learn for hardware controller mapping
- [ ] Lossless audio only: WAV, AIFF, FLAC (reject lossy formats)
- [ ] Disk streaming (not full file loading into memory)
- [ ] Keyboard shortcuts for common actions
- [ ] Level meters with peak hold and clip indicators
- [ ] Graceful error handling — no crashes, user-friendly messages

### Out of Scope

- Time stretching — philosophical choice, not a limitation
- Lossy formats (MP3, AAC, OGG) — fidelity is non-negotiable
- Effects (filter, delay, reverb) — keep it simple
- Looping / loop stacks — post-MVP consideration
- Sampler / hot cue pads — post-MVP
- Recording output — post-MVP
- Global library with search — session-based workflow for now
- Playlists / folders — flat track list is sufficient
- VST3 plugin — standalone first, plugin later
- Windows / Linux — macOS primary, others post-MVP

## Context

**Predecessor:** A Max/MSP patch called "Fuck" that worked well for years. Simple UI, did the job. Pain points: required BPM in filenames, tracks had to be pre-edited to align downbeats, read from a single folder only, Max made changes cumbersome.

**User:** A psytrance DJ who performs internationally. Psytrance is steady 4/4 at 140-150 BPM — beat matching is straightforward but must be precise. He's a fidelity purist who cares about audio quality over DJ tricks.

**Success criteria:** He can show up to a gig, load his tracks, and mix confidently without the old prep ritual. When that happens, Fk2 is done.

## Constraints

- **Framework**: JUCE (C++) — latest stable version at dev start
- **Platform**: macOS primary (MVP), Windows/Linux secondary
- **Audio formats**: Lossless only (WAV, AIFF, FLAC)
- **Latency**: Equal to audio I/O buffer size (user-configured)
- **Sample rates**: 44.1k, 48k, 88.2k, 96k
- **UI philosophy**: Clean, utilitarian, Bitwig-inspired. Labels on controls, tooltips in fixed status bar (not floating)

## Key Decisions

| Decision | Rationale | Outcome |
|----------|-----------|---------|
| No time stretching | Preserves audio fidelity, matches turntable workflow | — Pending |
| Lossless only | User demands fidelity, simplifies decoder support | — Pending |
| JUCE framework | Industry standard for audio apps, cross-platform | — Pending |
| Sidecar files over database | Metadata travels with files, no library corruption risk | — Pending |
| Session-based (no global library) | Matches DJ workflow, simpler architecture | — Pending |

---
*Last updated: 2025-01-22 after initialization*
