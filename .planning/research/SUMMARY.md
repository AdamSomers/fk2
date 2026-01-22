# Project Research Summary

**Project:** Fk2 DJ Application
**Domain:** Real-time Audio Application (DJ Software)
**Researched:** 2026-01-22
**Confidence:** HIGH

## Executive Summary

Fk2 is a two-deck DJ application built for psytrance mixing with a purist philosophy: lossless audio only, no time-stretching (pitch-only tempo adjustment), and rock-solid stability for live performance. Expert DJ applications in this space are built using JUCE framework with lock-free real-time audio architectures, disk streaming for large files, and offline beat detection. The critical success factor is audio thread safety—any blocking operation in the audio callback causes glitches that make the application unsuitable for live use.

The recommended approach is JUCE 8.0.12 with C++17, using an AudioSource chain (BufferingAudioSource → ResamplingAudioSource → AudioTransportSource) for each deck, combined with MiniBPM for offline beat detection and lock-free communication between GUI and audio threads. The architecture should prioritize stability over features: pre-allocate all buffers, use atomics for thread communication, and implement graceful degradation when errors occur. The project deliberately avoids feature bloat (no effects, no time-stretching, no AI) to maintain simplicity and reliability.

Key risks are: (1) audio thread violations causing glitches, (2) beat detection octave errors (detecting 140 BPM as 70 BPM), and (3) sync drift between decks over time. These are mitigated by: strict lock-free architecture from day one, genre-aware BPM constraints (130-160 BPM range for psytrance), and phase-locked sync with high-precision tempo tracking.

## Key Findings

### Recommended Stack

JUCE 8.0.12 provides industry-standard audio I/O, cross-platform support, and mature components specifically designed for DJ applications. The framework is used internally by commercial DJ software like Serato and includes proven primitives for disk streaming, waveform rendering, and MIDI control. CMake is preferred over Projucer for production builds due to better IDE integration and version control friendliness.

**Core technologies:**
- **JUCE 8.0.12**: Application framework with C++17 — industry standard for audio apps, mature disk streaming and GUI components
- **MiniBPM**: BPM detection library (GPL-2.0) — minimal footprint, zero dependencies, perfect for offline analysis on file load
- **CMake 3.25+**: Build system — better than Projucer for production, supports universal binaries for macOS
- **CoreAudio**: macOS audio backend via JUCE — native Apple Silicon support, lowest latency available

**Essential JUCE modules:**
- `juce_audio_utils`: AudioTransportSource, BufferingAudioSource, ResamplingAudioSource for playback chain
- `juce_audio_formats`: FLAC/WAV/AIFF lossless format support
- `juce_audio_devices`: CoreAudio integration and device management
- `juce_gui_basics`: Component system for UI
- `juce_events`: Lock-free AbstractFifo for thread communication

**What NOT to use:**
- SoundTouch/Rubber Band (time-stretching contradicts project philosophy)
- Essentia (AGPL license issues, overkill for BPM detection)
- Projucer (poor version control, deprecated by community)
- C++20 (compatibility issues with JUCE on macOS)

### Expected Features

DJ software has evolved standard expectations over 20+ years. Missing table stakes features makes the product feel incomplete, even if technically functional.

**Must have (table stakes):**
- Two virtual decks with independent audio playback
- Waveform display (overview + zoomed) with beat grid overlay
- BPM detection and display (automatic analysis on file load)
- Playback rate adjustment (pitch fader +/- percentage)
- Beat grid editing (correct auto-detection mistakes)
- Cue points (main cue + hot cues for quick navigation)
- Crossfader and per-deck volume faders
- Track loading (file browser + drag-drop)
- Lossless audio support (FLAC, WAV, AIFF)
- Audio output configuration
- MIDI controller support

**Should have (competitive advantage):**
- **No time-stretching (pitch-only)**: Actually simpler to implement than key lock, appeals to audiophile DJs who prioritize sound quality over convenience
- **Sidecar metadata files**: JSON/XML files alongside audio tracks for portable cue points and beat grids; no proprietary database lock-in
- **Sync that respects beat grids**: Phase-locked sync to downbeats, not just BPM matching
- **Rock-solid stability**: Careful architecture, no experimental features, graceful degradation on errors
- **Session save/restore**: Resume exactly where you left off with deck states, loaded tracks, positions
- **Headphone pre-listen (PFL)**: Cue next track in headphones while main plays

**Defer (v2+):**
- Playlist management (file browser sufficient initially)
- Smart crates/auto-playlists (advanced organization)
- Waveform color customization (cosmetic)
- Advanced MIDI mapping UI (text config acceptable for v1)
- History/played tracks log (nice-to-have)

**Anti-features (deliberately NOT building):**
- Time-stretching/Key Lock (degrades audio quality)
- Audio effects (adds complexity, contradicts purist philosophy)
- Stem separation/AI features (bloat, not needed for straightforward mixing)
- Streaming service integration (network dependency, DRM concerns)
- Recording/broadcasting (separate tools do this better)
- Automatic mixing/AI DJ (removes DJ skill)

### Architecture Approach

JUCE DJ applications follow a proven pattern: AudioSource chain composition for each deck, lock-free communication between threads, and shared background thread for disk I/O. The audio thread has strict deadlines (~5ms at 48kHz/256 samples) and cannot perform any blocking operations (memory allocation, file I/O, mutex locks, system calls). This requires atomics or lock-free FIFOs for all thread communication.

**Major components:**

1. **Deck (AudioSource chain)**: Each deck is an independent playback engine with stacked AudioSource wrappers: AudioFormatReaderSource → AudioTransportSource (play/stop/seek) → BufferingAudioSource (disk streaming) → ResamplingAudioSource (pitch/tempo) → MixerAudioSource (crossfade)

2. **Transport Model (atomic state)**: Shared state between GUI and audio threads using std::atomic for simple values (playbackRate, playing, cueing) and AbstractFifo for streaming data (waveform visualization, position updates)

3. **TimeSliceThread (background I/O)**: Single shared thread services both decks' BufferingAudioSources for disk streaming; JUCE handles scheduling automatically

4. **Beat Detection (offline)**: MiniBPM analyzes full track on file load (not during playback); results stored in TrackMetadata and sidecar files

5. **Waveform Display**: AudioThumbnail provides low-resolution waveform cache for efficient rendering; beat grid overlaid as separate layer

6. **MIDI Controller**: MidiInputCallback receives hardware input on high-priority thread, forwards commands via lock-free queue to message thread for processing

**Critical architectural patterns:**
- **AudioSource chain composition**: Stack processing layers (buffering → resampling → transport) with clean separation of concerns
- **Atomics for thread communication**: Lock-free parameter passing between GUI and audio threads
- **AbstractFifo for visualization**: Audio thread pushes samples to GUI via lock-free ring buffer
- **Pre-allocation**: All buffers allocated during prepareToPlay(), never in getNextAudioBlock()

### Critical Pitfalls

From research into production DJ software and JUCE best practices, these are the highest-risk failure modes:

1. **Audio Thread Violations**: Any blocking operation in audio callback (memory allocation, file I/O, mutex locks, Objective-C calls) causes glitches. Prevention: Pre-allocate all buffers in prepareToPlay(), use atomics/AbstractFifo exclusively, never call system frameworks from audio thread. This must be architectural foundation—retrofitting lock-free patterns is extremely costly.

2. **Beat Detection Octave Errors**: BPM detection reports double or half the actual tempo (140 BPM detected as 70 or 280 BPM), breaking sync and beat grids. Prevention: Implement octave disambiguation, use genre-aware tempo constraints (130-160 BPM for psytrance), combine onset detection with autocorrelation, always provide manual BPM tap override.

3. **Sync Drift Between Decks**: Tracks start in sync but gradually drift apart over 30-60 seconds due to floating-point precision loss, clock domain differences, or beatgrid placement errors. Prevention: Use high-precision internal BPM representation (double), implement phase correction (not just tempo matching), define master clock for slave decks, provide visual phase feedback.

4. **Disk Streaming Buffer Underruns**: Read-ahead buffer empties before new data arrives, causing silence or stutters, especially during seeks or with multiple decks on same disk. Prevention: Size buffers for 1-2 seconds of audio, use BufferingAudioSource with adequate buffer (32K-64K samples), pre-buffer on seek, handle underruns gracefully (silence instead of garbage).

5. **Priority Inversion**: Audio thread blocked waiting for lock held by lower-priority thread, causing dropouts. Prevention: Eliminate ALL locks from audio thread path, use lock-free FIFOs exclusively, never use try_lock (can still block).

6. **Variable Playback Rate Artifacts**: Poor interpolation during pitch changes causes aliasing, metallic tones, or digital artifacts. Prevention: Use high-quality interpolation (Lagrange or sinc, not linear), smooth pitch parameter changes, pre-filter when speeding up to prevent aliasing.

## Implications for Roadmap

Based on research dependencies and pitfall timing, the roadmap should follow strict ordering: establish lock-free audio architecture first, add visualization second, implement beat detection third, then sync. Attempting sync before solid beat detection, or visualization before stable playback, leads to costly rework.

### Phase 1: Audio Foundation (Lock-Free Core)
**Rationale:** All other features depend on stable audio playback. Audio thread safety violations discovered late require architecture rewrites costing weeks. This must be correct from day one.

**Delivers:** Single-deck playback of lossless audio files with pitch adjustment, using lock-free architecture that prevents glitches.

**Addresses:**
- Deck playback (table stakes)
- Playback rate adjustment (table stakes)
- Lossless audio support (table stakes)
- Audio output configuration (table stakes)

**Avoids:**
- Audio thread violations (Critical Pitfall 1)
- Priority inversion (Critical Pitfall 5)
- Interpolation artifacts (Critical Pitfall 6)

**Implementation:**
- AudioDeviceManager setup
- Single Deck: AudioFormatReaderSource → AudioTransportSource → BufferingAudioSource → ResamplingAudioSource
- TimeSliceThread for disk streaming
- Atomic transport state (play/pause/rate)
- Smooth rate changes to prevent clicks
- No GUI except minimal controls

**Research flags:** None—well-documented JUCE patterns with official tutorials available.

### Phase 2: Dual Decks + Mixing
**Rationale:** Two decks are minimum viable DJ application. Adds mixer architecture but keeps audio thread constraints. Validates that lock-free design scales to multiple sources.

**Delivers:** Two-deck mixing with crossfader and per-deck volume control. Stable enough for basic mixing without sync.

**Addresses:**
- Two virtual decks (table stakes)
- Crossfader and volume faders (table stakes)
- Track loading (table stakes)

**Avoids:**
- Disk streaming contention (Critical Pitfall 4)
- Memory issues during file load (Critical Pitfall 8)

**Implementation:**
- Duplicate Deck architecture
- MixerAudioSource combining both decks
- Crossfader gain control (atomic)
- Basic file browser for track loading
- Load files on background thread with reference counting
- Validate shared TimeSliceThread handles two decks

**Research flags:** None—scales existing architecture.

### Phase 3: Waveform Visualization
**Rationale:** Visual feedback essential for cueing and mixing. Requires lock-free visualization pipeline from audio to GUI. Validates AbstractFifo patterns before adding beat grid complexity.

**Delivers:** Waveform display (overview + zoomed) with playhead tracking for both decks.

**Addresses:**
- Waveform display (table stakes)
- Visual feedback for mixing

**Avoids:**
- Position polling CPU waste (Anti-Pattern 4)
- GUI updates from audio thread (Anti-Pattern 2)

**Implementation:**
- AudioThumbnail + AudioThumbnailCache
- Custom WaveformView component
- AbstractFifo for position tracking (audio → GUI)
- Timer-based GUI updates (not polling from audio thread)
- Playhead overlay

**Research flags:** None—JUCE provides official AudioThumbnail tutorial.

### Phase 4: Beat Detection + Grids
**Rationale:** Beat grids required for sync feature. Offline analysis avoids real-time constraints. Psytrance-specific BPM range prevents octave errors.

**Delivers:** Automatic BPM detection on file load, beat grid display, manual beat grid editing.

**Addresses:**
- BPM detection and display (table stakes)
- Beat grid display (table stakes)
- Beat grid editing (table stakes)

**Avoids:**
- Beat detection octave errors (Critical Pitfall 2)

**Implementation:**
- Integrate MiniBPM library
- Background thread analysis on file load
- Beat grid calculation from BPM + first beat
- Genre-aware constraints (130-160 BPM initial range)
- Beat grid overlay on waveform
- Manual BPM tap and grid adjustment UI
- Store beat grid in TrackMetadata

**Research flags:** Needs `/gsd:research-phase` for MiniBPM integration specifics and octave disambiguation algorithms.

### Phase 5: Sync Engine
**Rationale:** Depends on accurate beat grids from Phase 4. Phase-locked sync is differentiator but complex; requires high-precision tempo tracking.

**Delivers:** One-button beat alignment with phase locking to downbeats.

**Addresses:**
- Sync button (competitive advantage)
- Phase-locked sync that respects beat grids (differentiator)

**Avoids:**
- Sync drift (Critical Pitfall 3)

**Implementation:**
- Calculate rate ratio from BPM values (high-precision)
- Phase alignment to downbeats
- Master clock definition (one deck master, other slave)
- Continuous phase correction (not just initial alignment)
- Visual phase feedback (waveform or dedicated display)
- Smoothed rate changes to prevent clicks

**Research flags:** Needs `/gsd:research-phase` for phase-lock algorithms and drift correction strategies.

### Phase 6: Cue Points + Session Management
**Rationale:** Cue points enhance workflow but don't affect core stability. Session save/restore valuable for practice but requires all deck state serialization.

**Delivers:** Hot cues (4-8 per track), main cue point, session save/restore.

**Addresses:**
- Cue points (table stakes)
- Hot cues (competitive advantage)
- Session save/restore (competitive advantage)

**Avoids:**
- Position jumping/clicking (Critical Pitfall 7)

**Implementation:**
- Cue point storage in TrackMetadata
- Hot cue buttons triggering seeks with fade-out/fade-in
- Sidecar JSON files for portable metadata
- Session serialization (deck states, loaded tracks, positions, cue points)
- Session load from file

**Research flags:** None—straightforward state management.

### Phase 7: MIDI Controller Support
**Rationale:** Deferred until software mixing validated. Hardware control is table stakes but high implementation cost. Can use software-only UI for initial testing.

**Delivers:** MIDI learn/mapping for arbitrary controllers.

**Addresses:**
- MIDI controller support (table stakes)

**Avoids:**
- MIDI callback blocking (Integration Gotcha)

**Implementation:**
- MidiInputCallback on high-priority thread
- Lock-free queue forwarding MIDI to message thread
- MIDI learn mode (capture CC/note, bind to parameter)
- MIDI mapping persistence
- Controller feedback (LED states, optional)

**Research flags:** Needs `/gsd:research-phase` for MIDI mapping persistence formats and learn mode UX patterns.

### Phase 8: Headphone PFL + Library Features
**Rationale:** Nice-to-have features for polish. Headphone cueing requires dual audio output configuration. Library search improves workflow but not essential.

**Delivers:** Headphone pre-listen, library search, playlist management.

**Addresses:**
- Headphone PFL (competitive advantage)
- Library search (deferred v1.x feature)

**Implementation:**
- Dual audio output routing (main + headphone)
- PFL button per deck (route to headphone instead of main)
- Library search/filter
- Basic playlist support

**Research flags:** Needs `/gsd:research-phase` for CoreAudio dual output configuration.

### Phase Ordering Rationale

1. **Lock-free audio foundation must come first**: All features depend on stable playback. Discovering audio thread violations after building GUI or beat detection requires costly architecture rewrites.

2. **Visualization before beat detection**: Waveform display validates lock-free visualization patterns (AbstractFifo) before adding beat grid complexity. Also provides visual feedback for testing beat detection accuracy.

3. **Beat detection before sync**: Sync engine depends on accurate beat grids. Attempting sync without solid beat detection leads to debugging nightmare where both systems are potentially broken.

4. **Cue points and session management after core stability**: These enhance workflow but don't affect fundamental stability. Can be deferred if timeline pressure exists.

5. **MIDI support deferred**: High implementation cost, low risk. Software-only mixing validates core functionality; hardware control is polish.

### Research Flags

**Phases needing deeper research during planning:**
- **Phase 4 (Beat Detection):** MiniBPM integration specifics, octave disambiguation algorithms for psytrance, onset detection combination strategies
- **Phase 5 (Sync Engine):** Phase-lock algorithms, drift correction strategies, precision requirements for long mixes
- **Phase 7 (MIDI Support):** MIDI mapping file formats, learn mode UX patterns, controller-specific quirks
- **Phase 8 (PFL):** CoreAudio dual output configuration, headphone routing patterns

**Phases with standard patterns (skip research-phase):**
- **Phase 1 (Audio Foundation):** Official JUCE tutorials cover AudioSource chains, BufferingAudioSource, ResamplingAudioSource
- **Phase 2 (Dual Decks):** Scales existing Phase 1 architecture, MixerAudioSource well-documented
- **Phase 3 (Waveform):** JUCE provides official AudioThumbnail tutorial
- **Phase 6 (Cue Points):** Standard state management and file I/O

## Confidence Assessment

| Area | Confidence | Notes |
|------|------------|-------|
| Stack | HIGH | JUCE 8.0.12 verified via GitHub releases; MiniBPM confirmed actively maintained; CMake patterns documented in community guides |
| Features | HIGH | Table stakes features validated across Serato, Traktor, rekordbox, Mixxx; differentiators align with project philosophy |
| Architecture | HIGH | AudioSource chain pattern is standard JUCE approach; lock-free patterns documented in official tutorials and forum discussions |
| Pitfalls | HIGH | Audio thread safety verified through multiple authoritative sources (atastypixel, JUCE forums); beat detection issues confirmed in DJ software forums |

**Overall confidence:** HIGH

Research is based on:
- Official JUCE documentation and tutorials (primary sources)
- Active JUCE forum discussions with maintainer participation
- Analysis of major commercial DJ software (Serato, Traktor, rekordbox) and open-source Mixxx
- Audio engineering best practices from recognized experts (atastypixel, Timur Doumler)
- Psytrance-specific BPM characteristics

### Gaps to Address

1. **MiniBPM octave disambiguation specifics**: Research confirms octave errors are common problem in beat detection, but exact algorithm for psytrance-optimized disambiguation needs implementation investigation. Mitigation: Plan Phase 4 research-phase to study Essentia RhythmExtractor2013 and madmom approaches; always provide manual override.

2. **Sync drift correction precision requirements**: Research identifies sync drift as known problem, but acceptable drift tolerance for psytrance (where BPM is stable) vs. variable-tempo genres unclear. Mitigation: Plan Phase 5 research-phase to benchmark commercial DJ software; test with 10+ minute mixes.

3. **CoreAudio dual output configuration**: Headphone PFL routing patterns not fully researched. Mitigation: Defer to Phase 8; investigate during planning whether separate device or split channels pattern is preferred.

4. **MIDI controller feedback**: LED state sync and controller-specific quirks not fully researched. Mitigation: Plan Phase 7 research-phase; start with generic MIDI learn, add controller-specific support based on user hardware.

## Sources

### Primary (HIGH confidence)

**JUCE Official:**
- [JUCE GitHub Releases](https://github.com/juce-framework/JUCE/releases) — Version 8.0.12 confirmed
- [JUCE Documentation](https://docs.juce.com/master/index.html) — AudioSource classes, AbstractFifo, AudioThumbnail
- [JUCE Audio Thumbnail Tutorial](https://juce.com/tutorials/tutorial_audio_thumbnail/)
- [JUCE Handling MIDI Events Tutorial](https://juce.com/tutorials/tutorial_handling_midi_events/)

**Audio Thread Safety:**
- [Four Common Mistakes in Audio Development](https://atastypixel.com/four-common-mistakes-in-audio-development/)
- [JUCE Forum: Best Coding Practices](https://forum.juce.com/t/best-coding-practices-for-audio-applications-2-questions-both-answered/32297)
- [JUCE Forum: Lock-free Queues](https://forum.juce.com/t/lock-free-queues-and-visualization-of-data/20659)

**Beat Detection:**
- [MiniBPM GitHub](https://github.com/breakfastquay/minibpm) — Library confirmed actively maintained
- [Essentia Beat Detection Tutorial](https://essentia.upf.edu/tutorial_rhythm_beatdetection.html)
- [Mixxx Wiki: Downbeats and Phrase Detection](https://github.com/mixxxdj/mixxx/wiki/Downbeats-And-Phrase-Detection)

### Secondary (MEDIUM confidence)

**DJ Software Analysis:**
- [DJ.Studio - Best DJ Software 2026](https://dj.studio/blog/best-dj-software-2023)
- [MusicRadar - Best DJ Software 2026](https://www.musicradar.com/news/best-dj-software-apps)
- [Digital DJ Tips - Mixxx Review](https://www.digitaldjtips.com/reviews/mixxx-2-5-1-dj-software/)

**Architecture Patterns:**
- [JUCE Forum: Real-Time Multi-Threading](https://forum.juce.com/t/real-time-multi-threading-in-an-audio-application/44268)
- [JUCE Forum: Multithreaded DJ App Source](https://forum.juce.com/t/multithjreaded-dj-app-full-source/11160)
- [Melatonin CMake Guide](https://melatonin.dev/blog/how-to-use-cmake-with-juce/)

**Sync and Timing:**
- [VirtualDJ Forum: Sync Drift](https://www.virtualdj.com/forums/256455/VirtualDJ_Technical_Support/In_Serato_No_Issues_-_In_VDJ_Sync_Drift.html)
- [DJ TechTools: Latency Guide](https://djtechtools.com/2011/05/03/latency-a-brief-guide/)

### Tertiary (LOW confidence)

**Psytrance-Specific:**
- [Psytrance BPM Guide](https://www.psytranceconnection.com/psytrance-bpm/) — BPM range 130-160 confirmed

---
*Research completed: 2026-01-22*
*Ready for roadmap: yes*
