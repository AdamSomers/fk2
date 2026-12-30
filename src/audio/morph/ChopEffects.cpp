#include "MorphEffects.h"

using juce::int64;

namespace
{
//==============================================================================
/** A read head on one deck's past. Two of these crossfade at every cut. */
struct Head
{
    int deck = 0;
    double start = 0.0, speed = 1.0, loop = 0.0;  // loop is in output samples, 0 for none
    double age = 0.0;

    float read(const MorphHistory& past, int ch, double fade) const
    {
        const double inLoop = loop > 0.0 ? std::fmod(age, loop) : age;
        const float v = past.at(deck, ch, start + inLoop * speed);
        return loop > 0.0 && age >= fade ? v * morph::edges(inLoop + 1.0, loop, fade * 0.5) : v;
    }
};

/** Plays the newest head, fading the one before out underneath it. */
struct Heads
{
    Head current, previous;
    double sinceCut = 1.0e9;

    void cutTo(const Head& next) { previous = current; current = next; sinceCut = 0.0; }

    void render(const MorphContext& c, const MorphOutput& out, int i)
    {
        const double fade = 0.003 * c.sampleRate;
        const auto in = static_cast<float>(juce::jmin(1.0, sinceCut / fade));
        for (int ch = 0; ch < 2; ++ch)
        {
            float v = in * current.read(c.past, ch, fade);
            if (in < 1.0f)
                v += (1.0f - in) * previous.read(c.past, ch, fade);
            out.addToMix(c, ch, i, v);
        }
        current.age += 1.0;
        previous.age += 1.0;
        sinceCut += 1.0;
    }
};

//==============================================================================
/** Cuts both decks into slices and deals them out. The crossfader sets how many go to each. */
struct Splice : MorphEffect
{
    Splice() : MorphEffect({ "Splice", "Chop", "Deals out beat slices of both decks, with rolls, reverses and flashbacks",
                             { { "Rate", 0.5f }, { "Chaos", 0.4f } } }) {}

    void reset() override { heads = {}; lastSlice = std::numeric_limits<int64>::min(); }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const double perBeat = morph::choose({ 1.0, 2.0, 4.0, 6.0, 8.0 }, c.knob[0]);
        const double length = c.samplesPerBeat() / perBeat;
        for (int i = 0; i < c.numSamples; ++i)
        {
            const auto slice = static_cast<int64>(std::floor(c.beatAt(i) * perBeat));
            if (slice != lastSlice)
            {
                lastSlice = slice;
                // The same eight beats of decisions come round again, so it grooves instead of rambling
                const auto step = morph::wrap(slice, static_cast<int64>(8.0 * perBeat));
                Head h;
                h.deck = morph::pattern(step, 0) < c.position ? 1 : 0;
                h.start = static_cast<double>(c.time + i);
                if (morph::pattern(step, 1) < c.knob[1])
                {
                    const float trick = morph::pattern(step, 2);
                    if (trick < 0.35f)      h.loop = length / morph::choose({ 2.0, 3.0, 4.0, 8.0 }, morph::pattern(step, 3));
                    else if (trick < 0.55f) h.speed = -1.0;
                    else if (trick < 0.75f) h.start -= length * morph::choose({ 1.0, 2.0, 3.0, 5.0 }, morph::pattern(step, 3));
                    else if (trick < 0.9f)  { h.speed = 0.5; }
                    else                    { h.start -= length; h.speed = 2.0; }
                }
                heads.cutTo(h);
            }
            heads.render(c, out, i);
        }
    }

    Heads heads;
    int64 lastSlice = 0;
};

//==============================================================================
/** Grabs the hit on the beat and drops it like a ball: repeats that get closer together and bend in pitch. */
struct Ratchet : MorphEffect
{
    Ratchet() : MorphEffect({ "Ratchet", "Chop", "Bounces each hit like a dropped ball, passing it between the decks",
                              { { "Length", 0.5f }, { "Bend", 0.6f } } }) {}

    void reset() override { heads = {}; lastCycle = std::numeric_limits<int64>::min(); }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const double beats = morph::choose({ 0.5, 1.0, 2.0, 4.0 }, c.knob[0]);
        for (int i = 0; i < c.numSamples; ++i)
        {
            const double cycles = c.beatAt(i) / beats;
            const auto cycle = static_cast<int64>(std::floor(cycles));
            const double phase = cycles - std::floor(cycles);
            if (cycle != lastCycle)
            {
                lastCycle = cycle;
                hit = 0;
                gap = 0.375;
                nextHit = 0.0;
                captured = c.time + i;
                rising = morph::pattern(morph::wrap(cycle, 8), 5) < 0.5f;
            }
            if (phase >= nextHit)
            {
                Head h;
                h.deck = morph::pattern(morph::wrap(cycle, 8) * 64 + hit, 1) < c.position ? 1 : 0;
                h.start = static_cast<double>(captured);
                h.speed = std::exp2((rising ? 1.0 : -1.0) * juce::jmin(hit, 14) * 2.0 * juce::square(c.knob[1]) / 12.0);
                // A fast rising repeat may not run ahead of what has been recorded
                h.start = juce::jmin(h.start, static_cast<double>(c.time + i) - gap * beats * c.samplesPerBeat() * (h.speed - 1.0));
                heads.cutTo(h);
                nextHit += gap;
                gap = juce::jmax(gap * 0.72, 0.045 / beats);
                ++hit;
            }
            heads.render(c, out, i);
        }
    }

    Heads heads;
    int64 lastCycle = 0, captured = 0;
    int hit = 0;
    double nextHit = 0.0, gap = 0.0;
    bool rising = true;
};

//==============================================================================
/**
 * Tape on a rubber band. Deck A brakes through every cycle and snaps back to the beat,
 * while deck B starts late and races to land on it.
 */
struct Elastic : MorphEffect
{
    Elastic() : MorphEffect({ "Elastic", "Chop", "One deck brakes like tape while the other races to catch the beat",
                              { { "Length", 0.4f }, { "Pull", 0.6f } } }) {}

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const double beats = morph::choose({ 0.5, 1.0, 2.0, 4.0 }, c.knob[0]);
        const double length = beats * c.samplesPerBeat();
        for (int i = 0; i < c.numSamples; ++i)
        {
            const double cycles = c.beatAt(i) / beats, phase = cycles - std::floor(cycles);
            const double late[2] = { 0.5 * phase * phase, 0.5 * (1.0 - phase) * (1.0 - phase) };
            const float snap = morph::edges(phase * length, length, 0.004 * c.sampleRate);
            for (int deck = 0; deck < 2; ++deck)
                for (int ch = 0; ch < 2; ++ch)
                    out.add(deck, ch, i, snap * c.past.at(deck, ch, static_cast<double>(c.time + i)
                                                          - c.knob[1] * c.influence(deck) * length * late[deck]));
        }
    }
};
}

MorphEffectPtr makeSplice() { return std::make_unique<Splice>(); }
MorphEffectPtr makeRatchet() { return std::make_unique<Ratchet>(); }
MorphEffectPtr makeElastic() { return std::make_unique<Elastic>(); }
