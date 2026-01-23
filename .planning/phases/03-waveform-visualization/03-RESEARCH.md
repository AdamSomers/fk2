# Phase 3: Waveform Visualization - Research

**Researched:** 2026-01-22
**Domain:** JUCE audio visualization (waveforms, level meters, time display)
**Confidence:** HIGH

## Summary

This phase implements visual feedback for DJ mixing: waveform displays with dual-view (overview + scrolling detail), playhead tracking, time/BPM display, and level meters with peak hold. The implementation uses JUCE's established audio visualization classes and lock-free atomic patterns for audio-to-UI communication.

JUCE provides `AudioThumbnail` for efficient waveform rendering with low-resolution caching, and `AudioBuffer::getMagnitude()`/`getRMSLevel()` for level calculation. The architecture follows a producer-consumer pattern: the audio thread writes atomic values, the UI thread reads via Timer callbacks at 30-60 Hz. The existing 100ms timer in DeckComponent provides a foundation but should be increased to 30-50ms for smooth visual updates.

**Primary recommendation:** Use JUCE's AudioThumbnail for waveform display, custom atomic-based level metering integrated into AudioEngine, and Timer-based UI updates at 30ms intervals for smooth visual feedback.

## Standard Stack

The established libraries/tools for this domain:

### Core
| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| JUCE AudioThumbnail | 8.x | Waveform rendering | Built-in, handles caching, async loading, efficient drawing |
| JUCE AudioThumbnailCache | 8.x | Waveform data caching | Prevents redundant recomputation on file reload |
| std::atomic<float> | C++17 | Lock-free audio-UI communication | Industry standard for real-time audio thread safety |
| juce::Timer | 8.x | UI update scheduling | Built-in, integrates with message thread |

### Supporting
| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| juce::Image | 8.x | Caching static waveform renders | When waveform doesn't change but needs to repaint |
| juce::Path | 8.x | Custom waveform drawing | If AudioThumbnail doesn't meet requirements |
| juce::Graphics | 8.x | 2D rendering | All meter and overlay drawing |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| AudioThumbnail | Custom waveform cache | More control, but must handle async loading, caching, and memory management |
| ff_meters library | Custom meter implementation | Library adds dependency; custom gives precise control over visuals |
| OpenGL rendering | Software rendering | GPU acceleration adds complexity; software is sufficient for 2-deck DJ app |

**Installation:**
No additional dependencies required - all components are in JUCE core modules (juce_audio_utils, juce_gui_basics).

## Architecture Patterns

### Recommended Project Structure
```
src/
├── audio/
│   ├── AudioEngine.h/cpp         # Add level metering output
│   ├── DeckAudioSource.h/cpp     # Add position notification
│   └── MeterLevels.h             # New: atomic level storage struct
├── ui/
│   ├── DeckComponent.h/cpp       # Integrate waveform + meters
│   ├── WaveformView.h/cpp        # New: dual-view waveform component
│   ├── OverviewWaveform.h/cpp    # New: full-track overview with region box
│   ├── ScrollingWaveform.h/cpp   # New: zoomed scrolling view
│   ├── LevelMeter.h/cpp          # New: stereo meter with peak hold
│   ├── TimeDisplay.h/cpp         # New: elapsed/remaining time display
│   └── BPMDisplay.h/cpp          # New: BPM with playback rate adjustment
└── ...
```

### Pattern 1: Atomic Level Producer-Consumer
**What:** Audio thread produces level values, UI thread consumes via atomics
**When to use:** All audio-to-UI communication (levels, position, state)
**Example:**
```cpp
// In MeterLevels.h - lock-free level storage
struct ChannelLevels {
    std::atomic<float> peak { 0.0f };
    std::atomic<float> rms { 0.0f };

    void update(float newPeak, float newRms) {
        // Only update if new peak is higher (prevents UI from seeing partial updates)
        float oldPeak = peak.load(std::memory_order_relaxed);
        while (newPeak > oldPeak &&
               !peak.compare_exchange_weak(oldPeak, newPeak, std::memory_order_relaxed));
        rms.store(newRms, std::memory_order_relaxed);
    }

    float consumePeak() {
        return peak.exchange(0.0f, std::memory_order_relaxed);
    }
    float getRms() const {
        return rms.load(std::memory_order_relaxed);
    }
};

struct MeterLevels {
    // Per deck: stereo (L/R)
    ChannelLevels deckA[2];  // [0]=L, [1]=R
    ChannelLevels deckB[2];
    // Master output
    ChannelLevels master[2];
    // Clip detection
    std::atomic<bool> masterClipped { false };
};
```

### Pattern 2: Dual-View Waveform Architecture
**What:** Overview (full track) + Scrolling (zoomed, fixed playhead)
**When to use:** DJ waveform displays requiring both context and detail
**Example:**
```cpp
// WaveformView owns both sub-components and coordinates them
class WaveformView : public juce::Component {
    OverviewWaveform overview;     // Shows entire track, moving playhead
    ScrollingWaveform scrolling;   // Shows zoomed section, fixed center playhead

    // Shared state
    juce::AudioThumbnail& thumbnail;
    std::atomic<double>& playPosition;  // From DeckAudioSource
    double zoomLevel = 10.0;  // Seconds visible in scrolling view

    // Layout: overview on top, scrolling below
    void resized() {
        auto area = getLocalBounds();
        overview.setBounds(area.removeFromTop(60));  // Fixed height overview
        scrolling.setBounds(area);  // Remaining space for detail
    }
};
```

### Pattern 3: Timer-Based UI Updates
**What:** Single Timer drives all visualization updates
**When to use:** Coordinating multiple visual components that read from audio thread
**Example:**
```cpp
// In DeckComponent - increase timer frequency for smooth visuals
DeckComponent::DeckComponent(...) {
    startTimer(33);  // ~30 Hz for smooth waveform scrolling
}

void DeckComponent::timerCallback() {
    // Update all visual components from atomic state
    double pos = deckAudioSource->getPosition();
    waveformView.setPlayPosition(pos);

    auto levels = audioEngine->getMeterLevels();
    levelMeter.setLevels(levels.consumePeak(), levels.getRms());

    timeDisplay.setPosition(pos, deckAudioSource->getLength());
    bpmDisplay.setBPM(baseBPM, deckAudioSource->getPlaybackRate());
}
```

### Pattern 4: AudioThumbnail with Change Listener
**What:** Register for thumbnail updates to trigger repaints when thumbnail ready
**When to use:** Any AudioThumbnail usage
**Example:**
```cpp
// Source: JUCE AudioThumbnail tutorial
class WaveformComponent : public juce::Component,
                          public juce::ChangeListener {
    juce::AudioThumbnailCache thumbnailCache { 5 };
    juce::AudioThumbnail thumbnail { 512, formatManager, thumbnailCache };

    WaveformComponent() {
        thumbnail.addChangeListener(this);
    }

    void changeListenerCallback(juce::ChangeBroadcaster*) override {
        repaint();  // Thumbnail updated, redraw waveform
    }

    void paint(juce::Graphics& g) override {
        if (thumbnail.getTotalLength() > 0.0) {
            thumbnail.drawChannel(g, getLocalBounds(),
                                   startTime, endTime, 0, 1.0f);
        }
    }
};
```

### Anti-Patterns to Avoid
- **Locking in audio thread:** Never use mutex/lock in getNextAudioBlock. Use atomics only.
- **Allocating in audio thread:** Never create/resize containers during audio processing.
- **Polling too slowly:** 100ms timer causes visible playhead stutter. Use 30-50ms.
- **Recreating AudioThumbnail per repaint:** Create once, reuse with setSource().
- **Calling repaint() from audio thread:** Never. Set atomic flags, let Timer trigger repaint.
- **Drawing entire waveform each frame:** For scrolling, redraw only changed region or use image caching.

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Waveform downsampling | Custom min/max reduction | AudioThumbnail | Handles async loading, caching, efficient memory use |
| Time formatting | String formatting code | juce::RelativeTime or simple division | Edge cases (negative, overflow) |
| Peak detection | Buffer iteration | AudioBuffer::getMagnitude() | Optimized, handles edge cases |
| RMS calculation | Manual sum-of-squares | AudioBuffer::getRMSLevel() | Optimized, numerically stable |
| Decibel conversion | 20*log10(x) inline | juce::Decibels::gainToDecibels() | Handles 0/negative, consistent -inf |
| Color interpolation | Linear RGB lerp | juce::Colour::interpolatedWith() | Perceptually correct |

**Key insight:** JUCE provides optimized, tested implementations for common audio visualization tasks. Rolling custom solutions adds bugs and maintenance burden without benefit.

## Common Pitfalls

### Pitfall 1: Waveform Flickering from Excessive Repaints
**What goes wrong:** Waveform flickers or shows visual artifacts during playback
**Why it happens:** Calling repaint() on every timer tick redraws entire waveform unnecessarily
**How to avoid:**
- Use setBufferedToImage(true) for static overview waveform
- For scrolling view, only repaint if position changed significantly (>1 pixel worth)
- Use repaint(dirtyRect) for partial updates when possible
**Warning signs:** High CPU during playback, visible tearing or flicker

### Pitfall 2: Stale Peak Values from Race Conditions
**What goes wrong:** Peak meter shows stale or incorrect values
**Why it happens:** Simple atomic read/write can miss peaks between UI updates
**How to avoid:**
- Use compare-and-swap to only write higher peaks
- Use exchange() to consume peak (reset after reading)
- Audio thread only updates upward; UI thread resets
**Warning signs:** Peaks don't respond to loud transients, meters show delayed response

### Pitfall 3: Playhead Jitter from Low Timer Frequency
**What goes wrong:** Playhead moves in visible jumps rather than smoothly
**Why it happens:** 100ms timer = 10 updates/second, visible as 10 discrete positions/second
**How to avoid:** Use 30-50ms timer (20-33 Hz) for smooth visual motion
**Warning signs:** Playhead appears to "step" rather than glide

### Pitfall 4: Memory Allocation in Audio Thread
**What goes wrong:** Audio dropouts, clicks, glitches during level metering
**Why it happens:** getMagnitude()/getRMSLevel() is safe, but storing results in non-preallocated structures is not
**How to avoid:**
- Preallocate all atomic storage in prepareToPlay()
- Never resize containers in getNextAudioBlock()
- Use fixed-size arrays, not vectors
**Warning signs:** Glitches that correlate with UI updates or meter activity

### Pitfall 5: Incorrect Time Display During Rate Change
**What goes wrong:** Remaining time shows wrong value when playback rate != 1.0
**Why it happens:** Displaying file duration / position without accounting for playback rate
**How to avoid:**
- Elapsed time: use actual sample position (rate-independent)
- Remaining time: (totalSamples - currentSample) / (sampleRate * playbackRate)
**Warning signs:** Remaining time doesn't count down at visual playback speed

### Pitfall 6: Zoom Level Losing Track Position
**What goes wrong:** Waveform jumps to wrong position when zoom changes
**Why it happens:** Storing visible time range instead of center position
**How to avoid:** Store playhead-centered time, compute visible range from zoom level
**Warning signs:** Zoom out/in causes playhead to move to different position

## Code Examples

Verified patterns from official sources and established practices:

### Drawing Waveform with Playhead
```cpp
// Source: JUCE AudioThumbnail documentation pattern
void ScrollingWaveform::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds();

    // Calculate visible time range (centered on playhead)
    double visibleSeconds = zoomLevel;  // e.g., 10 seconds visible
    double halfVisible = visibleSeconds / 2.0;
    double startTime = currentPosition - halfVisible;
    double endTime = currentPosition + halfVisible;

    // Draw waveform
    g.setColour(waveformColour);  // e.g., Deck A = cyan, Deck B = orange
    thumbnail.drawChannel(g, bounds, startTime, endTime, 0, 1.0f);

    // Draw fixed center playhead
    int playheadX = bounds.getCentreX();
    g.setColour(juce::Colours::white);
    g.drawVerticalLine(playheadX, bounds.getY(), bounds.getBottom());
}
```

### Level Calculation in Audio Thread
```cpp
// Source: JUCE AudioBuffer documentation + atomic pattern
void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) {
    // ... existing mixing code ...

    // Calculate levels (AFTER mixing, from output buffer)
    auto* output = bufferToFill.buffer;
    const int numSamples = bufferToFill.numSamples;

    for (int ch = 0; ch < juce::jmin(2, output->getNumChannels()); ++ch) {
        float peak = output->getMagnitude(ch, bufferToFill.startSample, numSamples);
        float rms = output->getRMSLevel(ch, bufferToFill.startSample, numSamples);

        meterLevels.master[ch].update(peak, rms);

        // Clip detection (>= 1.0 = clipping)
        if (peak >= 1.0f) {
            meterLevels.masterClipped.store(true, std::memory_order_relaxed);
        }
    }

    // Per-deck levels (from pre-mixed buffers)
    for (int ch = 0; ch < 2; ++ch) {
        float peakA = bufferA.getMagnitude(ch, 0, numSamples);
        float rmsA = bufferA.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckA[ch].update(peakA, rmsA);

        float peakB = bufferB.getMagnitude(ch, 0, numSamples);
        float rmsB = bufferB.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckB[ch].update(peakB, rmsB);
    }
}
```

### Peak Hold Meter Rendering
```cpp
// Source: audiodev.blog levels-plugin pattern
void LevelMeter::timerCallback() {
    float newPeak = source.consumePeak();
    float newRms = source.getRms();

    // Update current level (fast attack, slower decay)
    if (newPeak > currentLevel) {
        currentLevel = newPeak;  // Instant attack
    } else {
        currentLevel *= decayFactor;  // e.g., 0.95 for smooth decay
    }

    // Peak hold logic
    if (newPeak > peakHoldValue) {
        peakHoldValue = newPeak;
        peakHoldCounter = peakHoldFrames;  // e.g., 60-90 frames = 2-3 seconds at 30Hz
    } else if (peakHoldCounter > 0) {
        peakHoldCounter--;
    } else {
        peakHoldValue *= peakDecayFactor;  // Slower decay, e.g., 0.98
    }

    repaint();
}

void LevelMeter::paint(juce::Graphics& g) {
    auto bounds = getLocalBounds().toFloat();

    // Convert to dB for display (-60dB to 0dB range)
    float levelDb = juce::Decibels::gainToDecibels(currentLevel, -60.0f);
    float peakDb = juce::Decibels::gainToDecibels(peakHoldValue, -60.0f);

    // Normalize to 0-1 range for drawing
    float levelNorm = juce::jmap(levelDb, -60.0f, 0.0f, 0.0f, 1.0f);
    float peakNorm = juce::jmap(peakDb, -60. 0.0f, 0.0f, 1.0f);

    // Draw meter bar (solid, not segmented per user preference)
    float barHeight = bounds.getHeight() * levelNorm;
    juce::Rectangle<float> barRect(bounds.getX(), bounds.getBottom() - barHeight,
                                    bounds.getWidth(), barHeight);

    // Gradient: green -> yellow -> red
    g.setGradientFill(juce::ColourGradient(
        juce::Colours::green, bounds.getX(), bounds.getBottom(),
        juce::Colours::red, bounds.getX(), bounds.getY(), false));
    g.fillRect(barRect);

    // Draw peak hold indicator
    float peakY = bounds.getBottom() - (bounds.getHeight() * peakNorm);
    g.setColour(juce::Colours::white);
    g.drawHorizontalLine(peakY, bounds.getX(), bounds.getRight());
}
```

### Time Display Formatting
```cpp
// Source: Standard time formatting pattern
juce::String TimeDisplay::formatTime(double seconds, bool showMillis) {
    int totalMs = static_cast<int>(seconds * 1000.0);
    int mins = totalMs / 60000;
    int secs = (totalMs % 60000) / 1000;
    int ms = totalMs % 1000;

    if (showMillis) {
        // MM:SS.mmm format per user preference
        return juce::String::formatted("%02d:%02d.%03d", mins, secs, ms);
    }
    return juce::String::formatted("%02d:%02d", mins, secs);
}
```

### BPM with Rate Adjustment
```cpp
// Adjusted BPM = Base BPM * Playback Rate
void BPMDisplay::update(double baseBPM, double playbackRate) {
    double adjustedBPM = baseBPM * playbackRate;
    // Format with one decimal place per user preference
    setText(juce::String(adjustedBPM, 1), juce::dontSendNotification);
}
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| QGLWidget for waveforms | QOpenGLWindow/Metal/Direct2D | Qt 5.4+/JUCE 8 | Better performance, future-proof |
| Blocking file read for waveform | Async AudioThumbnail | Always in JUCE | No UI freeze on file load |
| Mutex for audio-UI sync | Lock-free atomics | Modern practice | No audio thread blocking |
| Fixed-rate timers | VSync-aligned updates | JUCE 8+ | Smoother animation |

**Deprecated/outdated:**
- QGLWidget: Deprecated in Qt, use QOpenGLWindow
- Blocking waveform generation: Always use async AudioThumbnail
- Simple atomic stores for peaks: Use compare-and-swap to avoid missed peaks

## Open Questions

Things that couldn't be fully resolved:

1. **Optimal zoom range limits**
   - What we know: Mixxx uses 1-128x zoom, typical DJ software 2-30 seconds visible
   - What's unclear: Exact limits for this application's use case
   - Recommendation: Start with 2-30 seconds range, make configurable if needed

2. **GPU acceleration necessity**
   - What we know: JUCE 8 has improved software rendering; OpenGL adds complexity
   - What's unclear: Whether software rendering is sufficient for dual waveforms + meters
   - Recommendation: Start with software rendering, profile, add OpenGL only if needed

3. **Waveform color choices**
   - What we know: User specified single color per deck
   - What's unclear: Exact color values
   - Recommendation: Cyan (#00BFFF) for Deck A, Orange (#FF8C00) for Deck B - contrasting, DJ-standard

## Sources

### Primary (HIGH confidence)
- [JUCE AudioThumbnail Documentation](https://docs.juce.com/master/classAudioThumbnail.html) - API reference, drawing methods
- [JUCE AudioBuffer Documentation](https://docs.juce.com/master/classAudioBuffer.html) - getMagnitude, getRMSLevel methods
- [JUCE Audio Thumbnail Tutorial](https://juce.com/tutorials/tutorial_audio_thumbnail/) - Usage patterns, change listener setup

### Secondary (MEDIUM confidence)
- [audiodev.blog Level Meter Plugin](https://audiodev.blog/levels-plugin/) - Peak hold algorithm, atomic patterns
- [ff_meters GitHub](https://github.com/ffAudio/ff_meters) - JUCE level meter implementation patterns
- [sound_meter GitHub](https://github.com/SoundDevelopment/sound_meter) - Stereo meter channel handling
- [Mixxx Waveform Improvements](https://mixxx.org/news/2024-02-23-improved-waveforms/) - GLSL optimization, layer organization

### Tertiary (LOW confidence)
- [JUCE Forum: Efficient Painting](https://forum.juce.com/t/efficient-painting/57952) - setBufferedToImage discussion
- [JUCE Forum: Lock-free queues](https://forum.juce.com/t/lock-free-queues-and-visualization-of-data/20659) - Audio-UI communication patterns

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - JUCE built-in components well documented
- Architecture: HIGH - Atomic patterns well established in audio industry
- Pitfalls: HIGH - Common issues well documented in forums and tutorials
- Code examples: MEDIUM - Synthesized from multiple sources, not directly tested

**Research date:** 2026-01-22
**Valid until:** ~60 days (JUCE is stable, patterns are established)
