# Stack Research

**Domain:** DJ Application (JUCE/C++)
**Researched:** 2026-01-22
**Confidence:** HIGH

## Recommended Stack

### Core Technologies

| Technology | Version | Purpose | Why Recommended | Confidence |
|------------|---------|---------|-----------------|------------|
| JUCE | 8.0.12 | Application framework | Industry standard for audio apps. Cross-platform, mature, excellent audio I/O and GUI. Used by Serato, Traktor internals. | HIGH |
| C++ | C++17 | Language standard | JUCE 8 requires C++17 minimum. Stable, well-supported by Xcode. C++20 has reported compatibility issues with JUCE on macOS. | HIGH |
| CMake | 3.25+ | Build system | Preferred over Projucer for serious projects. Better IDE integration, easier CI/CD, version control friendly. | HIGH |
| Xcode | 14+ | IDE/Compiler | Required for macOS development. Native Apple Silicon support. | HIGH |

### Essential JUCE Modules

| Module | Purpose | Why Required | Confidence |
|--------|---------|--------------|------------|
| `juce_core` | Base utilities | Threading, containers, I/O. Foundation for all other modules. | HIGH |
| `juce_audio_basics` | Audio primitives | AudioBuffer, MidiMessage, sample manipulation. Core audio processing. | HIGH |
| `juce_audio_devices` | Hardware I/O | CoreAudio integration, device enumeration, audio callbacks. | HIGH |
| `juce_audio_formats` | File I/O | WAV, AIFF, FLAC readers. AudioFormatManager, BufferingAudioReader. Essential for lossless playback. | HIGH |
| `juce_audio_utils` | Playback control | AudioTransportSource, AudioThumbnail, AudioThumbnailCache. Core DJ functionality. | HIGH |
| `juce_gui_basics` | UI framework | Component system, layout, painting. All UI elements. | HIGH |
| `juce_gui_extra` | Extended UI | Additional components, system tray. | MEDIUM |
| `juce_events` | Event handling | MessageManager, timers, async callbacks. | HIGH |
| `juce_data_structures` | State management | ValueTree for preferences, deck state. | MEDIUM |

### Audio Format Support

| Format | JUCE Class | Lossless | Notes | Confidence |
|--------|------------|----------|-------|------------|
| WAV | `WavAudioFormat` | Yes | Built-in, no flags needed. 16/24/32-bit int. | HIGH |
| AIFF | `AiffAudioFormat` | Yes | Built-in, no flags needed. Preferred on macOS. | HIGH |
| FLAC | `FlacAudioFormat` | Yes | Requires `JUCE_USE_FLAC=1`. 16/24-bit support. | HIGH |

### Disk Streaming Components

| Class | Purpose | When to Use | Confidence |
|-------|---------|-------------|------------|
| `AudioTransportSource` | Playback control | Start/stop, position, gain. Wraps other sources. | HIGH |
| `ResamplingAudioSource` | Playback rate | Speed control via `setResamplingRatio()`. 1.0 = normal, >1 = faster, <1 = slower. | HIGH |
| `BufferingAudioSource` | Read-ahead buffer | Background thread disk reading. Pass TimeSliceThread to AudioTransportSource. | HIGH |
| `MemoryMappedAudioFormatReader` | Large file access | WAV/AIFF only. Maps file to virtual memory. Fast random access. | MEDIUM |
| `TimeSliceThread` | Background I/O | Manages disk streaming threads. One shared instance for all decks. | HIGH |

### Beat Detection Libraries

| Library | License | Realtime | Features | Recommendation | Confidence |
|---------|---------|----------|----------|----------------|------------|
| **MiniBPM** | GPL-2.0 (commercial available) | No | BPM estimation from audio buffer. No dependencies. C++98. | **PRIMARY** | HIGH |
| aubio | GPL-3.0 | Yes | Beat tracking, tempo, onset detection. C library. Mature but complex. | Alternative | MEDIUM |
| MusicBeatDetector | GPL-3.0 | Yes | Real-time BPM + beat detection. OBTAIN algorithm. | Alternative | MEDIUM |
| Essentia | AGPL-3.0 | No | Comprehensive MIR. RhythmExtractor2013. Overkill for this project. | NOT recommended | HIGH |

**Recommendation: MiniBPM**

MiniBPM is the right choice because:
1. **Minimal footprint** - Two files (`MiniBpm.h`, `MiniBpm.cpp`), zero dependencies
2. **Simplicity** - Does one thing well: estimate BPM from a buffer
3. **License flexibility** - GPL-2.0 with commercial licenses available from Breakfast Quay
4. **Proven** - Copyright 2007-2025, actively maintained
5. **Matches use case** - Psytrance has stable tempo, doesn't need real-time tracking

For beat GRID generation (marking individual beats), you'll need custom implementation using the BPM estimate plus onset detection. Consider implementing simple energy-based onset detection in JUCE rather than adding another library.

### MIDI Support

| Component | Purpose | Notes | Confidence |
|-----------|---------|-------|------------|
| `MidiInput` | Device input | `MidiInput::getAvailableDevices()`, `openDevice()`, `start()` | HIGH |
| `MidiInputCallback` | Message handling | Implement `handleIncomingMidiMessage()` | HIGH |
| `MidiMessage` | Message parsing | Note, CC, pitch bend parsing | HIGH |

JUCE's built-in MIDI support is comprehensive. No third-party libraries needed.

### Waveform Display

| Component | Purpose | Notes | Confidence |
|-----------|---------|-------|------------|
| `AudioThumbnail` | Waveform rendering | Low-resolution cache for efficient drawing | HIGH |
| `AudioThumbnailCache` | Thumbnail storage | Shared cache, survives file close/reopen | HIGH |
| Custom `Component` | Beat grid overlay | Draw beat markers on top of waveform | HIGH |

The waveform component should be custom-built, using `AudioThumbnail` for the audio visualization and a separate overlay layer for beat grid markers.

### Development Tools

| Tool | Purpose | Notes |
|------|---------|-------|
| CMake | Build system | `add_subdirectory` for JUCE as submodule |
| Catch2 | Testing | Unit tests for non-audio code |
| Pluginval | Validation | Not needed (standalone app, not plugin) |
| JUCE_LIVE_CONSTANT | UI iteration | Runtime slider control for magic numbers |

## Build Configuration

### CMakeLists.txt Structure

```cmake
cmake_minimum_required(VERSION 3.25)
project(Fk2 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# JUCE as submodule
add_subdirectory(JUCE)

# Enable FLAC support
set(JUCE_USE_FLAC ON)

juce_add_gui_app(Fk2
    PRODUCT_NAME "Fk2"
    COMPANY_NAME "YourCompany"
    BUNDLE_ID "com.yourcompany.fk2"
)

target_compile_definitions(Fk2 PRIVATE
    JUCE_USE_FLAC=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(Fk2 PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_utils
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_events
    juce::juce_data_structures
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
)
```

### macOS Build Commands

```bash
# Configure (Apple Silicon)
cmake -B build -G "Xcode" -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"

# Build Release
cmake --build build --config Release

# Build Debug (faster iteration)
cmake --build build --config Debug -j8
```

### Project Structure

```
fk2/
  JUCE/                    # Git submodule
  src/
    Main.cpp
    MainComponent.h/.cpp
    audio/
      DeckPlayer.h/.cpp    # Per-deck playback
      BpmDetector.h/.cpp   # MiniBPM wrapper
    ui/
      WaveformDisplay.h/.cpp
      DeckComponent.h/.cpp
      MixerComponent.h/.cpp
    midi/
      MidiController.h/.cpp
  lib/
    minibpm/               # MiniBPM source files
  CMakeLists.txt
```

## Alternatives Considered

| Recommended | Alternative | When to Use Alternative |
|-------------|-------------|-------------------------|
| CMake | Projucer | Rapid prototyping only. Not recommended for production. |
| MiniBPM | aubio | If you need real-time beat tracking during playback. |
| MiniBPM | Essentia | If building MIR features beyond BPM (key detection, genre, etc.). AGPL is problematic. |
| `BufferingAudioSource` | `MemoryMappedAudioFormatReader` | If targeting WAV/AIFF only and want absolute minimum latency. |
| `ResamplingAudioSource` | SoundTouch | If you need time-stretching. NOT needed for this project (speed = pitch change is correct). |

## What NOT to Use

| Avoid | Why | Use Instead |
|-------|-----|-------------|
| SoundTouch / Rubber Band | Time-stretching libraries. Project explicitly requires playback rate adjustment only (no time stretching). | `ResamplingAudioSource` |
| Essentia | AGPL license requires open-sourcing your app OR commercial license. Overkill for BPM detection. | MiniBPM |
| Projucer | Poor version control, clunky workflow, deprecated by community in favor of CMake. | CMake |
| C++20 | Reported compatibility issues with JUCE on macOS, especially VST3 builds. | C++17 |
| `MemoryMappedAudioFormatReader` alone | Doesn't support FLAC. Project requires FLAC support. | `BufferingAudioSource` |
| Loading entire file to memory | Large lossless files (10+ min) will exhaust RAM. | Disk streaming architecture |

## Version Compatibility

| Component | Compatible With | Notes |
|-----------|-----------------|-------|
| JUCE 8.0.12 | Xcode 14+, macOS 12+ | Latest stable. VS2019+, g++7+ |
| JUCE 8.0.12 | C++17 | Minimum required |
| MiniBPM | Any C++98+ | No dependencies, trivial integration |
| CMake 3.25+ | JUCE 8.x | Required for full JUCE CMake API |

## macOS Deployment

| Concern | Recommendation |
|---------|----------------|
| Code Signing | Required for distribution. Apple Developer account needed. |
| Notarization | Required for macOS 10.15+. Use `notarytool` (not deprecated `altool`). |
| Universal Binary | Build with `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` |
| Minimum OS | macOS 10.13+ reasonable. JUCE 8 officially supports 10.15.4+. |

## Architecture Summary for Roadmap

The stack enables this architecture:

```
[Audio Files] ---> [BufferingAudioSource] ---> [ResamplingAudioSource] ---> [AudioTransportSource] ---> [Device Output]
                         ^                            ^
                         |                            |
                   [TimeSliceThread]           [Rate Control]
                   (disk streaming)            (speed/pitch)

[MiniBPM] <--- [Audio Buffer] <--- [File on load]
     |
     v
[Beat Grid Data] ---> [Waveform Component] (overlay)
```

**Key architectural decisions:**
1. **Disk streaming required** - Large lossless files mandate BufferingAudioSource
2. **Shared TimeSliceThread** - One thread serves both decks
3. **BPM detection is offline** - Analyze on file load, not during playback
4. **Rate control = ResamplingAudioSource** - Sync achieved by matching rates

## Sources

- [JUCE GitHub Releases](https://github.com/juce-framework/JUCE/releases) - Version 8.0.12 confirmed (HIGH)
- [JUCE Official Documentation](https://docs.juce.com/master/index.html) - Module and class references (HIGH)
- [JUCE Roadmap Q3 2025](https://juce.com/blog/juce-roadmap-update-q3-2025/) - JUCE 9 CLAP support coming (MEDIUM)
- [MiniBPM GitHub](https://github.com/breakfastquay/minibpm) - License and integration details (HIGH)
- [MiniBPM Official](https://breakfastquay.com/minibpm/) - Feature description (HIGH)
- [Essentia Licensing](https://essentia.upf.edu/licensing_information.html) - AGPL confirmed (HIGH)
- [aubio.org](https://aubio.org/) - GPL license confirmed (HIGH)
- [MusicBeatDetector GitHub](https://github.com/introlab/MusicBeatDetector) - GPL-3.0 license (HIGH)
- [JUCE CMake Guide](https://melatonin.dev/blog/how-to-use-cmake-with-juce/) - Best practices (MEDIUM)
- [JUCE AudioThumbnail Tutorial](https://juce.com/tutorials/tutorial_audio_thumbnail/) - Waveform display (HIGH)
- [JUCE MIDI Tutorial](https://juce.com/tutorials/tutorial_handling_midi_events/) - MIDI input handling (HIGH)
- [Pamplejuce Template](https://github.com/sudara/pamplejuce) - CI/CD and notarization reference (MEDIUM)
- [Melatonin Code Signing Guide](https://melatonin.dev/blog/how-to-code-sign-and-notarize-macos-audio-plugins-in-ci/) - macOS distribution (MEDIUM)
- [awesome-juce](https://github.com/sudara/awesome-juce) - Ecosystem overview (MEDIUM)

---
*Stack research for: Fk2 DJ Application*
*Researched: 2026-01-22*
