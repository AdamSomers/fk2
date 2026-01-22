# Architecture Research: JUCE DJ Application

**Domain:** DJ Audio Application (JUCE/C++)
**Researched:** 2026-01-22
**Confidence:** HIGH

## System Overview

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                           GUI Thread (Message Thread)                        │
├─────────────────────────────────────────────────────────────────────────────┤
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────┐  ┌───────────────┐  │
│  │  MainWindow │  │  DeckGUI x2 │  │ WaveformDisplay │  │ PlaylistPanel │  │
│  └──────┬──────┘  └──────┬──────┘  └────────┬────────┘  └───────┬───────┘  │
│         │                │                   │                   │          │
│         └────────────────┴───────────────────┴───────────────────┘          │
│                                     │                                        │
│                          ┌──────────▼──────────┐                            │
│                          │   Transport Model    │ (atomic state)            │
│                          └──────────┬──────────┘                            │
├─────────────────────────────────────┼───────────────────────────────────────┤
│                    Lock-Free FIFO   │   Commands/State                      │
├─────────────────────────────────────┼───────────────────────────────────────┤
│                           Audio Thread (Real-Time)                          │
├─────────────────────────────────────────────────────────────────────────────┤
│  ┌──────────────────────────────────────────────────────────────────────┐  │
│  │                         MixerAudioSource                              │  │
│  │  ┌─────────────────────────┐     ┌─────────────────────────┐         │  │
│  │  │        Deck A           │     │        Deck B           │         │  │
│  │  │  ┌───────────────────┐  │     │  ┌───────────────────┐  │         │  │
│  │  │  │ResamplingAudioSrc │  │     │  │ResamplingAudioSrc │  │         │  │
│  │  │  │  (playback rate)  │  │     │  │  (playback rate)  │  │         │  │
│  │  │  └─────────┬─────────┘  │     │  └─────────┬─────────┘  │         │  │
│  │  │  ┌─────────▼─────────┐  │     │  ┌─────────▼─────────┐  │         │  │
│  │  │  │BufferingAudioSrc  │  │     │  │BufferingAudioSrc  │  │         │  │
│  │  │  │  (disk streaming) │  │     │  │  (disk streaming) │  │         │  │
│  │  │  └─────────┬─────────┘  │     │  └─────────┬─────────┘  │         │  │
│  │  │  ┌─────────▼─────────┐  │     │  ┌─────────▼─────────┐  │         │  │
│  │  │  │AudioTransportSrc  │  │     │  │AudioTransportSrc  │  │         │  │
│  │  │  │  (position/play)  │  │     │  │  (position/play)  │  │         │  │
│  │  │  └─────────┬─────────┘  │     │  └─────────┬─────────┘  │         │  │
│  │  │  ┌─────────▼─────────┐  │     │  ┌─────────▼─────────┐  │         │  │
│  │  │  │AudioFormatReader  │  │     │  │AudioFormatReader  │  │         │  │
│  │  │  │    Source         │  │     │  │    Source         │  │         │  │
│  │  │  └───────────────────┘  │     │  └───────────────────┘  │         │  │
│  │  └─────────────────────────┘     └─────────────────────────┘         │  │
│  └──────────────────────────────────────────────────────────────────────┘  │
│                                     │                                       │
│                          ┌──────────▼──────────┐                           │
│                          │  AudioSourcePlayer  │                           │
│                          └──────────┬──────────┘                           │
│                          ┌──────────▼──────────┐                           │
│                          │ AudioDeviceManager  │                           │
│                          └─────────────────────┘                           │
├─────────────────────────────────────────────────────────────────────────────┤
│                         Background Thread (TimeSliceThread)                  │
├─────────────────────────────────────────────────────────────────────────────┤
│  ┌─────────────────┐  ┌─────────────────┐  ┌─────────────────┐             │
│  │ BufferingClient │  │ BufferingClient │  │ ThumbnailCache  │             │
│  │    (Deck A)     │  │    (Deck B)     │  │    Thread       │             │
│  └─────────────────┘  └─────────────────┘  └─────────────────┘             │
└─────────────────────────────────────────────────────────────────────────────┘
```

## Component Responsibilities

| Component | Responsibility | Communicates With |
|-----------|----------------|-------------------|
| **AudioDeviceManager** | Hardware audio I/O, device selection, sample rate | AudioSourcePlayer |
| **AudioSourcePlayer** | AudioIODeviceCallback adapter for AudioSource chain | AudioDeviceManager, MixerAudioSource |
| **MixerAudioSource** | Combines multiple AudioSources with gain | Deck AudioSources |
| **Deck (AudioSource chain)** | Per-deck playback: transport, buffering, resampling | MixerAudioSource, TimeSliceThread |
| **ResamplingAudioSource** | Real-time playback rate adjustment (pitch+tempo) | BufferingAudioSource |
| **BufferingAudioSource** | Read-ahead disk streaming via background thread | AudioTransportSource, TimeSliceThread |
| **AudioTransportSource** | Play/stop/seek, position tracking | AudioFormatReaderSource |
| **AudioFormatReaderSource** | Reads decoded audio from file | AudioFormatReader |
| **TimeSliceThread** | Shared background thread for disk I/O | BufferingAudioSources |
| **DeckGUI** | Deck controls: play, cue, pitch, waveform | Transport Model |
| **WaveformDisplay** | Waveform rendering with playhead, beat grid | AudioThumbnail, Transport Model |
| **AudioThumbnail** | Low-res waveform data for display | AudioThumbnailCache |
| **Transport Model** | Atomic state shared between GUI and audio threads | DeckGUI, Deck |
| **MidiInputCallback** | MIDI controller input handling | Transport Model |

## Threading Model

### Thread Responsibilities

| Thread | Purpose | Priority | Blocking Allowed |
|--------|---------|----------|------------------|
| **Audio Thread** | Real-time audio rendering | Highest (real-time) | **NEVER** |
| **Message Thread** | GUI updates, user input | Normal | Yes |
| **TimeSliceThread** | Disk I/O, waveform generation | Below normal | Yes |
| **MIDI Thread** | Hardware MIDI callbacks | High | Avoid |

### Critical Rule: Audio Thread Must Never Block

The audio thread calls `getNextAudioBlock()` on a high-priority system thread. Any blocking operation causes audio glitches:

**Forbidden on audio thread:**
- Memory allocation (`new`, `malloc`, `std::vector::push_back`)
- Mutex locking (`std::mutex`, `std::lock_guard`)
- File I/O
- System calls
- GUI operations
- String operations that allocate

**Allowed on audio thread:**
- Reading/writing atomic variables
- Lock-free FIFO read/write
- `memcpy`/`FloatVectorOperations::copy`
- Simple arithmetic
- Pre-allocated buffer access

### Thread Communication Patterns

**GUI to Audio (commands):**
```cpp
// Use atomic for simple values
std::atomic<float> playbackRate{1.0f};
std::atomic<bool> shouldPlay{false};

// In GUI thread:
playbackRate.store(1.05f, std::memory_order_release);

// In audio thread:
float rate = playbackRate.load(std::memory_order_acquire);
```

**Audio to GUI (visualization):**
```cpp
// Use AbstractFifo for audio data to waveform/meters
juce::AbstractFifo fifo{bufferSize};
std::vector<float> buffer;

// Audio thread (producer):
auto [start1, size1, start2, size2] = fifo.write(numSamples);
// Copy to buffer[start1..] and buffer[start2..]
fifo.finishedWrite(size1 + size2);

// GUI thread (consumer):
auto [start1, size1, start2, size2] = fifo.read(available);
// Read from buffer, repaint
fifo.finishedRead(size1 + size2);
```

**Complex commands (e.g., load new track):**
```cpp
// Don't load on audio thread! Use message thread + swap
// GUI thread: Load file, prepare source chain
// Then atomically swap source pointer or use lock-free queue
```

## Recommended Project Structure

```
Source/
├── Main.cpp                      # Entry point, JUCEApplication
├── MainComponent.h/.cpp          # Top-level component, owns AudioDeviceManager
│
├── Audio/                        # Audio processing layer
│   ├── AudioEngine.h/.cpp        # Owns MixerAudioSource, AudioSourcePlayer
│   ├── Deck.h/.cpp               # Single deck: transport chain + state
│   ├── DeckSource.h/.cpp         # AudioSource chain wrapper
│   ├── CrossfadeMixer.h/.cpp     # Two-channel mixer with crossfade
│   └── MidiController.h/.cpp     # MIDI input handling
│
├── Model/                        # Shared state (thread-safe)
│   ├── TransportState.h          # Atomic transport state per deck
│   ├── TrackMetadata.h           # BPM, beat grid, waveform data
│   └── Library.h/.cpp            # Track library management
│
├── GUI/                          # UI components
│   ├── DeckPanel.h/.cpp          # Deck controls container
│   ├── WaveformView.h/.cpp       # Waveform + beat grid + playhead
│   ├── TransportControls.h/.cpp  # Play, cue, sync buttons
│   ├── PitchSlider.h/.cpp        # Playback rate control
│   ├── MixerPanel.h/.cpp         # Crossfader, channel faders
│   └── LibraryPanel.h/.cpp       # Track browser
│
├── Analysis/                     # Track analysis (background)
│   ├── BpmDetector.h/.cpp        # BPM detection algorithm
│   ├── BeatGridBuilder.h/.cpp    # Beat grid calculation
│   └── WaveformGenerator.h/.cpp  # High-res waveform cache
│
└── Utils/                        # Utilities
    ├── LockFreeFifo.h            # Audio-safe FIFO wrapper
    ├── SmoothValue.h             # Parameter smoothing
    └── FileFormats.h             # Supported format registration
```

### Structure Rationale

- **Audio/**: Isolated from GUI concerns. Can be tested without UI.
- **Model/**: Thread-safe state accessible from both Audio and GUI layers.
- **GUI/**: Pure UI components. Never touch audio directly.
- **Analysis/**: Background processing. Runs on worker threads, not audio thread.
- **Utils/**: Reusable primitives.

## Data Flow

### Audio Signal Flow

```
┌──────────────┐
│ Audio File   │
│ (.wav/.flac) │
└──────┬───────┘
       │ AudioFormatReader (decode)
       ▼
┌──────────────────────┐
│ AudioFormatReader    │
│      Source          │
└──────┬───────────────┘
       │ PositionableAudioSource
       ▼
┌──────────────────────┐
│ AudioTransportSource │  ◄── Play/Stop/Seek commands
│  (position, looping) │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│ BufferingAudioSource │  ◄── TimeSliceThread (background read)
│   (disk streaming)   │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│ ResamplingAudioSource│  ◄── Playback rate (atomic)
│  (pitch/tempo)       │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│  Gain Stage          │  ◄── Channel volume (atomic)
│  (per-deck volume)   │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│   MixerAudioSource   │  ◄── Crossfader position
│   (deck A + deck B)  │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│  AudioSourcePlayer   │
│ (IODeviceCallback)   │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│ AudioDeviceManager   │
│   (hardware output)  │
└──────────────────────┘
```

### Control Flow (User Action)

```
User clicks Play
       │
       ▼
┌──────────────────────┐
│     DeckPanel        │  (Message Thread)
│  button callback     │
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│   TransportState     │
│  shouldPlay.store()  │  (Atomic write)
└──────┬───────────────┘
       │ (next audio callback reads it)
       ▼
┌──────────────────────┐
│      DeckSource      │  (Audio Thread)
│  if(shouldPlay) →    │
│  transportSource     │
│      .start()        │
└──────────────────────┘
```

### Beat Sync Flow

```
Deck A: BPM=140, Beat position=0.25
Deck B: BPM=138, Beat position=0.0

User presses "Sync B to A":
       │
       ▼
┌──────────────────────┐
│  Calculate rate:     │
│  140/138 = 1.0145    │  (Message Thread)
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│  deckB.playbackRate  │
│    .store(1.0145)    │  (Atomic)
└──────┬───────────────┘
       │
       ▼
┌──────────────────────┐
│ ResamplingAudioSource│  (Audio Thread)
│ setResamplingRatio() │
└──────────────────────┘
```

## Architectural Patterns

### Pattern 1: AudioSource Chain Composition

**What:** Stack AudioSource wrappers to build processing pipeline
**When:** Always for JUCE audio playback
**Trade-offs:**
- Pro: Clean separation of concerns, each source does one thing
- Pro: JUCE handles lifecycle (prepareToPlay/releaseResources)
- Con: Deep call stack in getNextAudioBlock
- Con: Order matters (buffering must wrap transport, not vice versa)

**Example:**
```cpp
class Deck {
    std::unique_ptr<AudioFormatReaderSource> readerSource;
    std::unique_ptr<AudioTransportSource> transportSource;
    std::unique_ptr<BufferingAudioSource> bufferingSource;
    std::unique_ptr<ResamplingAudioSource> resamplingSource;

    void loadFile(const File& file, AudioFormatManager& formatManager,
                  TimeSliceThread& backgroundThread) {
        auto* reader = formatManager.createReaderFor(file);
        if (!reader) return;

        // Build chain from bottom up
        readerSource = std::make_unique<AudioFormatReaderSource>(reader, true);

        transportSource = std::make_unique<AudioTransportSource>();
        transportSource->setSource(readerSource.get());

        bufferingSource = std::make_unique<BufferingAudioSource>(
            transportSource.get(),
            backgroundThread,
            false,  // don't delete source
            32768,  // buffer size in samples
            2       // channels
        );

        resamplingSource = std::make_unique<ResamplingAudioSource>(
            bufferingSource.get(),
            false,  // don't delete source
            2       // channels
        );
    }

    AudioSource* getAudioSource() { return resamplingSource.get(); }
};
```

### Pattern 2: Atomic State for Thread Communication

**What:** Use atomics for simple values shared between threads
**When:** Single values (bool, float, int) that don't need transactional updates
**Trade-offs:**
- Pro: Lock-free, real-time safe
- Pro: Simple, hard to misuse
- Con: Only works for individual values, not complex state
- Con: No ordering guarantees across multiple atomics without memory barriers

**Example:**
```cpp
struct TransportState {
    std::atomic<bool> playing{false};
    std::atomic<bool> cueing{false};
    std::atomic<float> playbackRate{1.0f};
    std::atomic<double> positionInSeconds{0.0};

    // GUI thread writes, audio thread reads
    void setPlaybackRate(float rate) {
        playbackRate.store(rate, std::memory_order_release);
    }

    // Audio thread reads
    float getPlaybackRate() const {
        return playbackRate.load(std::memory_order_acquire);
    }
};
```

### Pattern 3: Lock-Free FIFO for Audio Visualization

**What:** AbstractFifo for streaming audio data to GUI for waveform/meters
**When:** Real-time visualization that needs actual audio samples
**Trade-offs:**
- Pro: Audio thread never blocks
- Pro: GUI gets smooth updates
- Con: GUI may miss samples if it can't keep up (acceptable for viz)
- Con: Fixed buffer size requires tuning

**Example:**
```cpp
class WaveformBuffer {
    juce::AbstractFifo fifo{4096};
    std::vector<float> buffer{4096};

public:
    // Called from audio thread
    void pushSamples(const float* samples, int numSamples) {
        int start1, size1, start2, size2;
        fifo.prepareToWrite(numSamples, start1, size1, start2, size2);

        if (size1 > 0)
            std::memcpy(buffer.data() + start1, samples, size1 * sizeof(float));
        if (size2 > 0)
            std::memcpy(buffer.data() + start2, samples + size1, size2 * sizeof(float));

        fifo.finishedWrite(size1 + size2);
    }

    // Called from GUI thread
    int pullSamples(float* dest, int maxSamples) {
        int start1, size1, start2, size2;
        fifo.prepareToRead(std::min(maxSamples, fifo.getNumReady()),
                          start1, size1, start2, size2);

        if (size1 > 0)
            std::memcpy(dest, buffer.data() + start1, size1 * sizeof(float));
        if (size2 > 0)
            std::memcpy(dest + size1, buffer.data() + start2, size2 * sizeof(float));

        fifo.finishedRead(size1 + size2);
        return size1 + size2;
    }
};
```

### Pattern 4: Shared TimeSliceThread for Multiple Decks

**What:** Single background thread services all BufferingAudioSources
**When:** Multiple decks need disk streaming
**Trade-offs:**
- Pro: Efficient resource usage (one thread, not N)
- Pro: JUCE handles scheduling automatically
- Con: Heavy I/O on one deck could starve others
- Mitigation: Adequate buffer sizes

**Example:**
```cpp
class AudioEngine {
    TimeSliceThread diskThread{"Disk Streaming"};
    std::array<std::unique_ptr<Deck>, 2> decks;

public:
    AudioEngine() {
        diskThread.startThread(Thread::Priority::normal);

        for (auto& deck : decks) {
            deck = std::make_unique<Deck>();
            // Each deck's BufferingAudioSource uses the same thread
        }
    }

    ~AudioEngine() {
        // Stop decks first (they use the thread)
        for (auto& deck : decks)
            deck.reset();

        diskThread.stopThread(2000);
    }
};
```

## Anti-Patterns

### Anti-Pattern 1: Blocking on Audio Thread

**What people do:** Use mutex, allocate memory, or do I/O in getNextAudioBlock
**Why it's wrong:** Audio thread has strict deadline (~5ms at 48kHz/256 samples). Blocking causes glitches.
**Do this instead:** Pre-allocate all buffers. Use atomics or lock-free queues for communication.

```cpp
// WRONG
void getNextAudioBlock(const AudioSourceChannelInfo& info) {
    std::lock_guard<std::mutex> lock(mutex);  // BLOCKS!
    auto data = loadFromDisk(position);       // BLOCKS!
    processedData.push_back(sample);          // ALLOCATES!
}

// RIGHT
void getNextAudioBlock(const AudioSourceChannelInfo& info) {
    float rate = playbackRate.load();  // Lock-free
    source->getNextAudioBlock(info);   // Delegated buffering
}
```

### Anti-Pattern 2: GUI Updates from Audio Thread

**What people do:** Call Component methods or trigger repaints from audio callback
**Why it's wrong:** GUI is not thread-safe. Causes crashes or undefined behavior.
**Do this instead:** Push data to FIFO, GUI polls on timer.

```cpp
// WRONG
void getNextAudioBlock(...) {
    waveformComponent.setPosition(position);  // CRASH RISK
    repaint();  // CRASH
}

// RIGHT
void getNextAudioBlock(...) {
    positionFifo.push(position);  // Lock-free
}

// In GUI component
void timerCallback() {
    double pos;
    if (positionFifo.pull(pos))
        setPosition(pos);
}
```

### Anti-Pattern 3: Loading Files on Audio Thread

**What people do:** Open and decode files when transport starts
**Why it's wrong:** File I/O is slow and unpredictable
**Do this instead:** Pre-load on message thread, swap sources atomically

```cpp
// WRONG
void start() {
    if (!loaded) {
        reader = formatManager.createReaderFor(file);  // BLOCKS!
    }
    playing = true;
}

// RIGHT
// On message thread:
void loadFile(const File& file) {
    auto newReader = formatManager.createReaderFor(file);
    // Build entire source chain...

    // Then swap (audio thread checks atomic flag)
    newSourceReady.store(true);
}
```

### Anti-Pattern 4: Polling Position Every Sample

**What people do:** Call getPosition() for every sample to update UI
**Why it's wrong:** Wastes CPU, creates contention
**Do this instead:** Update position at block boundaries, smooth in GUI

```cpp
// WRONG (in audio thread)
for (int i = 0; i < numSamples; ++i) {
    currentPosition.store(transport.getPosition());  // Too frequent!
}

// RIGHT
void getNextAudioBlock(...) {
    // Process audio...

    // Update position once per block
    lastPosition.store(transport.getCurrentPosition());
}
```

### Anti-Pattern 5: ResamplingAudioSource Rate Jumps

**What people do:** Set resampling ratio abruptly on user input
**Why it's wrong:** Causes audible clicks/pops
**Do this instead:** Smooth rate changes over time

```cpp
// WRONG
void pitchSliderChanged(float value) {
    resamplingSource.setResamplingRatio(value);  // Instant jump = click
}

// RIGHT
void pitchSliderChanged(float value) {
    targetRate.store(value);
}

void getNextAudioBlock(...) {
    float target = targetRate.load();
    float current = currentRate;

    // Smooth towards target over the block
    float smoothed = current + (target - current) * 0.01f;
    resamplingSource.setResamplingRatio(smoothed);
    currentRate = smoothed;
}
```

## Scalability Considerations

| Scale | Architecture Adjustments |
|-------|--------------------------|
| 2 decks | Single TimeSliceThread, shared AudioThumbnailCache |
| 4 decks | Consider dedicated TimeSliceThread per pair, larger buffer pools |
| 8+ decks | Multiple disk threads, aggressive prefetching, consider memory-mapping |

### Scaling Priorities for Fk2

1. **First priority:** Stable 2-deck operation with zero glitches
2. **Architecture for extensibility:** Deck as self-contained unit
3. **Don't over-engineer:** No need for 8-deck support initially

## Integration Points

### External Hardware

| Integration | Pattern | Notes |
|-------------|---------|-------|
| **Audio Interface** | AudioDeviceManager | Enumerate devices, handle sample rate changes |
| **MIDI Controllers** | MidiInputCallback | High-priority thread, queue to message thread |
| **File System** | TimeSliceThread + BufferingAudioSource | Never block audio thread |

### Internal Boundaries

| Boundary | Communication | Notes |
|----------|---------------|-------|
| **GUI ↔ Audio Engine** | Atomics, AbstractFifo | Never direct calls to audio components from GUI |
| **Deck ↔ Mixer** | AudioSource interface | Mixer pulls from deck sources |
| **Analysis ↔ Model** | Message thread callbacks | BPM/beat grid results stored in TrackMetadata |
| **Library ↔ Decks** | File paths only | Loading happens in Deck, not Library |

## Build Order Implications

Based on dependencies, suggested implementation order:

### Phase 1: Audio Foundation
1. **AudioDeviceManager setup** - Get audio output working
2. **Single deck playback** - File → Reader → Transport → Output
3. **Disk streaming** - Add BufferingAudioSource + TimeSliceThread

### Phase 2: Dual Decks
4. **Second deck** - Duplicate deck, add to MixerAudioSource
5. **Crossfader** - Gain control between decks
6. **Basic transport controls** - Play/pause/seek (atomics)

### Phase 3: Pitch Control
7. **ResamplingAudioSource** - Playback rate control
8. **Smooth rate changes** - Avoid clicks
9. **Pitch fader UI** - Connect to atomic state

### Phase 4: Visualization
10. **AudioThumbnail integration** - Basic waveform
11. **Playhead tracking** - Position FIFO to GUI
12. **Beat grid overlay** - Requires BPM data

### Phase 5: Beat Sync
13. **BPM detection** - Background analysis
14. **Beat grid calculation** - Phase alignment
15. **Sync control** - Match rates and phases

### Phase 6: MIDI
16. **MidiInputCallback** - Hardware input
17. **MIDI mapping** - Commands to atomics
18. **Controller feedback** - LED states (optional)

## Key Recommendations for Fk2

1. **Stability first:** Never compromise audio thread. Every operation must be verified lock-free.

2. **Single TimeSliceThread:** Two decks can share one disk thread. Buffer 32K-64K samples per deck.

3. **Atomic transport state:** Simple struct with atomic members for play/stop/rate. No complex locking.

4. **AbstractFifo for viz:** Push position and waveform data from audio to GUI. Don't poll transport directly.

5. **Rate smoothing mandatory:** ResamplingAudioSource ratio changes must be smoothed to avoid clicks.

6. **Pre-load everything:** File decoding, waveform generation, BPM detection - all on background threads before playback.

7. **Test with large files:** Validate disk streaming with hour-long tracks (psytrance sets).

## Sources

### Official JUCE Documentation (HIGH confidence)
- [AudioProcessor Class Reference](https://docs.juce.com/master/classAudioProcessor.html)
- [AudioSource Class Reference](http://docs.juce.com/master/classAudioSource.html)
- [AudioTransportSource Class Reference](https://docs.juce.com/master/classAudioTransportSource.html)
- [BufferingAudioSource Class Reference](https://docs.juce.com/master/classBufferingAudioSource.html)
- [ResamplingAudioSource Class Reference](https://docs.juce.com/master/classResamplingAudioSource.html)
- [MixerAudioSource Class Reference](https://docs.juce.com/master/classMixerAudioSource.html)
- [TimeSliceThread Class Reference](https://docs.juce.com/master/classTimeSliceThread.html)
- [AbstractFifo Class Reference](http://docs.juce.com/master/classAbstractFifo.html)
- [AudioThumbnail Class Reference](https://docs.juce.com/master/classAudioThumbnail.html)
- [AudioDeviceManager Class Reference](https://docs.juce.com/master/classAudioDeviceManager.html)
- [MidiInputCallback Class Reference](https://docs.juce.com/master/classMidiInputCallback.html)
- [Draw audio waveforms Tutorial](https://juce.com/tutorials/tutorial_audio_thumbnail/)
- [The AudioDeviceManager class Tutorial](https://juce.com/tutorials/tutorial_audio_device_manager/)
- [Handling MIDI events Tutorial](https://juce.com/tutorials/tutorial_handling_midi_events/)

### JUCE Forum Discussions (MEDIUM confidence)
- [Real-Time Multi-Threading in an Audio Application](https://forum.juce.com/t/real-time-multi-threading-in-an-audio-application/44268)
- [Multithreaded DJ App Full Source](https://forum.juce.com/t/multithjreaded-dj-app-full-source/11160)
- [Lock-free queues and visualization](https://forum.juce.com/t/lock-free-queues-and-visualization-of-data/20659)
- [AudioSource vs AudioProcessor](https://forum.juce.com/t/audiosource-vs-audioprocessor/62362)
- [Variable resampling ratio during playback](https://forum.juce.com/t/variable-resampling-ratio-during-playback/43825)
- [AbstractFifo thread safety](https://forum.juce.com/t/abstractfifo-single-consumer-single-producer-thread-safety/50749)

### Example Projects (MEDIUM confidence)
- [DJ-juce by BlairCurrey](https://github.com/BlairCurrey/DJ-juce)
- [djdecks by dubstep-warrior](https://github.com/dubstep-warrior/djdecks)
- [TheDJisOP by Ezema](https://github.com/Ezema/TheDJisOP)

### Real-Time Audio Best Practices (MEDIUM confidence)
- [Using locks in real-time audio processing, safely](https://timur.audio/using-locks-in-real-time-audio-processing-safely)

---
*Architecture research for: JUCE DJ Application*
*Researched: 2026-01-22*
