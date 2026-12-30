#pragma once
#include <atomic>

//==============================================================================
/**
 * MixerParameters - Lock-free mixer parameters for UI/audio thread communication
 *
 * All values are accessed via std::atomic with relaxed ordering.
 * This is sufficient for simple value updates where eventual visibility is acceptable.
 * No synchronization is needed beyond the atomic operations themselves.
 */
struct MixerParameters
{
    //==============================================================================
    // Per-deck volume (0.0 to 1.0, default 1.0 = 0dB unity gain)
    std::atomic<float> volumeA { 1.0f };
    std::atomic<float> volumeB { 1.0f };

    //==============================================================================
    // Per-deck mute (true = muted)
    std::atomic<bool> muteA { false };
    std::atomic<bool> muteB { false };

    //==============================================================================
    // Crossfader position (-1.0 = full A, 0.0 = center, +1.0 = full B)
    // Linear curve: at 0.0, both decks at 100%
    std::atomic<float> crossfader { 0.0f };

    // What happens between the crossfader's ends: an index into MorphRack's effects, 0 for a
    // plain fade. Each effect keeps its own two knobs (0.0 to 1.0); AudioEngine sets where they start.
    static constexpr int maxMorphEffects = 64;
    std::atomic<int> morphEffect { 0 };
    std::atomic<float> morphKnobs[maxMorphEffects][2] {};

    //==============================================================================
    // Convenience setters for UI thread
    void setVolumeA(float v) { volumeA.store(v, std::memory_order_relaxed); }
    void setVolumeB(float v) { volumeB.store(v, std::memory_order_relaxed); }
    void setMuteA(bool m) { muteA.store(m, std::memory_order_relaxed); }
    void setMuteB(bool m) { muteB.store(m, std::memory_order_relaxed); }
    void setCrossfader(float c) { crossfader.store(c, std::memory_order_relaxed); }
    void setMorphEffect(int index) { morphEffect.store(index, std::memory_order_relaxed); }
    void setMorphKnob(int effect, int knob, float v) { morphKnobs[effect][knob].store(v, std::memory_order_relaxed); }

    //==============================================================================
    // Convenience getters for audio thread
    float getVolumeA() const { return volumeA.load(std::memory_order_relaxed); }
    float getVolumeB() const { return volumeB.load(std::memory_order_relaxed); }
    bool getMuteA() const { return muteA.load(std::memory_order_relaxed); }
    bool getMuteB() const { return muteB.load(std::memory_order_relaxed); }
    float getCrossfader() const { return crossfader.load(std::memory_order_relaxed); }
    int getMorphEffect() const { return morphEffect.load(std::memory_order_relaxed); }
    float getMorphKnob(int effect, int knob) const { return morphKnobs[effect][knob].load(std::memory_order_relaxed); }
};
