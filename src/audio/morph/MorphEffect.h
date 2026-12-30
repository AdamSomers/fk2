#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <memory>
#include <vector>

/**
 * How to add a morph effect
 *
 *  1. Subclass MorphEffect (works on samples) or SpectralEffect (works on FFT frames).
 *     Elastic in ChopEffects.cpp is the shortest example, BodySwap in SpectralEffects.cpp
 *     the shortest spectral one.
 *  2. Add a make function to MorphEffects.h and one line to createMorphEffects().
 *
 * It then shows up in the mixer with its two knobs, and the Morph tests cover it.
 *
 * MorphRack looks after the rest: it blends the effect out at both ends of the crossfader
 * and when a deck is silent, matches its loudness to a plain fade, throws away NaNs, and
 * crossfades when the effect changes. An effect only has to make the middle interesting.
 *
 * process() runs on the audio thread, so no allocation, locks or files. Allocate in prepare().
 */

//==============================================================================
/** The last few seconds of both decks, shared by all effects. Times count samples since start-up. */
class MorphHistory
{
public:
    void prepare(double sampleRate);
    void write(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int start, int numSamples);

    juce::int64 getNow() const { return now; }       // first time that isn't recorded yet
    juce::int64 getOldest() const { return juce::jmax(juce::int64(0), now - size); }

    /** Silence outside what's recorded, so a wild read position is harmless. */
    float at(int deck, int ch, juce::int64 t) const
    {
        return t >= getOldest() && t < now ? data[deck][ch][static_cast<size_t>(t & (size - 1))] : 0.0f;
    }

    float mono(int deck, juce::int64 t) const { return 0.5f * (at(deck, 0, t) + at(deck, 1, t)); }

    /** Between samples (cubic Hermite). */
    float at(int deck, int ch, double t) const
    {
        const double whole = std::floor(t);
        const auto i = static_cast<juce::int64>(whole);
        const float f = static_cast<float>(t - whole);
        const float y0 = at(deck, ch, i - 1), y1 = at(deck, ch, i), y2 = at(deck, ch, i + 1), y3 = at(deck, ch, i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

private:
    std::vector<float> data[2][2];
    juce::int64 size = 1, now = 0;  // size is a power of two
};

//==============================================================================
/** One short stretch of time to fill. */
struct MorphContext
{
    const MorphHistory& past;
    juce::int64 time;        // when the first output sample plays. Up to `lookahead` samples after it are recorded too.
    int numSamples;
    int lookahead;
    double sampleRate;
    double beat;             // beat at `time`, 0 on a downbeat. Follows the master deck's grid.
    double beatsPerSample;
    float position;          // crossfader, 0 at deck A, 1 at deck B
    float knob[2];           // 0 to 1

    double beatAt(int i) const { return beat + i * beatsPerSample; }
    double samplesPerBeat() const { return 1.0 / beatsPerSample; }
    float gain(int deck) const
    {
        const float angle = position * juce::MathConstants<float>::halfPi;
        return deck == 0 ? std::cos(angle) : std::sin(angle);
    }
    /** How much of the other deck this one should take on: 0 at its own end, full from the middle on. */
    float influence(int deck) const { return juce::jmin(1.0f, 2.0f * (deck == 0 ? position : 1.0f - position)); }
};

/** Where an effect writes. The crossfader gains come afterwards. */
struct MorphOutput
{
    float* channel[2][2];  // [deck][left/right], starts out silent

    void add(int deck, int ch, int i, float v) const { channel[deck][ch][i] += v; }

    /** For sound that belongs to neither deck: comes out at the same level wherever the crossfader is. */
    void addToMix(const MorphContext& c, int ch, int i, float v) const
    {
        channel[0][ch][i] += v * c.gain(0);
        channel[1][ch][i] += v * c.gain(1);
    }
};

//==============================================================================
class MorphEffect
{
public:
    struct Knob { const char* name; float start; };
    struct Info { const char* name; const char* group; const char* description; Knob knobs[2]; };

    explicit MorphEffect(Info i) : info(i) {}
    virtual ~MorphEffect() = default;

    virtual void prepare(double /*sampleRate*/) {}
    /** Called on the audio thread each time the effect is switched to, so keep it quick. */
    virtual void reset() {}
    virtual void process(const MorphContext&, const MorphOutput&) = 0;

    /** Samples before the output is worth hearing after a reset. */
    virtual int getWarmUp() const { return 0; }
    /** True if the audible deck already comes out unchanged at each end without help. */
    virtual bool isCleanAtEnds() const { return false; }

    const Info info;
};

using MorphEffectPtr = std::unique_ptr<MorphEffect>;

//==============================================================================
namespace morph
{
constexpr float pi = juce::MathConstants<float>::pi;

/** Always the same number from 0 to 1 for the same step and lane, so patterns repeat like a sequencer's. */
inline float pattern(juce::int64 step, int lane = 0)
{
    auto x = static_cast<juce::uint64>(step) * 0x9E3779B97F4A7C15ull + static_cast<juce::uint64>(lane + 1) * 0xD1B54A32D192ED03ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return static_cast<float>((x ^ (x >> 31)) >> 40) / 16777216.0f;
}

inline juce::int64 wrap(juce::int64 x, juce::int64 length) { return ((x % length) + length) % length; }

/** Picks one of the values with a knob. */
template <size_t N>
double choose(const double (&values)[N], float knob)
{
    return values[static_cast<size_t>(juce::jlimit(0, static_cast<int>(N) - 1, static_cast<int>(knob * static_cast<float>(N))))];
}

/** Exponential knob range. */
inline float sweep(float knob, float low, float high) { return low * std::pow(high / low, knob); }

/** 0 to 1 to 0 over a length, with short straight edges. */
inline float edges(double age, double length, double fade)
{
    return static_cast<float>(juce::jlimit(0.0, 1.0, juce::jmin(age, length - age) / fade));
}
}
