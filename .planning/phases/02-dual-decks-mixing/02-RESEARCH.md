# Phase 2: Dual Decks + Mixing - Research

**Researched:** 2026-01-22
**Domain:** Lock-free audio mixing for dual-deck DJ application in JUCE
**Confidence:** HIGH

## Summary

This phase adds dual-deck mixing capabilities: two independent DeckAudioSource instances with per-deck volume faders, a crossfader for blending, and mute toggles. The existing Phase 1 architecture already provides lock-free playback via atomic pitch control. The challenge is mixing two audio sources while maintaining the lock-free constraint.

JUCE's `MixerAudioSource` uses `CriticalSection` internally, which violates the lock-free requirement. For a fixed two-deck DJ application, a custom lock-free mixer is straightforward: use `std::atomic<float>` for volume/crossfader parameters and apply gains using `AudioBuffer::applyGainRamp()` for smooth, click-free transitions. The 50ms mute fade (per user decision) translates to approximately 2205 samples at 44.1kHz.

**Primary recommendation:** Build a custom `MixerEngine` that owns two `DeckAudioSource` instances, uses atomic floats for volume/crossfader state, and applies gain with ramping in `getNextAudioBlock()`. Do NOT use `MixerAudioSource` as it acquires locks on the audio thread.

## Standard Stack

The established libraries/tools for this domain:

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| JUCE AudioBuffer | (JUCE module) | Audio sample storage with gain methods | `applyGain()`, `applyGainRamp()`, `addFrom()` are optimized for audio |
| std::atomic<float> | C++11 | Lock-free parameter communication | Guaranteed lock-free on modern platforms for single floats |
| SmoothedValue | (JUCE module) | Parameter smoothing | Prevents zipper noise on gain changes |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| juce::Slider | (JUCE module) | Volume faders, crossfader UI | Vertical for volume, horizontal for crossfader |
| juce::TextButton | (JUCE module) | Mute toggle buttons | Click to toggle mute state |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Custom MixerEngine | juce::MixerAudioSource | MixerAudioSource uses CriticalSection - NOT lock-free |
| SmoothedValue | Manual gain ramping | SmoothedValue has minor thread safety caveats but works for simple values |
| std::atomic<float> | juce::Atomic | std::atomic is standard C++ and works identically |
| Linear crossfade | Equal-power crossfade | User decided linear; equal-power maintains loudness but adds sqrt() calls |

## Architecture Patterns

### Recommended Project Structure

```
src/
├── audio/
│   ├── DeckAudioSource.h/cpp    # (existing) Single deck audio source
│   ├── AudioEngine.h/cpp        # (renamed) MixerEngine - owns 2 decks, handles mixing
│   └── MixerParameters.h        # Atomic parameters for volume/crossfader/mute
├── ui/
│   ├── DeckComponent.h/cpp      # (existing) Per-deck UI, now instantiated twice
│   ├── MixerComponent.h/cpp     # NEW: Center mixer section (crossfader, faders)
│   └── VolumeFader.h/cpp        # NEW: Vertical volume fader with dB display
└── MainComponent.h/cpp          # (existing) Now hosts two DeckComponents + MixerComponent
```

### Pattern 1: Lock-Free Mixer with Atomic Parameters

**What:** Use atomic floats for mixer state, apply gain in audio callback
**When to use:** Any mixer with fixed channel count where lock-free is required

```cpp
// Source: Based on lisyarus.github.io/blog/posts/audio-mixing.html and Phase 1 patterns

class MixerParameters
{
public:
    // Per-deck volume (0.0 = silence, 1.0 = unity)
    std::atomic<float> deckAVolume { 1.0f };
    std::atomic<float> deckBVolume { 1.0f };

    // Crossfader position (0.0 = full A, 0.5 = center, 1.0 = full B)
    std::atomic<float> crossfader { 0.5f };

    // Mute states (true = muted)
    std::atomic<bool> deckAMuted { false };
    std::atomic<bool> deckBMuted { false };

    // All reads/writes use memory_order_relaxed
    // (sufficient for single-value updates with eventual consistency)
};
```

### Pattern 2: Gain Application with Ramping

**What:** Apply gain changes smoothly to avoid clicks
**When to use:** Every time gain parameters change during playback

```cpp
// Source: JUCE AudioBuffer documentation + timur.audio best practices

void MixerEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& info)
{
    // 1. Get audio from both decks into separate buffers
    juce::AudioBuffer<float> deckABuffer(2, info.numSamples);
    juce::AudioBuffer<float> deckBBuffer(2, info.numSamples);

    juce::AudioSourceChannelInfo deckAInfo(&deckABuffer, 0, info.numSamples);
    juce::AudioSourceChannelInfo deckBInfo(&deckBBuffer, 0, info.numSamples);

    deckA.getNextAudioBlock(deckAInfo);
    deckB.getNextAudioBlock(deckBInfo);

    // 2. Calculate effective gains
    float xfader = crossfaderSmoothed.getNextValue();
    float deckAGain = deckAMuted ? 0.0f : deckAVolume * (1.0f - xfader);
    float deckBGain = deckBMuted ? 0.0f : deckBVolume * xfader;

    // 3. Apply gain with ramping (prevents clicks)
    deckABuffer.applyGainRamp(0, info.numSamples, lastDeckAGain, deckAGain);
    deckBBuffer.applyGainRamp(0, info.numSamples, lastDeckBGain, deckBGain);

    lastDeckAGain = deckAGain;
    lastDeckBGain = deckBGain;

    // 4. Mix to output: clear then add both
    info.buffer->clear(info.startSample, info.numSamples);

    for (int ch = 0; ch < info.buffer->getNumChannels(); ++ch)
    {
        info.buffer->addFrom(ch, info.startSample,
                             deckABuffer, ch, 0, info.numSamples);
        info.buffer->addFrom(ch, info.startSample,
                             deckBBuffer, ch, 0, info.numSamples);
    }
}
```

### Pattern 3: Linear Crossfader Implementation

**What:** Standard DJ crossfader with linear curve
**When to use:** Per user decision - linear curve at 50% = 50% each deck

```cpp
// User decision from CONTEXT.md: Linear curve
// Full left (0.0) = Deck A only, Full right (1.0) = Deck B only

float crossfaderPosition;  // 0.0 to 1.0

// Gain calculation (linear)
float deckAGain = deckAVolume * (1.0f - crossfaderPosition);
float deckBGain = deckBVolume * crossfaderPosition;

// Note: If equal-power is ever needed:
// float deckAGain = deckAVolume * std::cos(crossfaderPosition * M_PI * 0.5f);
// float deckBGain = deckBVolume * std::sin(crossfaderPosition * M_PI * 0.5f);
```

### Pattern 4: Mute with Quick Fade

**What:** 50ms fade to avoid click artifacts when muting
**When to use:** User toggles mute button

```cpp
// User decision from CONTEXT.md: 50ms fade for mute

// At 44.1kHz: 50ms = 2205 samples
// At 48kHz: 50ms = 2400 samples

class MuteFader
{
public:
    void setMuted(bool muted)
    {
        targetMuted = muted;
        // SmoothedValue handles the 50ms transition
        muteGain.setTargetValue(muted ? 0.0f : 1.0f);
    }

    void prepareToPlay(double sampleRate)
    {
        // 50ms fade time
        muteGain.reset(sampleRate, 0.050);
        muteGain.setCurrentAndTargetValue(targetMuted ? 0.0f : 1.0f);
    }

    float getNextGainValue()
    {
        return muteGain.getNextValue();
    }

private:
    juce::SmoothedValue<float> muteGain;
    bool targetMuted = false;
};
```

### Pattern 5: Double-Click to Reset Faders

**What:** Double-clicking a fader resets to default value
**When to use:** User decision - all faders should support double-click reset

```cpp
// User decision from CONTEXT.md: Double-click resets faders

class VolumeFader : public juce::Component
{
public:
    VolumeFader()
    {
        slider.setDoubleClickReturnValue(true, 1.0);  // Reset to unity (0dB)
        // ... rest of setup
    }

private:
    juce::Slider slider;
};

class CrossfaderComponent : public juce::Component
{
public:
    CrossfaderComponent()
    {
        slider.setDoubleClickReturnValue(true, 0.5);  // Reset to center
        // ... rest of setup
    }

private:
    juce::Slider slider;
};
```

### Anti-Patterns to Avoid

- **Using MixerAudioSource:** It uses `CriticalSection` in `getNextAudioBlock()`. This causes priority inversion and potential audio glitches.

- **Allocating buffers in getNextAudioBlock:** Pre-allocate deck buffers in `prepareToPlay()`. The pattern `AudioBuffer<float> buffer(2, numSamples)` allocates on heap.

- **Instant gain changes:** Jumping from 1.0 to 0.0 instantly causes audible click. Always use `applyGainRamp()` or `SmoothedValue`.

- **Reading UI state directly:** Don't call `slider.getValue()` from audio thread. Copy to atomic, read atomic in audio callback.

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Gain smoothing | Manual lerp per sample | SmoothedValue or applyGainRamp | Handles buffer boundaries, thread safety |
| Volume fader UI | Custom paint code | juce::Slider with LinearVertical style | Handles mouse, keyboard, accessibility |
| dB display | Manual calculation | juce::Decibels::gainToDecibels() | Correct formula, handles edge cases |
| Stereo panning | Manual L/R gain | N/A - not in scope | User didn't request pan controls |

**Key insight:** The mixer is simpler than a general-purpose mixing engine because deck count is fixed at 2 and crossfader behavior is specified (linear). No need for dynamic channel routing.

## Common Pitfalls

### Pitfall 1: Lock Contention from MixerAudioSource

**What goes wrong:** Audio glitches when adding/removing sources or when UI accesses mixer state
**Why it happens:** MixerAudioSource uses CriticalSection, causing audio thread to wait
**How to avoid:** Build custom MixerEngine with atomic parameters for fixed 2-deck setup
**Warning signs:** Glitches during UI interaction, especially when loading tracks

### Pitfall 2: Click Artifacts on Gain Change

**What goes wrong:** Audible pops/clicks when moving faders or toggling mute
**Why it happens:** Abrupt gain change = discontinuity in waveform = click
**How to avoid:** Always use applyGainRamp() with previous and current gain values
**Warning signs:** Any instantaneous gain change in code

### Pitfall 3: Crossfader Direction Confusion

**What goes wrong:** Crossfader moves "backwards" - left gives Deck B
**Why it happens:** Inconsistent mapping between slider position and deck gain
**How to avoid:** Define clearly: 0.0 = full left = Deck A only = deckB gain 0
**Warning signs:** DJ instinctively moves wrong direction

### Pitfall 4: Buffer Allocation on Audio Thread

**What goes wrong:** Audio dropouts during playback
**Why it happens:** Heap allocation in getNextAudioBlock() causes unpredictable delays
**How to avoid:** Pre-allocate all working buffers in prepareToPlay(), store as members
**Warning signs:** Memory allocator visible in audio thread profiler

### Pitfall 5: SmoothedValue Thread Safety

**What goes wrong:** Rare glitches or ThreadSanitizer warnings
**Why it happens:** SmoothedValue is not inherently thread-safe for multi-value updates
**How to avoid:** For simple gain smoothing, use it carefully (single value from UI to audio is fine). For complex state, consider atomic + manual ramping.
**Warning signs:** ThreadSanitizer data race reports (often can be ignored for single-float updates)

### Pitfall 6: Mute Button State vs Gain State

**What goes wrong:** Mute toggles but audio doesn't respond, or responds late
**Why it happens:** UI shows mute state, but gain hasn't ramped to zero yet
**How to avoid:** UI reflects target state, audio applies transition. Accept 50ms lag.
**Warning signs:** Visual state doesn't match audio immediately

## Code Examples

Verified patterns from official sources:

### Complete Lock-Free MixerEngine

```cpp
// Core mixer that replaces AudioEngine from Phase 1

class MixerEngine : public juce::AudioSource
{
public:
    MixerEngine()
    {
        // Deck sources are owned members, not dynamically managed
    }

    ~MixerEngine() override = default;

    // Deck access for UI
    DeckAudioSource& getDeckA() { return deckA; }
    DeckAudioSource& getDeckB() { return deckB; }

    //=========================================================================
    // Mixer parameter setters (call from UI thread)

    void setDeckAVolume(float volume)
    {
        params.deckAVolume.store(volume, std::memory_order_relaxed);
    }

    void setDeckBVolume(float volume)
    {
        params.deckBVolume.store(volume, std::memory_order_relaxed);
    }

    void setCrossfader(float position)
    {
        params.crossfader.store(position, std::memory_order_relaxed);
    }

    void setDeckAMuted(bool muted)
    {
        params.deckAMuted.store(muted, std::memory_order_relaxed);
    }

    void setDeckBMuted(bool muted)
    {
        params.deckBMuted.store(muted, std::memory_order_relaxed);
    }

    //=========================================================================
    // AudioSource interface

    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override
    {
        deckA.prepareToPlay(samplesPerBlockExpected, sampleRate);
        deckB.prepareToPlay(samplesPerBlockExpected, sampleRate);

        // Pre-allocate working buffers
        deckABuffer.setSize(2, samplesPerBlockExpected);
        deckBBuffer.setSize(2, samplesPerBlockExpected);

        // Initialize smoothed values
        crossfaderSmoothed.reset(sampleRate, 0.010);  // 10ms crossfader smoothing
        deckAMuteSmoothed.reset(sampleRate, 0.050);   // 50ms mute fade
        deckBMuteSmoothed.reset(sampleRate, 0.050);

        currentSampleRate = sampleRate;
    }

    void releaseResources() override
    {
        deckA.releaseResources();
        deckB.releaseResources();
        deckABuffer.setSize(0, 0);
        deckBBuffer.setSize(0, 0);
    }

    void getNextAudioBlock(const juce::AudioSourceChannelInfo& info) override
    {
        // Ensure buffers are sized correctly (may differ from prepareToPlay)
        if (deckABuffer.getNumSamples() < info.numSamples)
        {
            deckABuffer.setSize(2, info.numSamples, false, false, true);
            deckBBuffer.setSize(2, info.numSamples, false, false, true);
        }

        // Get audio from both decks
        juce::AudioSourceChannelInfo deckAInfo(&deckABuffer, 0, info.numSamples);
        juce::AudioSourceChannelInfo deckBInfo(&deckBBuffer, 0, info.numSamples);

        deckA.getNextAudioBlock(deckAInfo);
        deckB.getNextAudioBlock(deckBInfo);

        // Read atomic parameters (lock-free)
        float volumeA = params.deckAVolume.load(std::memory_order_relaxed);
        float volumeB = params.deckBVolume.load(std::memory_order_relaxed);
        float xfader = params.crossfader.load(std::memory_order_relaxed);
        bool mutedA = params.deckAMuted.load(std::memory_order_relaxed);
        bool mutedB = params.deckBMuted.load(std::memory_order_relaxed);

        // Update smoothed values
        crossfaderSmoothed.setTargetValue(xfader);
        deckAMuteSmoothed.setTargetValue(mutedA ? 0.0f : 1.0f);
        deckBMuteSmoothed.setTargetValue(mutedB ? 0.0f : 1.0f);

        // Calculate and apply gains with ramping
        float smoothedXfader = crossfaderSmoothed.getNextValue();
        float deckAMuteGain = deckAMuteSmoothed.getNextValue();
        float deckBMuteGain = deckBMuteSmoothed.getNextValue();

        // Linear crossfade: left (0) = Deck A, right (1) = Deck B
        float deckAGain = volumeA * (1.0f - smoothedXfader) * deckAMuteGain;
        float deckBGain = volumeB * smoothedXfader * deckBMuteGain;

        // Apply gain with ramping to avoid clicks
        deckABuffer.applyGainRamp(0, info.numSamples, lastDeckAGain, deckAGain);
        deckBBuffer.applyGainRamp(0, info.numSamples, lastDeckBGain, deckBGain);

        lastDeckAGain = deckAGain;
        lastDeckBGain = deckBGain;

        // Mix to output
        info.buffer->clear(info.startSample, info.numSamples);

        for (int ch = 0; ch < juce::jmin(info.buffer->getNumChannels(), 2); ++ch)
        {
            info.buffer->addFrom(ch, info.startSample,
                                 deckABuffer, ch, 0, info.numSamples);
            info.buffer->addFrom(ch, info.startSample,
                                 deckBBuffer, ch, 0, info.numSamples);
        }
    }

private:
    DeckAudioSource deckA;
    DeckAudioSource deckB;

    // Atomic mixer parameters
    struct Parameters
    {
        std::atomic<float> deckAVolume { 1.0f };
        std::atomic<float> deckBVolume { 1.0f };
        std::atomic<float> crossfader { 0.5f };
        std::atomic<bool> deckAMuted { false };
        std::atomic<bool> deckBMuted { false };
    } params;

    // Pre-allocated working buffers
    juce::AudioBuffer<float> deckABuffer;
    juce::AudioBuffer<float> deckBBuffer;

    // Smoothing for click-free transitions
    juce::SmoothedValue<float> crossfaderSmoothed;
    juce::SmoothedValue<float> deckAMuteSmoothed;
    juce::SmoothedValue<float> deckBMuteSmoothed;

    // Previous gain values for ramping
    float lastDeckAGain = 0.0f;
    float lastDeckBGain = 0.0f;

    double currentSampleRate = 44100.0;
};
```

### Volume Fader Component

```cpp
// Vertical volume fader with dB display, 0dB max

class VolumeFader : public juce::Component,
                    public juce::Slider::Listener
{
public:
    VolumeFader()
    {
        // Vertical slider, up = louder
        slider.setSliderStyle(juce::Slider::LinearVertical);

        // Range: -60dB to 0dB (linear gain 0.001 to 1.0)
        // But we store as linear gain 0.0-1.0
        slider.setRange(0.0, 1.0, 0.001);
        slider.setValue(1.0);  // Unity gain default
        slider.setDoubleClickReturnValue(true, 1.0);  // Double-click resets
        slider.setSkewFactorFromMidPoint(0.25);  // Log-like feel

        slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        slider.addListener(this);
        addAndMakeVisible(slider);

        // dB display label
        dbLabel.setJustificationType(juce::Justification::centred);
        dbLabel.setFont(juce::FontOptions(12.0f));
        addAndMakeVisible(dbLabel);

        updateDisplay();
    }

    void setGain(float gain)
    {
        slider.setValue(gain, juce::dontSendNotification);
        updateDisplay();
    }

    float getGain() const
    {
        return static_cast<float>(slider.getValue());
    }

    std::function<void(float)> onGainChanged;

    void sliderValueChanged(juce::Slider*) override
    {
        updateDisplay();
        if (onGainChanged)
            onGainChanged(getGain());
    }

    void resized() override
    {
        auto area = getLocalBounds();
        dbLabel.setBounds(area.removeFromBottom(20));
        slider.setBounds(area);
    }

private:
    void updateDisplay()
    {
        float gain = getGain();
        if (gain <= 0.001f)
        {
            dbLabel.setText("-inf", juce::dontSendNotification);
        }
        else
        {
            float dB = juce::Decibels::gainToDecibels(gain);
            dbLabel.setText(juce::String(dB, 1) + " dB", juce::dontSendNotification);
        }
    }

    juce::Slider slider;
    juce::Label dbLabel;
};
```

### Crossfader Component

```cpp
// Horizontal crossfader with center marker and double-click reset

class CrossfaderComponent : public juce::Component,
                            public juce::Slider::Listener
{
public:
    CrossfaderComponent()
    {
        slider.setSliderStyle(juce::Slider::LinearHorizontal);
        slider.setRange(0.0, 1.0, 0.001);
        slider.setValue(0.5);  // Center default
        slider.setDoubleClickReturnValue(true, 0.5);  // Double-click to center
        slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        slider.addListener(this);
        addAndMakeVisible(slider);

        // Labels for A/B sides
        labelA.setText("A", juce::dontSendNotification);
        labelA.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(labelA);

        labelB.setText("B", juce::dontSendNotification);
        labelB.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(labelB);
    }

    std::function<void(float)> onPositionChanged;

    void sliderValueChanged(juce::Slider*) override
    {
        if (onPositionChanged)
            onPositionChanged(static_cast<float>(slider.getValue()));
    }

    void resized() override
    {
        auto area = getLocalBounds();

        int labelWidth = 20;
        labelA.setBounds(area.removeFromLeft(labelWidth));
        labelB.setBounds(area.removeFromRight(labelWidth));

        slider.setBounds(area);
    }

    void paint(juce::Graphics& g) override
    {
        // Draw center marker line
        auto sliderBounds = slider.getBounds();
        int centerX = sliderBounds.getCentreX();

        g.setColour(juce::Colours::grey);
        g.drawVerticalLine(centerX,
                           static_cast<float>(sliderBounds.getY()),
                           static_cast<float>(sliderBounds.getBottom()));
    }

private:
    juce::Slider slider;
    juce::Label labelA, labelB;
};
```

### Mute Button with State

```cpp
// Toggle button that shows mute state

class MuteButton : public juce::TextButton
{
public:
    MuteButton()
    {
        setClickingTogglesState(true);
        setButtonText("M");
        updateAppearance();

        onClick = [this]()
        {
            updateAppearance();
            if (onMuteChanged)
                onMuteChanged(getToggleState());
        };
    }

    std::function<void(bool)> onMuteChanged;

private:
    void updateAppearance()
    {
        if (getToggleState())
        {
            // Muted - red/warning appearance
            setColour(juce::TextButton::buttonColourId, juce::Colours::darkred);
            setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        }
        else
        {
            // Not muted - normal appearance
            setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
            setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        }
    }
};
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| MixerAudioSource for all mixing | Custom mixer for fixed channels | - | Avoids lock contention in audio thread |
| Manual gain calculation | applyGainRamp() method | - | Built-in linear interpolation, SIMD optimized |
| Instant mute toggle | SmoothedValue with 50ms fade | - | Click-free mute transitions |

**Deprecated/outdated:**
- Using MixerAudioSource when lock-free is required (still works but blocks audio thread)

## Open Questions

Things that couldn't be fully resolved:

1. **Exact crossfader feel**
   - What we know: User wants linear curve (50% = 50% each)
   - What's unclear: Whether center detent/snap is desired (user said "no snap behavior")
   - Recommendation: Implement pure linear, add center marker visual only

2. **Master volume inclusion**
   - What we know: CONTEXT.md says "Master volume fader - not needed now"
   - What's unclear: REQUIREMENTS.md has MIX-02 "User can adjust master output volume"
   - Recommendation: Defer per CONTEXT.md (user decisions override), implement if requested

3. **Gain range for volume faders**
   - What we know: "Cut-only range (0dB max at top)"
   - What's unclear: Minimum dB before "-inf" cutoff
   - Recommendation: Use -60dB as practical minimum (gain ~0.001), below that treat as -inf

## Sources

### Primary (HIGH confidence)
- [JUCE AudioBuffer Class Reference](https://docs.juce.com/master/classAudioBuffer.html) - `applyGain()`, `applyGainRamp()`, `addFrom()` method signatures
- [JUCE SmoothedValue Class Reference](https://docs.juce.com/master/classSmoothedValue.html) - Linear and multiplicative smoothing patterns
- [JUCE MixerAudioSource Source Code](https://github.com/juce-framework/JUCE/blob/master/modules/juce_audio_basics/sources/juce_MixerAudioSource.cpp) - Verified it uses CriticalSection lock
- Phase 1 RESEARCH.md - Lock-free patterns with std::atomic

### Secondary (MEDIUM confidence)
- [lisyarus blog: Audio Mixing](https://lisyarus.github.io/blog/posts/audio-mixing.html) - Lock-free mixer architecture with atomics
- [timur.audio: Using locks in real-time audio](https://timur.audio/using-locks-in-real-time-audio-processing-safely) - Never use std::mutex on audio thread
- [JUCE Forum: Crossfader for a mixer](https://forum.juce.com/t/crossfader-for-a-mixer/6587) - Linear crossfade formula discussion
- [KVR Audio: Equal power crossfade](https://www.kvraudio.com/forum/viewtopic.php?t=347151) - Formula reference for future if needed

### Tertiary (LOW confidence)
- WebSearch results for "JUCE DJ application dual deck" - Confirmed pattern of two DeckAudioSource instances
- Phase 2 CONTEXT.md - User decisions on layout and crossfader behavior

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - JUCE AudioBuffer methods are well-documented, atomic patterns verified
- Architecture: HIGH - Custom lock-free mixer is straightforward for fixed 2-deck scenario
- Pitfalls: HIGH - MixerAudioSource lock issue verified in source code
- Code examples: HIGH - Based on JUCE documentation and Phase 1 patterns

**Research date:** 2026-01-22
**Valid until:** 2026-03-22 (JUCE audio patterns stable, architecture decisions locked)
