# Phase 1: Audio Foundation - Research

**Researched:** 2026-01-22
**Domain:** JUCE real-time audio engine with lock-free architecture
**Confidence:** HIGH

## Summary

This phase builds the foundation for a DJ application: a single-deck audio player that streams lossless audio from disk with pitch control. The standard approach in JUCE is to chain AudioSource objects (AudioFormatReaderSource -> ResamplingAudioSource -> AudioTransportSource) with background thread buffering via TimeSliceThread. Lock-free communication between audio and UI threads is achieved through std::atomic for simple values and AbstractFifo for message queues.

The critical constraint is the lock-free requirement: the audio thread must never block. This rules out mutexes, memory allocation, and file I/O on the audio callback. All disk streaming happens via BufferingAudioReader or AudioTransportSource's built-in buffering, both of which use a TimeSliceThread for background file reading.

**Primary recommendation:** Use AudioTransportSource with TimeSliceThread buffering, wrap in ResamplingAudioSource for pitch control, and implement all UI/audio communication via atomics. Never allocate memory or acquire locks in getNextAudioBlock().

## Standard Stack

The established libraries/tools for this domain:

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| JUCE | 8.0.12 | Audio application framework | Industry standard for audio apps, cross-platform, extensive audio primitives |
| juce_audio_formats | (JUCE module) | Audio file reading (WAV, AIFF, FLAC) | Built-in support, registerBasicFormats() + JUCE_USE_FLAC |
| juce_audio_devices | (JUCE module) | Audio device I/O management | AudioDeviceManager handles all platform audio APIs |
| juce_audio_basics | (JUCE module) | AudioSource, AudioBuffer, threading primitives | Foundation classes for audio processing |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| juce_gui_basics | (JUCE module) | UI components (Slider, Button, FileDragDropTarget) | All user interface elements |
| CMake | 3.22+ | Build system | Modern JUCE projects use CMake over Projucer |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| BufferingAudioReader | MemoryMappedAudioFormatReader | Memory-mapped is faster for random access but only works with WAV/AIFF (not FLAC), and relies on OS virtual memory |
| AudioTransportSource | Custom AudioSource chain | More control but more complexity; AudioTransportSource handles rate conversion and buffering automatically |
| std::atomic | juce::SpinLock | SpinLocks are common but still waste CPU cycles; atomics are simpler for single values |

### Module Configuration

```cmake
# CMakeLists.txt - Enable FLAC support
target_compile_definitions(${PROJECT_NAME}
    PRIVATE
        JUCE_USE_FLAC=1
)
```

## Architecture Patterns

### Recommended Project Structure

```
src/
├── Main.cpp                    # Application entry point
├── MainComponent.h/cpp         # Top-level component, owns AudioDeviceManager
├── audio/
│   ├── DeckAudioSource.h/cpp   # AudioSource chain for a single deck
│   └── AudioEngine.h/cpp       # Owns TimeSliceThread, coordinates decks
├── ui/
│   ├── DeckComponent.h/cpp     # Deck UI (waveform, transport, pitch)
│   ├── TransportControls.h/cpp # Play/Pause/Stop/Cue buttons
│   └── PitchFader.h/cpp        # Pitch slider with BPM display
└── utils/
    └── FileLoader.h/cpp        # Async file loading with progress
```

### Pattern 1: AudioSource Chain

**What:** Chain AudioSource objects to build a processing pipeline
**When to use:** Always for JUCE audio applications

```cpp
// Source: JUCE official tutorial - Build an audio player
// Chain: File Reader -> Resampling -> Transport Control -> Output

class DeckAudioSource : public juce::AudioSource
{
public:
    void loadFile(const juce::File& file)
    {
        auto* reader = formatManager.createReaderFor(file);
        if (reader != nullptr)
        {
            auto newSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);

            // Wrap in ResamplingAudioSource for pitch control
            resamplingSource = std::make_unique<juce::ResamplingAudioSource>(
                newSource.get(), false, 2);

            // AudioTransportSource handles playback control + buffering
            transportSource.setSource(
                resamplingSource.get(),
                32768,                    // read-ahead buffer size
                &readAheadThread,         // background thread for disk reading
                reader->sampleRate,       // source sample rate
                2                         // max channels
            );

            readerSource = std::move(newSource);
        }
    }

    void setPlaybackRate(double rate)
    {
        // Rate > 1.0 = faster/higher pitch, < 1.0 = slower/lower pitch
        resamplingSource->setResamplingRatio(rate);
    }

private:
    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread readAheadThread { "audio-read-ahead" };
    juce::AudioTransportSource transportSource;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    std::unique_ptr<juce::ResamplingAudioSource> resamplingSource;
};
```

### Pattern 2: Lock-Free UI/Audio Communication

**What:** Use atomics for parameters, never locks on audio thread
**When to use:** Any communication between UI and audio threads

```cpp
// Source: timur.audio - Using locks in real-time audio processing safely

class DeckAudioSource : public juce::AudioSource
{
public:
    // Called from UI thread
    void setPitchRatio(float ratio)
    {
        pitchRatio.store(ratio, std::memory_order_relaxed);
    }

    // Called from audio thread
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override
    {
        // Read atomic - lock-free
        float currentRatio = pitchRatio.load(std::memory_order_relaxed);
        resamplingSource->setResamplingRatio(currentRatio);

        transportSource.getNextAudioBlock(bufferToFill);
    }

private:
    std::atomic<float> pitchRatio { 1.0f };
};
```

### Pattern 3: Background File Loading with Progress

**What:** Load files on background thread, report progress to UI
**When to use:** Loading any audio file to prevent UI freezing

```cpp
// Source: JUCE Looping audio tutorial (advanced)

class FileLoader : public juce::Thread
{
public:
    FileLoader() : Thread("file-loader") {}

    void loadFile(const juce::File& file, std::function<void(float)> progressCallback,
                  std::function<void(juce::AudioFormatReader*)> completionCallback)
    {
        fileToLoad = file;
        onProgress = progressCallback;
        onComplete = completionCallback;
        startThread();
    }

    void run() override
    {
        auto* reader = formatManager.createReaderFor(fileToLoad);
        if (reader != nullptr)
        {
            // Report progress (actual progress tracking would need more work)
            juce::MessageManager::callAsync([this]() { onProgress(1.0f); });
            juce::MessageManager::callAsync([this, reader]() { onComplete(reader); });
        }
    }

private:
    juce::File fileToLoad;
    juce::AudioFormatManager formatManager;
    std::function<void(float)> onProgress;
    std::function<void(juce::AudioFormatReader*)> onComplete;
};
```

### Pattern 4: File Format Validation

**What:** Validate file format before loading, reject unsupported formats
**When to use:** When user loads a file via drag-drop or file picker

```cpp
// Source: JUCE AudioFormatManager documentation

bool isFormatSupported(const juce::File& file)
{
    // Check extension first (fast)
    juce::String ext = file.getFileExtension().toLowerCase();
    if (ext != ".wav" && ext != ".aiff" && ext != ".aif" && ext != ".flac")
    {
        return false;
    }

    // Try to create reader (validates header)
    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager.createReaderFor(file));

    return reader != nullptr;
}

void handleUnsupportedFormat(const juce::File& file)
{
    juce::String ext = file.getFileExtension().toLowerCase();

    // Check if it's a lossy format we specifically reject
    if (ext == ".mp3" || ext == ".aac" || ext == ".ogg" || ext == ".m4a")
    {
        // Educational error message about lossless philosophy
        showLossyFormatError(file);
    }
    else
    {
        // Generic unsupported format error
        showGenericFormatError(file);
    }
}
```

### Anti-Patterns to Avoid

- **Memory allocation on audio thread:** Never use `new`, `std::vector::push_back()`, or any allocating operation in getNextAudioBlock(). Pre-allocate all buffers in prepareToPlay().

- **Mutex/lock on audio thread:** Never use std::mutex or juce::CriticalSection on audio thread. Even try_lock() is problematic because unlock() involves OS scheduler. Use std::atomic or SpinLock with try-lock only.

- **File I/O on audio thread:** Never read files directly in getNextAudioBlock(). Use BufferingAudioReader or AudioTransportSource with TimeSliceThread for all disk access.

- **Blocking UI thread during file load:** Long files can take seconds to analyze. Always load on background thread and report progress.

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Disk streaming | Custom file reading in audio callback | AudioTransportSource with TimeSliceThread | Handles buffering, thread safety, sample rate conversion |
| Resampling/pitch | Manual interpolation | ResamplingAudioSource | Quality interpolation, handles edge cases |
| Audio file parsing | Custom WAV/AIFF parsers | AudioFormatManager + AudioFormatReader | Handles all format variations, metadata, edge cases |
| Device enumeration | Platform-specific APIs | AudioDeviceManager | Cross-platform, handles device changes, saves settings |
| Lock-free FIFO | Custom ring buffer | juce::AbstractFifo | Correctly implements memory barriers, proven implementation |
| Thread-safe value | Manually synchronized variable | std::atomic<float/int> | Guaranteed lock-free on modern platforms |

**Key insight:** JUCE provides battle-tested solutions for audio primitives. Hand-rolling disk streaming or resampling will introduce subtle bugs that only appear under load during live performance.

## Common Pitfalls

### Pitfall 1: Blocking Audio Thread

**What goes wrong:** Audio glitches, pops, dropouts during playback
**Why it happens:** Memory allocation, locks, or file I/O on audio thread causes missed deadlines
**How to avoid:**
- Pre-allocate all buffers in prepareToPlay()
- Use atomics for UI/audio communication
- Use TimeSliceThread for all disk access
**Warning signs:** Glitches appear when UI is busy, or when loading new track while playing

### Pitfall 2: Race Condition During File Load

**What goes wrong:** Crash or glitch when loading new file while playing
**Why it happens:** Old file source deleted while audio thread still using it
**How to avoid:**
- Use ReferenceCountedObject pattern to ensure old source persists until audio thread is done
- Or stop playback before swapping sources
**Warning signs:** Crash when rapidly loading files, occasional glitch at track load

### Pitfall 3: Variable Buffer Sizes

**What goes wrong:** Array bounds errors, intermittent crashes
**Why it happens:** Assuming buffer size matches prepareToPlay() estimate
**How to avoid:**
- Always check actual buffer size in getNextAudioBlock()
- Handle zero-sample buffers gracefully
**Warning signs:** Crashes that only happen with certain audio interfaces or buffer settings

### Pitfall 4: Forgetting FLAC Module Flag

**What goes wrong:** FLAC files fail to load despite being in supported formats list
**Why it happens:** JUCE_USE_FLAC not defined in build configuration
**How to avoid:**
- Explicitly set JUCE_USE_FLAC=1 in CMakeLists.txt or Projucer
- Test FLAC loading early in development
**Warning signs:** WAV/AIFF work but FLAC silently fails

### Pitfall 5: TimeSliceThread Not Started

**What goes wrong:** No audio plays, or audio glitches badly
**Why it happens:** BufferingAudioReader/AudioTransportSource created but background thread never started
**How to avoid:**
- Call startThread() on TimeSliceThread before creating audio sources
- Verify thread is running in debug builds
**Warning signs:** First track never plays, "works" if you wait long enough

### Pitfall 6: Sample Rate Mismatch

**What goes wrong:** Audio plays at wrong pitch/speed
**Why it happens:** File sample rate != output device sample rate, not compensated
**How to avoid:**
- Pass correct source sample rate to AudioTransportSource::setSource()
- ResamplingAudioSource handles the actual resampling
**Warning signs:** 44.1kHz files sound wrong on 48kHz device

## Code Examples

Verified patterns from official sources:

### Complete Deck Audio Source

```cpp
// Combines all patterns: disk streaming, pitch control, lock-free state

class DeckAudioSource : public juce::AudioSource
{
public:
    DeckAudioSource()
    {
        formatManager.registerBasicFormats();
        readAheadThread.startThread(juce::Thread::Priority::high);
    }

    ~DeckAudioSource() override
    {
        transportSource.setSource(nullptr);
        readAheadThread.stopThread(500);
    }

    // Call from any thread - lock-free
    void setPlaybackRate(double rate)
    {
        playbackRate.store(rate, std::memory_order_relaxed);
    }

    double getPlaybackRate() const
    {
        return playbackRate.load(std::memory_order_relaxed);
    }

    // Call from message thread only
    bool loadFile(const juce::File& file)
    {
        auto* reader = formatManager.createReaderFor(file);
        if (reader == nullptr)
            return false;

        transportSource.stop();
        transportSource.setSource(nullptr);

        readerSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);

        resamplingSource = std::make_unique<juce::ResamplingAudioSource>(
            readerSource.get(), false, 2);

        transportSource.setSource(
            resamplingSource.get(),
            32768,                          // 32K sample read-ahead buffer
            &readAheadThread,
            reader->sampleRate,
            2
        );

        fileSampleRate = reader->sampleRate;
        fileLengthInSamples = reader->lengthInSamples;

        return true;
    }

    // Transport controls - call from message thread
    void play()  { transportSource.start(); }
    void pause() { transportSource.stop(); }
    void stop()  { transportSource.stop(); transportSource.setPosition(0.0); }
    void setPosition(double seconds) { transportSource.setPosition(seconds); }

    double getPosition() const { return transportSource.getCurrentPosition(); }
    double getLength() const { return transportSource.getLengthInSeconds(); }
    bool isPlaying() const { return transportSource.isPlaying(); }

    // AudioSource interface
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override
    {
        transportSource.prepareToPlay(samplesPerBlockExpected, sampleRate);
        outputSampleRate = sampleRate;
    }

    void releaseResources() override
    {
        transportSource.releaseResources();
    }

    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override
    {
        // Apply current playback rate (lock-free read)
        double rate = playbackRate.load(std::memory_order_relaxed);
        if (resamplingSource != nullptr)
            resamplingSource->setResamplingRatio(rate);

        transportSource.getNextAudioBlock(bufferToFill);
    }

private:
    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread readAheadThread { "deck-read-ahead" };
    juce::AudioTransportSource transportSource;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    std::unique_ptr<juce::ResamplingAudioSource> resamplingSource;

    std::atomic<double> playbackRate { 1.0 };
    double fileSampleRate = 44100.0;
    juce::int64 fileLengthInSamples = 0;
    double outputSampleRate = 44100.0;
};
```

### File Drag and Drop Handler

```cpp
// Source: JUCE FileDragAndDropTarget documentation

class DeckComponent : public juce::Component,
                      public juce::FileDragAndDropTarget
{
public:
    bool isInterestedInFileDrag(const juce::StringArray& files) override
    {
        for (const auto& path : files)
        {
            juce::File file(path);
            juce::String ext = file.getFileExtension().toLowerCase();
            if (ext == ".wav" || ext == ".aiff" || ext == ".aif" || ext == ".flac")
                return true;
        }
        return false;
    }

    void fileDragEnter(const juce::StringArray& files, int x, int y) override
    {
        isDraggingOver = true;
        repaint();
    }

    void fileDragExit(const juce::StringArray& files) override
    {
        isDraggingOver = false;
        repaint();
    }

    void filesDropped(const juce::StringArray& files, int x, int y) override
    {
        isDraggingOver = false;
        repaint();

        if (!files.isEmpty())
        {
            juce::File file(files[0]);
            loadTrack(file);
        }
    }

private:
    bool isDraggingOver = false;
};
```

### Audio Device Selection

```cpp
// Source: JUCE AudioDeviceManager tutorial

class AudioSettingsComponent : public juce::Component
{
public:
    AudioSettingsComponent(juce::AudioDeviceManager& deviceManager)
        : deviceSelector(deviceManager,
                         0, 0,      // min/max input channels
                         0, 2,      // min/max output channels (stereo)
                         false,     // show MIDI inputs
                         false,     // show MIDI outputs
                         false,     // treat channels as stereo pairs
                         false)     // hide advanced options
    {
        addAndMakeVisible(deviceSelector);
    }

    void resized() override
    {
        deviceSelector.setBounds(getLocalBounds());
    }

private:
    juce::AudioDeviceSelectorComponent deviceSelector;
};
```

### Pitch Fader with BPM Display

```cpp
// Implements: +/- 50% range, shift for fine control, BPM display

class PitchFader : public juce::Component,
                   public juce::Slider::Listener
{
public:
    PitchFader()
    {
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setRange(-50.0, 50.0, 0.1);  // Percentage
        slider.setValue(0.0);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        slider.addListener(this);
        addAndMakeVisible(slider);

        resetButton.setButtonText("0");
        resetButton.onClick = [this]() { slider.setValue(0.0); };
        addAndMakeVisible(resetButton);

        addAndMakeVisible(bpmLabel);
    }

    void setBaseBPM(double bpm)
    {
        baseBPM = bpm;
        updateBPMDisplay();
    }

    void sliderValueChanged(juce::Slider* s) override
    {
        if (s == &slider)
        {
            double percentage = slider.getValue();
            double ratio = 1.0 + (percentage / 100.0);

            if (onRatioChanged)
                onRatioChanged(ratio);

            updateBPMDisplay();
        }
    }

    // Shift key = fine control (0.01% steps instead of 0.1%)
    void modifierKeysChanged(const juce::ModifierKeys& mods) override
    {
        slider.setRange(-50.0, 50.0, mods.isShiftDown() ? 0.01 : 0.1);
    }

    std::function<void(double)> onRatioChanged;

private:
    void updateBPMDisplay()
    {
        double percentage = slider.getValue();
        double currentBPM = baseBPM * (1.0 + percentage / 100.0);

        juce::String sign = percentage >= 0 ? "+" : "";
        bpmLabel.setText(
            juce::String(currentBPM, 1) + " BPM (" + sign +
            juce::String(percentage, 1) + "%)",
            juce::dontSendNotification
        );
    }

    juce::Slider slider;
    juce::TextButton resetButton;
    juce::Label bpmLabel;
    double baseBPM = 120.0;
};
```

### Modal Error Dialog

```cpp
// Source: JUCE AlertWindow documentation

void showLossyFormatError(const juce::File& file)
{
    juce::String ext = file.getFileExtension().toLowerCase();

    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon,
        "Unsupported Format",
        "This application only supports lossless audio formats.\n\n"
        "The file \"" + file.getFileName() + "\" appears to be a " +
        ext.toUpperCase().substring(1) + " file, which uses lossy compression.\n\n"
        "Supported formats: WAV, AIFF, FLAC\n\n"
        "To use this track, please convert it to a lossless format.",
        "OK"
    );
}

void showGenericFormatError(const juce::File& file)
{
    juce::AlertWindow::showMessageBoxAsync(
        juce::AlertWindow::WarningIcon,
        "Cannot Load File",
        "Unable to load \"" + file.getFileName() + "\".\n\n"
        "The file may be corrupted or in an unsupported format.\n\n"
        "Supported formats: WAV, AIFF, FLAC",
        "OK"
    );
}
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| Projucer for builds | CMake-based builds | JUCE 6.0+ | Better IDE integration, CI/CD compatibility |
| Modal loops for dialogs | Async dialogs (launchAsync) | Ongoing | Avoids blocking UI thread, better plugin compatibility |
| Timer for UI updates | VBlankAttachment | JUCE 7.0.6+ | Smoother UI, less CPU overhead |
| registerBasicFormats() only | Explicit JUCE_USE_FLAC | Always | Must explicitly enable FLAC in build config |

**Deprecated/outdated:**
- `runModalLoop()`: Still works but causes issues in plugins; use async alternatives
- Projucer-only builds: CMake is now the recommended approach for new projects

## Open Questions

Things that couldn't be fully resolved:

1. **Exact buffer size for disk streaming**
   - What we know: 32768 samples is common, higher = more latency but safer
   - What's unclear: Optimal size for DJ use with pitch control
   - Recommendation: Start with 32768, make configurable if needed

2. **Memory-mapped vs buffered reading for FLAC**
   - What we know: MemoryMappedAudioFormatReader doesn't support FLAC
   - What's unclear: Performance difference in practice for DJ-length tracks
   - Recommendation: Use BufferingAudioReader for all formats for consistency

3. **ResamplingAudioSource quality at extreme ratios**
   - What we know: +/- 50% is extreme range, quality degrades at extremes
   - What's unclear: Whether JUCE's built-in resampler is sufficient for DJ quality
   - Recommendation: Start with built-in, evaluate during testing

## Sources

### Primary (HIGH confidence)
- [JUCE Official Documentation](https://docs.juce.com/master/) - AudioSource, AudioTransportSource, ResamplingAudioSource, AudioFormatManager
- [JUCE GitHub](https://github.com/juce-framework/JUCE) - Version 8.0.12 release, source code
- [JUCE Tutorial: Build an audio player](https://juce.com/tutorials/tutorial_playing_sound_files/) - AudioSource chain pattern
- [JUCE Tutorial: Looping audio (advanced)](https://docs.juce.com/master/tutorial_looping_audio_sample_buffer_advanced.html) - Thread-safe loading pattern

### Secondary (MEDIUM confidence)
- [timur.audio: Using locks in real-time audio](https://timur.audio/using-locks-in-real-time-audio-processing-safely) - Lock-free patterns, verified against JUCE forum
- [Melatonin JUCE Tips](https://melatonin.dev/blog/big-list-of-juce-tips-and-tricks/) - Practical patterns from experienced developer
- [JUCE Forum](https://forum.juce.com/) - Community patterns for BufferingAudioReader, AbstractFifo, disk streaming

### Tertiary (LOW confidence)
- WebSearch results for "JUCE pitch shifting resampling" - confirmed ResamplingAudioSource is standard approach
- WebSearch results for "JUCE disk streaming sampler" - confirmed BufferingAudioReader/AudioTransportSource patterns

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - JUCE is definitively the right choice, official docs comprehensive
- Architecture: HIGH - AudioSource chain pattern is well-documented official approach
- Pitfalls: HIGH - Extensively documented in JUCE forum and tutorials
- Code examples: HIGH - Derived from official tutorials and documentation

**Research date:** 2026-01-22
**Valid until:** 2026-03-22 (JUCE is stable, patterns unlikely to change)
