#include "MorphEffects.h"
#include <array>

using juce::int64;

namespace
{
//==============================================================================
struct Grain
{
    int output = -1;  // deck it comes out of, or -1 for the mix
    int source = 0;
    double position = 0.0, speed = 1.0;
    int age = 0, length = 0;
    float gain[2] = { 1.0f, 1.0f };
};

struct GrainPool
{
    std::array<Grain, 48> grains;
    void clear() { for (auto& g : grains) g = {}; }

    void start(const Grain& next)
    {
        for (auto& g : grains)
            if (g.age >= g.length)
            {
                g = next;
                return;
            }
    }

    void render(const MorphContext& c, const MorphOutput& out, int i)
    {
        for (auto& g : grains)
        {
            if (g.age >= g.length)
                continue;
            const float window = 0.5f - 0.5f * std::cos(2.0f * morph::pi * (static_cast<float>(g.age) + 0.5f) / static_cast<float>(g.length));
            for (int ch = 0; ch < 2; ++ch)
            {
                const float v = window * g.gain[ch] * c.past.at(g.source, ch, g.position);
                if (g.output < 0) out.addToMix(c, ch, i, v);
                else              out.add(g.output, ch, i, v);
            }
            g.position += g.speed;
            ++g.age;
        }
    }
};

//==============================================================================
/** One cloud of grains from both decks. Scatter pulls them from further back, always on a sixteenth. */
struct Swarm : MorphEffect
{
    Swarm() : MorphEffect({ "Swarm", "Granular", "One cloud of grains from both decks, scattered back in time and pitch",
                            { { "Size", 0.45f }, { "Scatter", 0.4f } } }) {}

    void reset() override { pool.clear(); untilNext = 0; random.setSeed(11); }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        constexpr int density = 6;
        const float scatter = c.knob[1];
        for (int i = 0; i < c.numSamples; ++i)
        {
            if (--untilNext <= 0)
            {
                Grain g;
                g.length = juce::roundToInt(morph::sweep(c.knob[0], 0.012f, 0.3f) * c.sampleRate);
                g.source = random.nextFloat() < c.position ? 1 : 0;
                const double sixteenths = std::floor(random.nextFloat() * scatter * 16.0f);
                g.position = static_cast<double>(c.time + i) - sixteenths * 0.25 * c.samplesPerBeat();
                if (random.nextFloat() < scatter * 0.7f)
                    g.speed = morph::choose({ 0.5, 0.75, 1.5, 2.0, -1.0, -0.5 }, random.nextFloat());
                if (g.speed > 1.0)
                    g.position -= g.length * (g.speed - 1.0);  // stay behind what has been recorded
                const float pan = scatter * (random.nextFloat() * 2.0f - 1.0f);
                g.gain[0] = 0.4f * std::sqrt(1.0f - pan);
                g.gain[1] = 0.4f * std::sqrt(1.0f + pan);
                pool.start(g);
                untilNext = juce::jmax(1, juce::roundToInt(static_cast<float>(g.length / density) * (1.0f + scatter * (random.nextFloat() - 0.5f))));
            }
            pool.render(c, out, i);
        }
    }

    GrainPool pool;
    juce::Random random;
    int untilNext = 0;
};

//==============================================================================
/**
 * Audio mosaic. Listens to what one deck is about to play and rebuilds it from the closest
 * sounding moments of the other deck's last few seconds, and the other way round.
 */
struct Mosaic : MorphEffect
{
    Mosaic() : MorphEffect({ "Mosaic", "Granular", "Rebuilds each deck out of the closest sounding scraps of the other",
                             { { "Size", 0.4f }, { "Memory", 0.7f } } }) {}

    static constexpr int numFrames = 1024;
    struct Features { int64 time = 0; float level = -100.0f, brightness = 0.0f, bass = 0.0f, lastUsed = 0.0f; };

    void prepare(double sampleRate) override
    {
        frameLength = juce::roundToInt(sampleRate * 0.008);
        bassCoeff = static_cast<float>(1.0 - std::exp(-2.0 * morph::pi * 180.0 / sampleRate));
    }
    void reset() override
    {
        pool.clear();
        untilNext = 0;
        numKnown = 0;
        nextFrame = -1;
        turn = 0;
        bassState[0] = bassState[1] = 0.0f;
    }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        listen(c);
        for (int i = 0; i < c.numSamples; ++i)
        {
            if (--untilNext <= 0)
            {
                const int length = juce::roundToInt(morph::sweep(c.knob[0], 0.016f, 0.16f) * c.sampleRate);
                untilNext = length / 2;
                ++turn;
                for (int deck = 0; deck < 2; ++deck)
                    place(c, deck, c.time + i, length);
            }
            pool.render(c, out, i);
        }
    }

    /** Describes every new stretch of both decks: how loud, how bright, how much bass. */
    void listen(const MorphContext& c)
    {
        if (nextFrame < 0)
            nextFrame = juce::jmax(c.past.getOldest(), c.time - static_cast<int64>(c.sampleRate * 0.5));
        // A few at a time, so catching up after a switch is spread out
        for (int n = 0; n < 4 && nextFrame + frameLength <= c.past.getNow(); ++n, nextFrame += frameLength)
        {
            for (int deck = 0; deck < 2; ++deck)
            {
                float energy = 1.0e-9f, edge = 0.0f, bass = 0.0f, last = c.past.mono(deck, nextFrame - 1);
                for (int i = 0; i < frameLength; ++i)
                {
                    const float v = c.past.mono(deck, nextFrame + i);
                    bassState[deck] += (v - bassState[deck]) * bassCoeff;
                    energy += v * v;
                    edge += juce::square(v - last);
                    bass += juce::square(bassState[deck]);
                    last = v;
                }
                auto& f = known[deck][static_cast<size_t>(numKnown % numFrames)];
                f = { nextFrame, std::log2(energy / static_cast<float>(frameLength)), std::log2((edge + 1.0e-9f) / energy), bass / energy, -1000.0f };
            }
            ++numKnown;
        }
    }

    void place(const MorphContext& c, int deck, int64 time, int length)
    {
        Grain g;
        g.output = deck;
        g.source = deck;
        g.position = static_cast<double>(time);
        g.length = length;

        // Towards its own end a deck keeps more of its own grains
        // The middle of the grain, or for long ones as far ahead as we can hear
        const auto middle = juce::jmin(time + length / 2, nextFrame - frameLength);
        const auto wantedFrame = numKnown - 1 - (nextFrame - frameLength - middle) / frameLength;
        if (morph::pattern(turn, deck) < c.influence(deck) && wantedFrame >= 0 && wantedFrame < numKnown && wantedFrame > numKnown - numFrames)
        {
            const auto wanted = known[deck][static_cast<size_t>(wantedFrame % numFrames)];
            auto& other = known[1 - deck];
            const auto reach = static_cast<int64>(morph::sweep(c.knob[1], 0.15f, 4.5f) * c.sampleRate);
            Features* best = nullptr;
            float bestDistance = 1.0e9f;
            for (int64 k = juce::jmax(int64(0), numKnown - numFrames + 1); k < numKnown; ++k)
            {
                auto& f = other[static_cast<size_t>(k % numFrames)];
                if (f.time < time - reach || f.time + length > c.past.getNow())
                    continue;
                const float again = juce::jmax(0.0f, 1.0f - (static_cast<float>(turn) - f.lastUsed) / 12.0f);
                const float distance = 0.35f * std::abs(f.level - wanted.level) + 0.5f * std::abs(f.brightness - wanted.brightness)
                                     + 4.0f * std::abs(f.bass - wanted.bass) + 1.5f * again;
                if (distance < bestDistance)
                {
                    bestDistance = distance;
                    best = &f;
                }
            }
            if (best != nullptr)
            {
                best->lastUsed = static_cast<float>(turn);
                g.source = 1 - deck;
                g.position = static_cast<double>(best->time - length / 2 + frameLength / 2);
                if (g.position + length > static_cast<double>(c.past.getNow()))
                    g.position = static_cast<double>(c.past.getNow() - length);
                const float match = juce::jlimit(0.1f, 3.0f, std::exp2(0.5f * (wanted.level - best->level)));
                g.gain[0] = g.gain[1] = match;
            }
        }
        pool.start(g);
    }

    GrainPool pool;
    std::array<Features, numFrames> known[2];
    int64 numKnown = 0, nextFrame = -1;
    int frameLength = 256, untilNext = 0, turn = 0;
    float bassCoeff = 0.0f, bassState[2] = {};
};

//==============================================================================
/**
 * Waveset splicing: cuts at zero crossings and strings together single wave cycles of both
 * decks, each repeated a few times. Somewhere between a chop and an oscillator.
 */
struct Wavesets : MorphEffect
{
    Wavesets() : MorphEffect({ "Wavesets", "Granular", "Strings single wave cycles of both decks together, zero crossing to zero crossing",
                               { { "Cycles", 0.35f }, { "Repeat", 0.4f } } }) {}

    void reset() override { length = age = repeats = 0; random.setSeed(5); }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const int edge = juce::jmax(4, juce::roundToInt(0.0004 * c.sampleRate));
        for (int i = 0; i < c.numSamples; ++i)
        {
            if (age >= length)
            {
                age = 0;
                if (--repeats <= 0)
                    findNext(c, c.time + i);
            }
            const float window = morph::edges(age + 1.0, length + 1.0, edge);
            for (int ch = 0; ch < 2; ++ch)
                out.addToMix(c, ch, i, window * c.past.at(source, ch, start + age));
            ++age;
        }
    }

    void findNext(const MorphContext& c, int64 from)
    {
        source = random.nextFloat() < c.position ? 1 : 0;
        const int cycles = juce::roundToInt(morph::sweep(c.knob[0], 1.0f, 24.0f));
        repeats = 1 + juce::roundToInt(random.nextFloat() * 2.0f * c.knob[1] * 7.0f);
        const auto end = juce::jmin(c.past.getNow(), from + static_cast<int64>(0.04 * c.sampleRate));

        // From the first rising zero crossing to the one `cycles` later, or as far as we can see
        start = from;
        int64 stop = end;
        int found = 0;
        float last = c.past.mono(source, from);
        for (auto t = from + 1; t < end; ++t)
        {
            const float v = c.past.mono(source, t);
            if (last < 0.0f && v >= 0.0f)
            {
                if (found == 0)
                    start = t;
                stop = t;
                if (++found > cycles)
                    break;
            }
            last = v;
        }
        if (found < 2)
        {
            start = from;
            stop = end;
        }
        length = static_cast<int>(juce::jmax(int64(32), stop - start));
        // Long stretches repeated often would drift away from the beat
        repeats = juce::jmin(repeats, juce::jmax(1, static_cast<int>(0.12 * c.sampleRate) / length));
    }

    juce::Random random;
    int64 start = 0;
    int source = 0, length = 0, age = 0, repeats = 0;
};
}

MorphEffectPtr makeSwarm() { return std::make_unique<Swarm>(); }
MorphEffectPtr makeMosaic() { return std::make_unique<Mosaic>(); }
MorphEffectPtr makeWavesets() { return std::make_unique<Wavesets>(); }
