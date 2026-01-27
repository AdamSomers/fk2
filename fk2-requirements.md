# Fk2 Requirements Specification

This file was created by Adam and Claude before GSD got involved. It is deprecated 

**Version**: 0.1.0  
**Date**: January 2026  
**Status**: Draft

---

## 1. Overview

### 1.1 Product Description

Fk2 is a DJ application for mixing audio tracks without time stretching. Tempo matching is achieved exclusively through playback rate adjustment (like a turntable). The app emphasizes lossless audio, precise beat alignment, and rock-solid stability.

### 1.2 Philosophy

- No time stretching—tempo sync via playback rate only
- Lossless audio formats only (no MP3, AAC, OGG)
- Stability above all—the app must never crash
- Clean, utilitarian UI with clear labels

### 1.3 Predecessor

Fk2 is a successor to "Fuck," which required manual file naming (BPM in filename) and pre-editing tracks to align to downbeats. Fk2 eliminates these requirements through in-app beat detection and marker editing.

---

## 2. Technical Foundation

### 2.1 Framework

- **JUCE** (C++)
- Latest stable JUCE version at development start

### 2.2 Target Platforms

| Platform | Priority |
|----------|----------|
| macOS | Primary (MVP) |
| Windows | Secondary |
| Linux | Tertiary |

### 2.3 Deployment

- **Standalone application**: Primary target
- **VST3 plugin**: Nice-to-have, post-MVP

### 2.4 Audio Requirements

| Requirement | Specification |
|-------------|---------------|
| Supported formats | WAV, AIFF, FLAC |
| Unsupported formats | MP3, AAC, OGG, and all lossy formats |
| Audio streaming | Disk streaming (not full file loading) |
| Latency | Equal to audio I/O buffer size (user-configured) |
| Sample rates | Support common rates: 44.1k, 48k, 88.2k, 96k |

---

## 3. Core Features

### 3.1 Decks

#### 3.1.1 Deck Count
- Minimum two decks: A and B
- Architecture should allow additional decks in future

#### 3.1.2 Deck Controls
- Play / Pause
- Stop (return to cue point)
- Cue point set/recall
- Playback rate adjustment (pitch/speed control)
- Sync toggle (slave to master tempo)
- Master designation (which deck others sync to)

#### 3.1.3 Deck Display
- Waveform view with playhead
- Current time code (elapsed / remaining)
- Current BPM (adjusted for playback rate)
- Beat grid overlay on waveform
- Level meter

#### 3.1.4 Sync Behavior
- When sync enabled: playback rate adjusts to match master deck's tempo
- Playback start is delayed until next downbeat on master deck
- Sync can be disabled for manual control

---

### 3.2 Waveform Editor / Beat Grid

#### 3.2.1 Beat Detection
- Onset detection on file load
- BPM estimation from onset intervals
- Suggested beat grid based on detection

#### 3.2.2 User Editing
- Zoom in/out on waveform
- Place/move/delete beat markers
- Set BPM by defining distance between two points
- Set downbeat (beat 1) position
- Set cue point

#### 3.2.3 Marker Storage
- Sidecar files: `<trackname>.<ext>.fk2`
- Format: JSON
- Contents:
  - BPM
  - Cue point (sample position)
  - Onset points (array of sample positions)
  - Beat grid anchor + interval
  - File hash (to detect if source file changed)

**Example sidecar structure:**
```json
{
  "version": 1,
  "source_hash": "sha256:abc123...",
  "bpm": 124.5,
  "cue_point": 88200,
  "downbeat": 88200,
  "onsets": [88200, 110250, 132300, ...],
  "beat_grid": {
    "anchor_sample": 88200,
    "samples_per_beat": 21346
  }
}
```

---

### 3.3 Track List

#### 3.3.1 Structure
- Flat list (no folders/playlists in MVP)
- Per-session (not a global library)

#### 3.3.2 Functionality
- Drag and drop files to add
- Drag and drop folders to add (recursive scan for supported formats)
- Reorder tracks via drag
- Remove tracks from list
- Double-click or drag to load into deck

#### 3.3.3 Display
- Track name
- BPM (if analyzed)
- Duration
- Visual indicator if sidecar exists

---

### 3.4 Mixer

#### 3.4.1 Channel Strips
- One strip per deck
- Master strip

#### 3.4.2 Per-Channel Controls
- Volume fader
- Mute button
- Cue/headphone send button
- Level meter
- Output routing selector

#### 3.4.3 Master Controls
- Master fader
- Master level meter
- Crossfader (A ↔ B)

#### 3.4.4 Crossfader
- Default: -3dB center pan law
- Switchable to -6dB center pan law
- Crossfader curve/law saved with session

---

### 3.5 Audio Routing

#### 3.5.1 Default Routing
- All decks → Internal mixer → Outputs 1-2

#### 3.5.2 Configurable Routing
- Per-deck direct output to any device channel pair
- Cue/headphone output routable to any device channel pair
- Support multi-channel audio interfaces

#### 3.5.3 Persistence
- Routing configuration saved with session

---

### 3.6 Cue / Headphone Output

- Dedicated cue bus
- Per-channel cue send buttons
- Routable to any output channel pair
- Independent cue volume control

---

### 3.7 Transport

#### 3.8.1 Global Transport
- Master tempo display
- Tap tempo to set master BPM manually

#### 3.8.2 Per-Deck Transport
- Play / Pause
- Stop (jump to cue)
- Cue set
- Sync on/off
- Master on (designate as tempo master)

---

## 4. User Interface

### 4.1 Design Principles

- Clean, utilitarian aesthetic
- Bitwig-inspired visual language
- Descriptive labels on all controls
- Tooltips displayed in fixed bottom row (not floating)
- High contrast, readable in low-light environments

### 4.2 Main Layout

```
┌─────────────────────────────────────────────────────────────┐
│  Menu Bar                                                   │
├─────────────────────────────────────────────────────────────┤
│  ┌─────────────────────┐    ┌─────────────────────┐        │
│  │     Deck A          │    │      Deck B         │        │
│  │  ┌───────────────┐  │    │  ┌───────────────┐  │        │
│  │  │   Waveform    │  │    │  │   Waveform    │  │        │
│  │  └───────────────┘  │    │  └───────────────┘  │        │
│  │  BPM | Time | Sync  │    │  BPM | Time | Sync  │        │
│  │  Transport Controls │    │  Transport Controls │        │
│  └─────────────────────┘    └─────────────────────┘        │
├─────────────────────────────────────────────────────────────┤
│  ┌──────────┐ ┌──────────┐ ┌──────────┐                    │
│  │ Deck A   │ │ Deck B   │ │ Master   │                    │
│  │ Fader    │ │ Fader    │ │ Fader    │                    │
│  │ [Cue]    │ │ [Cue]    │ │          │                    │
│  └──────────┘ └──────────┘ └──────────┘                    │
│              ════════ Crossfader ════════                   │
├──────────────────────┬──────────────────────────────────────┤
│     Track List       │            Details                   │
│                      │                                      │
└──────────────────────┴──────────────────────────────────────┤
│  [Tooltip / Status Bar]                                     │
└─────────────────────────────────────────────────────────────┘
```

### 4.3 Metering

- Per-deck level meters (stereo)
- Master output meters (stereo)
- Peak hold with decay
- Clipping indicators

### 4.4 Keyboard Shortcuts

Sensible defaults, user-discoverable via tooltips and menu:

| Action | Shortcut |
|--------|----------|
| Play/Pause Deck A | Space or A |
| Play/Pause Deck B | B |
| Cue Deck A | Q |
| Cue Deck B | W |
| Sync Deck A | S |
| Sync Deck B | D |
| Undo | Cmd+Z |
| Redo | Cmd+Shift+Z |
| Save Session | Cmd+S |
| Open Session | Cmd+O |

*Full shortcut list TBD during implementation*

### 4.5 MIDI Control

- MIDI learn: right-click any control → "Learn MIDI"
- MIDI mappings saved with session
- Support for:
  - CC messages (faders, knobs)
  - Note on/off (buttons, triggers)
  - Pitch bend

---

## 5. Session Management

### 5.1 Session File

- File extension: `.fk2session`
- Format: JSON (or binary if performance requires)

### 5.2 Session Contents

- Track list (file paths)
- Deck state:
  - Loaded track
  - Playhead position
  - Cue point
  - Sync state
  - Playback rate
- Mixer state:
  - All fader positions
  - Mute states
  - Cue sends
  - Crossfader position
  - Crossfader law setting
- Audio routing configuration
- MIDI mappings
- Window size/position

### 5.3 Auto-save

- Optional auto-save (user preference)
- Recovery file on crash (if possible)

---

## 6. Stability Requirements

### 6.1 Guiding Principle

**The app must never crash during a performance.**

### 6.2 Defensive Practices

- All file I/O wrapped in error handling
- Graceful handling of:
  - Missing audio files
  - Corrupt audio files
  - Invalid sidecar files
  - Audio device disconnection
  - MIDI device disconnection
- No assertions in release builds that could terminate
- Watchdog for audio thread health

### 6.3 Error Reporting

- User-friendly error messages (not stack traces)
- Errors logged to file for debugging
- Non-fatal errors shown in status bar, not modal dialogs

---

## 7. Development Requirements

### 7.1 Testing

#### Unit Tests
- All non-UI logic must have unit tests
- Beat detection algorithms
- Sync calculations
- Sidecar file parsing/writing
- Session serialization
- Audio buffer handling

#### End-to-End Tests
- E2E tests gate all commits
- Test scenarios:
  - Load track, play, stop
  - Sync two decks
  - Save/load session
  - MIDI mapping

### 7.2 Documentation

#### Code Documentation
- All public APIs documented
- Complex algorithms explained in comments
- Architecture decision records (ADRs) for major choices

#### User Guide
- Maintained in parallel with feature development
- Markdown format in repository
- Covers:
  - Getting started
  - Track preparation workflow
  - Keyboard shortcuts
  - MIDI setup
  - Troubleshooting

### 7.3 Version Control

- All changes documented in commit messages
- Changelog maintained
- Semantic versioning

---

## 8. Future Considerations (Post-MVP)

*Not in scope for initial release, but architecture should not preclude:*

- Looping feature (grab loops from decks, loop stacks, sync)
- Additional decks (C, D, etc.)
- Effects (filter, delay, reverb)
- Sampler / hot cue pads
- Recording output to file
- Global library with search
- Playlists
- VST plugin deployment
- Windows and Linux builds
- Time stretch mode (optional, togglable)

---

## 9. Glossary

| Term | Definition |
|------|------------|
| Beat grid | A series of markers indicating beat positions in a track |
| Cue point | A saved position in a track for quick recall |
| Downbeat | Beat 1 of a bar; the sync reference point |
| Master deck | The deck whose tempo other decks sync to |
| Onset | A detected transient/attack in audio (used for beat detection) |
| Pan law | How volume is adjusted when panning; affects crossfader center volume |
| Playback rate | Speed multiplier; 1.0 = normal, affects pitch and tempo |
| Sidecar file | A metadata file stored alongside the audio file |
| Slave deck | A deck synced to the master deck's tempo |
| Time stretch | Changing tempo without affecting pitch (NOT used in Fk2) |

---

## 10. Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | Jan 2026 | — | Initial draft |

---

## Appendix A: Sidecar File Specification

### File Naming
```
<original_filename>.<original_extension>.fk2
```
Example: `track.wav.fk2`

### Schema (JSON)
```json
{
  "$schema": "http://json-schema.org/draft-07/schema#",
  "type": "object",
  "required": ["version", "source_hash", "bpm", "downbeat"],
  "properties": {
    "version": {
      "type": "integer",
      "description": "Schema version for forward compatibility"
    },
    "source_hash": {
      "type": "string",
      "description": "SHA-256 hash of source audio file, prefixed with 'sha256:'"
    },
    "bpm": {
      "type": "number",
      "description": "Tempo in beats per minute"
    },
    "cue_point": {
      "type": "integer",
      "description": "Cue point position in samples"
    },
    "downbeat": {
      "type": "integer",
      "description": "Position of beat 1 in samples"
    },
    "onsets": {
      "type": "array",
      "items": { "type": "integer" },
      "description": "Detected onset positions in samples"
    },
    "beat_grid": {
      "type": "object",
      "properties": {
        "anchor_sample": { "type": "integer" },
        "samples_per_beat": { "type": "number" }
      }
    }
  }
}
```

---

## Appendix B: Session File Specification

*To be detailed during implementation*

---

## Appendix C: Default Keyboard Shortcuts

*To be finalized during implementation*
