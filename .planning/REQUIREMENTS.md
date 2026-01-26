# Requirements: Fk2

**Defined:** 2026-01-22
**Core Value:** The app must never fail during a live performance

## v1 Requirements

Requirements for initial release. Each maps to roadmap phases.

### Decks

- [x] **DECK-01**: User can load audio track into either deck
- [x] **DECK-02**: User can play, pause, and stop playback on each deck
- [x] **DECK-03**: User can adjust playback rate (pitch/speed) on each deck
- [x] **DECK-04**: User can set and recall cue point on each deck
- [x] **DECK-05**: Audio streams from disk (not loaded entirely into memory)

### Visual

- [x] **VIS-01**: User sees waveform display with playhead for each deck
- [x] **VIS-02**: User sees beat grid overlay on waveform
- [x] **VIS-03**: User sees current BPM adjusted for playback rate
- [x] **VIS-04**: User sees elapsed and remaining time
- [x] **VIS-05**: User sees level meters per deck with peak hold
- [x] **VIS-06**: User sees master level meter with clip indicator

### Beat System

- [x] **BEAT-01**: BPM is detected automatically when track loads
- [x] **BEAT-02**: Beat grid is generated from detected BPM
- [x] **BEAT-03**: User can edit beat grid (move markers, adjust spacing)
- [x] **BEAT-04**: User can set downbeat (beat 1) position

### Mixer

- [x] **MIX-01**: User can adjust volume per deck via fader
- [ ] **MIX-02**: User can adjust master output volume
- [x] **MIX-03**: User can blend decks using crossfader
- [x] **MIX-04**: User can mute individual decks

### Sync

- [x] **SYNC-01**: User can toggle sync on a deck (slave to master tempo)
- [x] **SYNC-02**: User can designate which deck is tempo master
- [x] **SYNC-03**: Sync'd deck playback starts on master's next downbeat

### MIDI

- [ ] **MIDI-01**: User can MIDI-learn any control (right-click to map)
- [ ] **MIDI-02**: MIDI mappings are saved with session file

### Session

- [x] **SESS-01**: User can save session to file (.fk2session)
- [x] **SESS-02**: User can load session from file
- [x] **SESS-03**: Sidecar files (.fk2) store track metadata (BPM, cue, grid)
- [x] **SESS-04**: User can add tracks via drag-drop (files or folders)
- [x] **SESS-05**: User can reorder and remove tracks from list

### Audio

- [x] **AUD-01**: App supports WAV, AIFF, and FLAC formats
- [x] **AUD-02**: App rejects lossy formats (MP3, AAC, OGG)
- [x] **AUD-03**: User can select audio output device
- [ ] **AUD-04**: User can route decks to specific output channel pairs

### Stability

- [ ] **STAB-01**: App handles missing audio files gracefully
- [ ] **STAB-02**: App handles corrupt audio files without crashing
- [ ] **STAB-03**: App handles audio device disconnection gracefully
- [ ] **STAB-04**: Errors display user-friendly messages (not stack traces)
- [ ] **STAB-05**: Errors log to file for debugging

## v2 Requirements

Deferred to future release. Tracked but not in current roadmap.

### Cue System

- **CUE-01**: User can set multiple hot cues per track (4-8)
- **CUE-02**: User can jump to hot cues instantly

### Headphone

- **HP-01**: User can route cue/headphone output to separate channel pair
- **HP-02**: User can send individual decks to cue bus
- **HP-03**: User can adjust cue output volume independently

### Library

- **LIB-01**: User can search tracks by name
- **LIB-02**: User can create and manage playlists

### Platform

- **PLAT-01**: App runs on Windows
- **PLAT-02**: App runs on Linux

## Out of Scope

Explicitly excluded. Documented to prevent scope creep.

| Feature | Reason |
|---------|--------|
| Time stretching | Philosophical choice — degrades audio quality, contradicts lossless philosophy |
| Lossy formats (MP3, AAC, OGG) | Fidelity is non-negotiable for target user |
| Audio effects (filter, delay, reverb) | Contradicts simplicity philosophy — user doesn't want tricks |
| Looping / loop stacks | Post-MVP consideration, adds complexity |
| Sampler / hot cue pads | Post-MVP, not needed for straightforward mixing |
| Recording output | External tools do this better (OBS, Audacity) |
| Global library with search | Session-based workflow for v1 |
| VST3 plugin | Standalone first, plugin later |
| Streaming service integration | Local files only, no internet dependency |
| Video mixing | Completely different domain |
| AI features (stems, auto-mix) | Adds complexity, removes DJ control |

## Traceability

Which phases cover which requirements. Updated during roadmap creation.

| Requirement | Phase | Status |
|-------------|-------|--------|
| DECK-01 | Phase 1 | Complete |
| DECK-02 | Phase 1 | Complete |
| DECK-03 | Phase 1 | Complete |
| DECK-04 | Phase 6 | Complete |
| DECK-05 | Phase 1 | Complete |
| VIS-01 | Phase 3 | Complete |
| VIS-02 | Phase 4 | Complete |
| VIS-03 | Phase 3 | Complete |
| VIS-04 | Phase 3 | Complete |
| VIS-05 | Phase 3 | Complete |
| VIS-06 | Phase 3 | Complete |
| BEAT-01 | Phase 4 | Complete |
| BEAT-02 | Phase 4 | Complete |
| BEAT-03 | Phase 4 | Complete |
| BEAT-04 | Phase 4 | Complete |
| MIX-01 | Phase 2 | Complete |
| MIX-02 | Phase 2 | Deferred |
| MIX-03 | Phase 2 | Complete |
| MIX-04 | Phase 2 | Complete |
| SYNC-01 | Phase 5 | Complete |
| SYNC-02 | Phase 5 | Complete |
| SYNC-03 | Phase 5 | Complete |
| MIDI-01 | Phase 7 | Pending |
| MIDI-02 | Phase 7 | Pending |
| SESS-01 | Phase 6 | Complete |
| SESS-02 | Phase 6 | Complete |
| SESS-03 | Phase 6 | Complete |
| SESS-04 | Phase 6 | Complete |
| SESS-05 | Phase 6 | Complete |
| AUD-01 | Phase 1 | Complete |
| AUD-02 | Phase 1 | Complete |
| AUD-03 | Phase 1 | Complete |
| AUD-04 | Phase 7 | Pending |
| STAB-01 | Phase 7 | Pending |
| STAB-02 | Phase 7 | Pending |
| STAB-03 | Phase 7 | Pending |
| STAB-04 | Phase 7 | Pending |
| STAB-05 | Phase 7 | Pending |

**Coverage:**
- v1 requirements: 37 total
- Mapped to phases: 37
- Unmapped: 0

---
*Requirements defined: 2026-01-22*
*Last updated: 2026-01-26 after Phase 6 complete*
