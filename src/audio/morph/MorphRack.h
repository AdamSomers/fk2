#pragma once

#include "MorphEffect.h"

//==============================================================================
/**
 * MorphRack - runs the chosen morph effect between the decks
 *
 * Takes both decks before gain and hands both back, so volume, mute, crossfader and
 * metering stay in the time domain and respond at once. What every effect gets for free
 * is described in MorphEffect.h.
 *
 * Output is delayed by getLatency() samples; AudioEngine hides that by rendering the
 * decks ahead. Nothing here allocates or locks after prepare().
 */
class MorphRack
{
public:
    MorphRack();

    void prepare(double sampleRate);
    int getLatency() const { return latency; }

    // The list never changes, so any thread may read it
    int getNumEffects() const { return static_cast<int>(effects.size()); }
    const MorphEffect::Info& getInfo(int index) const { return effects[static_cast<size_t>(index)]->info; }
    int indexOf(juce::StringRef name) const;  // 0, the plain fade, if there's no such effect

    struct Settings
    {
        int effect = 0;
        float position = 0.0f;             // 0 at deck A, 1 at deck B
        float knobs[2] = { 0.5f, 0.5f };
        bool audible[2] = { true, true };  // playing, not muted, volume up
        double beat = 0.0;                 // at the first sample passed in
        double beatsPerSample = 120.0 / 60.0 / 44100.0;
    };

    void process(juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int numSamples, const Settings&);

    /** While nothing runs, keep recording so an effect has a past to work with from the start. */
    void remember(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int numSamples)
    {
        history.write(a, b, 0, numSamples);
    }

private:
    static constexpr int maxChunk = 64;

    void followClock(const Settings&);
    void processChunk(float* const (&io)[2][2], int numSamples, const Settings&);
    float coeff(double seconds, int numSamples) const { return static_cast<float>(1.0 - std::exp(-numSamples / (seconds * sampleRate))); }

    std::vector<MorphEffectPtr> effects;
    MorphHistory history;
    double sampleRate = 44100.0;
    int latency = 0;

    int active = 0, warmUp = 0;
    float switchGain = 0.0f, wet = 0.0f, position = 0.0f, knobs[2] = {};
    float presence[2] = {};
    int quietFor[2] = {};
    double dryPower = 0.0, wetPower = 0.0, levelTime = 0.0;
    float levelGain = 1.0f;
    double beat = 0.0;
    bool started = false;

    juce::AudioBuffer<float> wetBuffer;
};
