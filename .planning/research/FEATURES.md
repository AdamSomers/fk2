# Feature Research

**Domain:** DJ Application (Two-Deck Mixing, Pitch-Only Tempo Adjustment)
**Researched:** 2026-01-22
**Confidence:** HIGH (based on analysis of major DJ software and documented user expectations)

## Feature Landscape

### Table Stakes (Users Expect These)

Features users assume exist. Missing these = product feels incomplete.

| Feature | Why Expected | Complexity | Notes |
|---------|--------------|------------|-------|
| **Two virtual decks** | Core metaphor of DJ mixing; every DJ app has this | MEDIUM | Independent audio playback engines with controls |
| **Waveform display** | Visual feedback essential for cueing and mixing; standard since 2000s | MEDIUM | Overview + zoomed waveform per deck; color-coded for frequency |
| **BPM detection** | DJs need to know track tempo to mix; all software does this | MEDIUM | Automatic analysis on import; must handle 140-150 BPM range accurately |
| **Beat grid display** | Visual alignment of beats; expected for any sync-capable software | LOW | Grid lines over waveform showing beat positions |
| **Beat grid editing** | Auto-detection imperfect; DJs need to correct mistakes | MEDIUM | Adjust first beat marker, stretch/compress grid, set manual BPM |
| **Playback rate adjustment (pitch fader)** | Fundamental to tempo matching; exists since vinyl | LOW | +/- percentage control of playback speed |
| **Cue points** | Mark positions in tracks for quick navigation; universal feature | MEDIUM | At minimum: 1 main cue + multiple hot cues (4-8 typical) |
| **Crossfader** | Blend between decks; core mixing control | LOW | Software slider or MIDI-mappable |
| **Volume faders per deck** | Independent level control; fundamental mixing | LOW | Per-deck gain/volume |
| **Play/Pause/Cue buttons** | Basic transport controls | LOW | Standard playback controls |
| **Track loading** | Load audio files to decks | LOW | Drag-drop or click-to-load |
| **Library browser** | Navigate music collection | MEDIUM | File browser + search; playlist support |
| **MIDI controller support** | Physical control expected; software-only mixing is rare | HIGH | MIDI learn/mapping for arbitrary controllers |
| **Audio output configuration** | Route audio to correct outputs | MEDIUM | Select output device; headphone cueing setup |
| **Lossless audio support** | Audio quality matters; professionals expect FLAC/WAV/AIFF | LOW | Decode and play lossless formats |

### Differentiators (Competitive Advantage)

Features that set the product apart. Not required, but valued.

| Feature | Value Proposition | Complexity | Notes |
|---------|-------------------|------------|-------|
| **No time-stretching (pitch-only tempo)** | Audiophile quality; no artifacts from DSP processing | LOW | Actually simpler to implement than key lock; appeals to purists |
| **Sidecar metadata files** | Portable cue points/grids; no proprietary database lock-in | MEDIUM | JSON/XML files alongside audio; survives file moves |
| **Session save/restore** | Resume exactly where you left off; valuable for practice | MEDIUM | Save deck states, loaded tracks, positions, cue points |
| **Rock-solid stability** | "Never crashes during a gig" is a real selling point | MEDIUM | Careful architecture; no experimental features |
| **Minimal, utilitarian UI** | Fast loading, clear purpose, no visual clutter | LOW | Deliberate simplicity as a feature |
| **Editable beat grids with precision** | Fine control for psytrance DJs who need exact beat alignment | MEDIUM | Sub-beat precision; handle tempo variations |
| **Sync that respects beat grids** | One-button beat alignment when grids are correct | MEDIUM | Phase-lock to downbeats, not just BPM matching |
| **Focused psytrance BPM range** | Optimized for 135-150 BPM typical of psytrance | LOW | Analysis tuned for genre; faster than generic detection |
| **Headphone pre-listen (PFL)** | Cue next track in headphones while main plays | MEDIUM | Requires dual audio output or split configuration |
| **Offline-first operation** | Works without internet; no streaming dependencies | LOW | Local files only; no cloud requirements |

### Anti-Features (Deliberately NOT Building)

Features that seem good but create problems for this project's philosophy.

| Feature | Why Requested | Why Problematic | Alternative |
|---------|---------------|-----------------|-------------|
| **Time-stretching / Key Lock** | Allows tempo change without pitch change | Degrades audio quality with artifacts; contradicts lossless philosophy; complex DSP adds instability risk | Use pitch-only mixing; select tracks with compatible tempos |
| **Audio effects (reverb, delay, filters)** | Creative performance tools | Adds complexity, potential latency, stability risk; user explicitly doesn't want "fancy DJ tricks" | None - keep it pure |
| **Stem separation (AI)** | Isolate vocals/drums/bass | Computationally expensive; quality varies; adds bloat; not needed for straightforward mixing | None |
| **Video mixing** | Visuals for events | Completely different domain; massive scope creep; VirtualDJ territory | None |
| **Streaming service integration** | Access to large catalogs | Requires internet; DRM concerns; network latency; user has local lossless files | Local library only |
| **Recording/broadcasting** | Capture live mixes | Adds complexity; separate tools (OBS, Audacity) do this better | External recording |
| **Sampler/remix decks** | Trigger samples during sets | User wants simple two-deck mixing, not performance tricks | None |
| **Automatic mixing / AI DJ** | Hands-free mixing | Removes DJ skill; user is a DJ who wants control | None |
| **Social features / playlists sharing** | Community engagement | Bloat; not core to mixing; privacy concerns | None |
| **Subscription model** | Recurring revenue | User prefers one-time purchase or open source; subscriptions lock features behind paywalls | One-time or free |
| **Cloud sync** | Cross-device library | Internet dependency; complexity; user has local workflow | Sidecar files are portable |
| **Scratch simulation** | Vinyl scratching emulation | Complex; niche use case; not relevant to psytrance mixing | None |
| **Quantize / snap-to-beat** | Auto-align actions to beats | Can feel "robotic"; experienced DJs prefer manual control | Optional if added |
| **Lossy format optimization** | Better MP3/AAC handling | User only uses lossless; don't optimize for formats not in use | Focus on FLAC/WAV/AIFF |
| **Extensive effects library** | 40+ effects like Traktor | Contradicts simplicity philosophy; effects are anti-features for this project | None |

## Feature Dependencies

```
[Audio Engine]
    |
    +---> [Deck Playback] ---> [Waveform Display]
    |         |
    |         +---> [Playback Rate Control]
    |         |
    |         +---> [Cue Points] ---> [Hot Cue Buttons]
    |
    +---> [Mixer] ---> [Crossfader]
              |
              +---> [Volume Faders]
              |
              +---> [Audio Output Routing] ---> [Headphone PFL]

[Beat Detection]
    |
    +---> [Beat Grid] ---> [Beat Grid Editor]
                |
                +---> [Sync Function] (requires grids on both decks)

[Library]
    |
    +---> [File Browser]
    |
    +---> [Track Analysis] ---> [BPM Detection]
    |                    |
    |                    +---> [Beat Grid Generation]
    |
    +---> [Metadata Storage] ---> [Sidecar Files]

[Session Management]
    |
    +---> [Save Session] (requires Deck state + Library state)
    |
    +---> [Load Session]

[MIDI Support]
    |
    +---> [MIDI Input] ---> [MIDI Learn/Mapping]
                                |
                                +---> [Bind to any control]
```

### Dependency Notes

- **Sync requires Beat Grids:** Sync function cannot work without accurate beat grids on both tracks
- **Beat Grids require BPM Detection:** Auto-generated grids depend on BPM analysis
- **Waveform enhances Cue Points:** Visual context makes cue point placement easier
- **Session Save requires everything:** Must serialize deck state, track references, cue points, grid edits
- **MIDI Mapping requires UI controls exist:** Can only map to implemented features
- **PFL requires dual output:** Headphone cueing needs separate audio path from main output

## MVP Definition

### Launch With (v1)

Minimum viable product - what's needed to validate the concept.

- [x] **Two deck audio playback** - Core function; can't mix without this
- [x] **Waveform display (overview + zoomed)** - Visual feedback essential
- [x] **BPM detection and display** - Must know track tempo
- [x] **Beat grid display** - Visual beat alignment
- [x] **Playback rate adjustment (pitch fader)** - Tempo matching
- [x] **Basic cue point (main cue)** - Mark mix points
- [x] **Crossfader and volume faders** - Blend and balance
- [x] **Play/Pause/Cue transport** - Basic playback control
- [x] **File browser for track loading** - Get music into decks
- [x] **Lossless audio support (FLAC, WAV, AIFF)** - Quality requirement
- [x] **Audio output selection** - Route to speakers

### Add After Validation (v1.x)

Features to add once core is working.

- [ ] **Beat grid editing** - Correct auto-detection errors; trigger: users report grid problems
- [ ] **Sync button** - One-click beat alignment; trigger: core playback stable
- [ ] **Hot cues (4-8 per track)** - Quick jump points; trigger: basic cue working well
- [ ] **MIDI controller support** - Physical control; trigger: software mixing validated
- [ ] **Headphone PFL** - Pre-listen; trigger: mixer working, need dual output
- [ ] **Sidecar metadata files** - Portable cue points; trigger: cue system finalized
- [ ] **Session save/restore** - Resume work; trigger: all state worth saving exists
- [ ] **Library search** - Find tracks faster; trigger: library grows beyond file browser

### Future Consideration (v2+)

Features to defer until product-market fit is established.

- [ ] **Playlist management** - Organized track collections; defer: file browser sufficient initially
- [ ] **Smart crates / auto-playlists** - Dynamic collections; defer: advanced organization feature
- [ ] **Waveform color options** - Visual preferences; defer: cosmetic
- [ ] **Advanced MIDI mapping UI** - Visual mapper; defer: text config acceptable for v1
- [ ] **History/played tracks log** - Session tracking; defer: nice-to-have
- [ ] **Keyboard shortcuts customization** - Power user feature; defer: defaults work first

## Feature Prioritization Matrix

| Feature | User Value | Implementation Cost | Priority |
|---------|------------|---------------------|----------|
| Two deck playback | HIGH | HIGH | P1 |
| Waveform display | HIGH | MEDIUM | P1 |
| Playback rate control | HIGH | LOW | P1 |
| BPM detection | HIGH | MEDIUM | P1 |
| Beat grid display | HIGH | LOW | P1 |
| Basic transport (play/pause/cue) | HIGH | LOW | P1 |
| Crossfader/volume | HIGH | LOW | P1 |
| File browser | HIGH | LOW | P1 |
| Lossless audio decode | HIGH | LOW | P1 |
| Audio output config | HIGH | MEDIUM | P1 |
| Beat grid editing | HIGH | MEDIUM | P2 |
| Sync function | MEDIUM | MEDIUM | P2 |
| Hot cues (multiple) | MEDIUM | MEDIUM | P2 |
| MIDI support | MEDIUM | HIGH | P2 |
| Headphone PFL | MEDIUM | MEDIUM | P2 |
| Sidecar metadata | MEDIUM | MEDIUM | P2 |
| Session save/restore | MEDIUM | MEDIUM | P2 |
| Library search | MEDIUM | LOW | P2 |
| Playlist management | LOW | MEDIUM | P3 |
| Waveform customization | LOW | LOW | P3 |
| Advanced MIDI UI | LOW | MEDIUM | P3 |

**Priority key:**
- P1: Must have for launch
- P2: Should have, add when possible
- P3: Nice to have, future consideration

## Competitor Feature Analysis

| Feature | Serato DJ Pro | Traktor Pro | rekordbox | Mixxx (Free) | Fk2 Approach |
|---------|---------------|-------------|-----------|--------------|--------------|
| **Price** | $199 | $99 | $10-30/mo | Free | One-time or free |
| **Decks** | 2-4 | 2-4 | 2-4 | 2-4 | 2 only |
| **Key Lock** | Yes | Yes | Yes | Yes | **No** (deliberate) |
| **Effects** | Extensive | 40+ | Many | Many | **None** (deliberate) |
| **Stems** | Yes | Yes | Yes | Partial | **No** |
| **Video** | Addon | No | No | No | **No** |
| **Streaming** | Tidal, etc | Beatport | Yes | Partial | **No** |
| **Beat Grid Edit** | Yes | Yes | Yes | Yes | Yes |
| **MIDI** | Yes | Yes | Yes | Yes | Yes |
| **Lossless** | Yes | Yes | Yes | Yes | Yes |
| **Club Hardware** | Yes | Some | Pioneer only | Generic | N/A |
| **Metadata** | Database | Database | Database | Database | **Sidecar files** |
| **Focus** | Versatility | Effects/Creative | Club/Export | Open/Free | **Stability/Simplicity** |

### Competitive Positioning

Fk2 deliberately occupies a niche that mainstream DJ software has abandoned:

1. **Purity over features** - No effects, no time-stretching, no stems = cleaner audio path
2. **Stability over innovation** - No AI, no cloud, no streaming = fewer failure points
3. **Portability over lock-in** - Sidecar metadata = take your work anywhere
4. **Simplicity over options** - Two decks, pitch mixing = focused tool

This appeals to:
- Audiophile DJs who prioritize sound quality
- Vinyl-mindset DJs who prefer pitch-based mixing
- DJs frustrated with feature bloat and subscription models
- Psytrance/electronic DJs with consistent BPM ranges

## Sources

### Major DJ Software Analysis
- [DJ.Studio - Best DJ Software 2026](https://dj.studio/blog/best-dj-software-2023)
- [MusicRadar - Best DJ Software 2026](https://www.musicradar.com/news/best-dj-software-apps)
- [DeeJay Plaza - Software Comparisons](https://www.deejayplaza.com/en/articles/rekordbox-vs-serato-which-is-better)
- [ZIPDJ - Best DJ Software](https://www.zipdj.com/blog/best-dj-software)
- [Digital DJ Tips - Mixxx Review](https://www.digitaldjtips.com/reviews/mixxx-2-5-1-dj-software/)

### Beat Detection & Grids
- [DJ.Studio - Beatgridding Guide](https://dj.studio/blog/dj-beatgridding)
- [Digital DJ Tips - Advanced Beatgridding](https://www.digitaldjtips.com/advanced-beatgridding-flexible-dynamic-elastic-how-to-do-it/)
- [Lexicon DJ - Rekordbox Beatgrid Analysis](https://www.lexicondj.com/blog/understanding-rekordbox-beatgrid-analysis)

### Cue Points & Workflow
- [We Are Crossfader - Hot Cues Complete Guide](https://wearecrossfader.co.uk/blog/hot-cues-complete-guide/)
- [DJ.Studio - DJ Cue Points Guide](https://dj.studio/blog/dj-cue-points)
- [Final Scratch - Hot Cues vs Memory Cues](https://finalscratch.com/blog/hot-cues-vs-memory-cues/)

### Audio Quality & Formats
- [Beatportal - Best Audio Format for DJs](https://www.beatportal.com/articles/798615-what-is-the-best-audio-format-for-djs)
- [DJ TechTools - Format Guide](https://djtechtools.com/2017/11/08/format-djs-buy-music-djs-guide-mp3-flac-wav/)
- [Key Lock Audio Quality Analysis](https://dsokolovskiy.com/blog/all/master-tempo/)
- [DJ TechTools - Keylock Comparison](https://djtechtools.com/2014/03/16/keylock-in-dj-softwares-compared-serato-dj-traktor-pro-virtual-dj/)

### MIDI & Controllers
- [Mixxx - Hardware Support](https://mixxx.org/)
- [Algoriddim - MIDI Hardware](https://www.algoriddim.com/hardware)
- [Serato - MIDI Mapping](https://support.serato.com/hc/en-us/articles/209377487-MIDI-mapping-with-Serato-DJ-Pro)

### Library Management
- [Lexicon DJ - Library Management](https://www.lexicondj.com)
- [MIXO - Cloud DJ Library](https://www.mixo.dj/)
- [DJ TechTools - MIXO Platform](https://djtechtools.com/2023/05/02/mixo-wants-to-transform-dj-library-management-with-their-new-platform/)

### Psytrance Specific
- [Psytrance Guide](https://psytranceguide.com/)
- [Psytrance Connection - BPM Guide](https://www.psytranceconnection.com/psytrance-bpm/)

### Feature Bloat Analysis
- [Digital DJ Tips - Mixxx Review on Feature Creep](https://www.digitaldjtips.com/reviews/mixxx-2-5-1-dj-software/)
- [Wikipedia - Feature Creep](https://en.wikipedia.org/wiki/Feature_creep)

---
*Feature research for: DJ Application (Fk2)*
*Researched: 2026-01-22*
