#include "MorphEffects.h"
#include "SpectralEffect.h"

using juce::int64;

namespace
{
constexpr float tiny = 1.0e-6f;

//==============================================================================
/** A checkerboard: every band belongs to one deck at a time, and the pattern steps with the beat. */
struct Weave : SpectralEffect
{
    Weave() : SpectralEffect({ "Weave", "Spectral", "Splits the spectrum into strips and swaps their owners in rhythm",
                               { { "Strips", 0.5f }, { "Rate", 0.5f } } }) {}

    void prepareFrames() override { share.assign(static_cast<size_t>(numBins), 0.0f); }
    void resetFrames() override { first = true; }

    void processFrame(const MorphContext& c) override
    {
        const int strips = juce::roundToInt(morph::sweep(c.knob[0], 4.0f, 96.0f));
        const auto step = morph::wrap(static_cast<int64>(std::floor(c.beat * morph::choose({ 0.25, 1.0, 2.0, 4.0, 8.0 }, c.knob[1]))), 64);
        const float gains[2] = { c.gain(0), c.gain(1) };
        const int firstBin = binFor(120.0);
        for (int k = 0; k < numBins; ++k)
        {
            // The bass stays in one piece, with whichever deck is ahead
            const int strip = k < firstBin ? -1 : bandOf(k, firstBin, strips);
            const float owner = strip < 0 ? (c.position > 0.5f ? 1.0f : 0.0f) : (morph::pattern(step, strip) < c.position ? 1.0f : 0.0f);
            auto& s = share[static_cast<size_t>(k)];
            s += (owner - s) * (first ? 1.0f : 0.7f);
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* a = spectrum(0, ch) + 2 * k;
                auto* b = spectrum(1, ch) + 2 * k;
                for (int part = 0; part < 2; ++part)
                {
                    const float v = (1.0f - s) * a[part] + s * b[part];
                    a[part] = v * gains[0];
                    b[part] = v * gains[1];
                }
            }
        }
        first = false;
    }

    std::vector<float> share;
    bool first = true;
};

//==============================================================================
/** Frequency shifting, stepped like a sequencer. The decks move in opposite directions. */
struct Stairs : SpectralEffect
{
    Stairs() : SpectralEffect({ "Stairs", "Spectral", "Shifts both spectra up and down metallic steps in rhythm, in opposite directions",
                                { { "Height", 0.5f }, { "Rate", 0.6f } } }) {}

    void prepareFrames() override { moved.assign(static_cast<size_t>(numBins) * 2, 0.0f); }
    void resetFrames() override { phase[0] = phase[1] = 0.0; }

    void processFrame(const MorphContext& c) override
    {
        const auto step = morph::wrap(static_cast<int64>(std::floor(c.beat * morph::choose({ 0.5, 1.0, 2.0, 4.0, 8.0 }, c.knob[1]))), 16);
        const float stair = static_cast<float>(static_cast<int>(morph::pattern(step, 7) * 8.0f) - 3) / 4.0f;  // -0.75 to 1
        const int firstBin = binFor(150.0);  // leave kick and bass on the ground
        for (int deck = 0; deck < 2; ++deck)
        {
            const double hz = (deck == 0 ? 1.0 : -1.0) * stair * c.influence(deck) * morph::sweep(c.knob[0], 40.0f, 3000.0f);
            const double bins = hz * fftSize / rate;
            const int whole = juce::roundToInt(bins);
            phase[deck] = std::remainder(phase[deck] + 2.0 * juce::MathConstants<double>::pi * bins / overlap, 2.0 * juce::MathConstants<double>::pi);
            const float sign = (whole & 1) != 0 ? -1.0f : 1.0f;  // keeps phase anchored mid-window
            const float re = sign * static_cast<float>(std::cos(phase[deck])), im = sign * static_cast<float>(std::sin(phase[deck]));
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* s = spectrum(deck, ch);
                std::fill(moved.begin(), moved.end(), 0.0f);
                for (int k = firstBin; k < numBins; ++k)
                {
                    const int target = k + whole;
                    if (target >= firstBin && target < numBins - 1)
                    {
                        moved[static_cast<size_t>(2 * target)] = s[2 * k] * re - s[2 * k + 1] * im;
                        moved[static_cast<size_t>(2 * target + 1)] = s[2 * k] * im + s[2 * k + 1] * re;
                    }
                }
                std::copy(moved.begin() + 2 * firstBin, moved.end(), s + 2 * firstBin);
            }
        }
    }

    std::vector<float> moved;
    double phase[2] = {};
};

//==============================================================================
/** Breaks the spectrum into shards that each arrive a different number of sixteenths late. */
struct Shatter : SpectralEffect
{
    Shatter() : SpectralEffect({ "Shatter", "Spectral", "Every shard of the spectrum arrives at a different time, some from the other deck",
                                 { { "Spread", 0.5f }, { "Swap", 0.4f } } }) {}

    static constexpr int shards = 28;

    void prepareFrames() override
    {
        numRows = static_cast<int>(1.6 * rate / hop);
        rowSize = static_cast<size_t>(numBins) * 2;
        for (auto& deck : rows)
            for (auto& ch : deck)
                ch.assign(rowSize * static_cast<size_t>(numRows), 0.0f);
    }
    void resetFrames() override { row = filled = 0; }

    void processFrame(const MorphContext& c) override
    {
        for (int deck = 0; deck < 2; ++deck)
            for (int ch = 0; ch < 2; ++ch)
                std::copy(spectrum(deck, ch), spectrum(deck, ch) + rowSize, rows[deck][ch].begin() + static_cast<std::ptrdiff_t>(rowSize) * row);
        filled = juce::jmin(filled + 1, numRows);

        // New shards every two beats
        const auto step = morph::wrap(static_cast<int64>(std::floor(c.beat * 0.5)), 16);
        const double framesPerSixteenth = 0.25 * c.samplesPerBeat() / hop;
        const int firstBin = binFor(120.0);
        int lag[2][shards] = {}, from[2][shards] = {};
        for (int deck = 0; deck < 2; ++deck)
            for (int s = 0; s < shards; ++s)
            {
                const int lane = deck * shards + s;
                const double sixteenths = std::floor(morph::pattern(step, lane) * c.influence(deck) * (1.0f + 8.0f * c.knob[0]));
                lag[deck][s] = juce::jlimit(0, juce::jmax(0, filled - 1), juce::roundToInt(sixteenths * framesPerSixteenth));
                from[deck][s] = morph::pattern(step, lane + 1000) < 0.5f * c.knob[1] * c.influence(deck) ? 1 - deck : deck;
            }
        for (int k = firstBin; k < numBins; ++k)
        {
            const int s = bandOf(k, firstBin, shards);
            for (int deck = 0; deck < 2; ++deck)
            {
                const auto source = static_cast<size_t>((row + numRows - lag[deck][s]) % numRows) * rowSize + static_cast<size_t>(2 * k);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto& r = rows[from[deck][s]][ch];
                    spectrum(deck, ch)[2 * k] = r[source];
                    spectrum(deck, ch)[2 * k + 1] = r[source + 1];
                }
            }
        }
        row = (row + 1) % numRows;
    }

    std::vector<float> rows[2][2];
    size_t rowSize = 0;
    int numRows = 0, row = 0, filled = 0;
};

//==============================================================================
/** Catches a moment of each deck as a frozen chord, then lets the other deck's rhythm play it. */
struct Freeze : SpectralEffect
{
    Freeze() : SpectralEffect({ "Freeze", "Spectral", "Freezes a moment of each deck and lets the other one's rhythm play it",
                                { { "Hold", 0.6f }, { "Blur", 0.3f } } }) {}

    void prepareFrames() override
    {
        const auto bins = static_cast<size_t>(numBins);
        for (int d = 0; d < 2; ++d)
        {
            slow[d].assign(bins, 0.0f);
            for (int ch = 0; ch < 2; ++ch)
                for (auto* v : { &held[d][ch], &phase[d][ch], &turn[d][ch], &lastPhase[d][ch] })
                    v->assign(bins, 0.0f);
        }
        slowCoeff = frameCoeff(0.4);
    }
    void resetFrames() override
    {
        lastStep = std::numeric_limits<int64>::min();
        first = true;
        random.setSeed(9);
    }

    void processFrame(const MorphContext& c) override
    {
        const auto step = static_cast<int64>(std::floor(c.beat / morph::choose({ 0.5, 1.0, 2.0, 4.0, 8.0 }, c.knob[0])));
        const bool capture = step != lastStep && !first;
        const float blur = c.knob[1] * c.knob[1] * morph::pi;
        const int firstBin = binFor(120.0), lastBin = juce::jmin(numBins - 1, binFor(16000.0));

        // How far each band is above its own average right now: the rhythm
        constexpr int numBands = 12;
        float punch[2][numBands];
        for (int d = 0; d < 2; ++d)
        {
            float now[numBands] = {}, usual[numBands] = {};
            for (int k = firstBin; k < numBins; ++k)
            {
                const auto i = static_cast<size_t>(k);
                const float power = juce::square(magnitude(d)[k]);
                slow[d][i] += (power - slow[d][i]) * (first ? 1.0f : slowCoeff);
                const int band = bandOf(k, firstBin, numBands);
                now[band] += power;
                usual[band] += slow[d][i];
            }
            for (int b = 0; b < numBands; ++b)
                punch[d][b] = juce::jlimit(0.03f, 2.5f, (now[b] + tiny) / (usual[b] + tiny));
        }

        for (int d = 0; d < 2; ++d)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* s = spectrum(d, ch);
                const float frozen = c.influence(d);
                for (int k = firstBin; k < lastBin; ++k)
                {
                    const auto i = static_cast<size_t>(k);
                    const float now = std::atan2(s[2 * k + 1], s[2 * k]);
                    if (capture || first)
                    {
                        // Two frames in a row tell where in the bin each partial sits
                        held[d][ch][i] = std::hypot(s[2 * k], s[2 * k + 1]);
                        turn[d][ch][i] = first ? 0.5f * morph::pi * static_cast<float>(k & 3) : now - lastPhase[d][ch][i];
                        phase[d][ch][i] = now;
                    }
                    else
                        phase[d][ch][i] = std::remainder(phase[d][ch][i] + turn[d][ch][i] + blur * (random.nextFloat() * 2.0f - 1.0f), 2.0f * morph::pi);
                    lastPhase[d][ch][i] = now;

                    const float level = held[d][ch][i] * punch[1 - d][bandOf(k, firstBin, numBands)];
                    s[2 * k] += frozen * (level * std::cos(phase[d][ch][i]) - s[2 * k]);
                    s[2 * k + 1] += frozen * (level * std::sin(phase[d][ch][i]) - s[2 * k + 1]);
                }
            }
        if (!first)
            lastStep = step;
        first = false;
    }

    std::vector<float> held[2][2], phase[2][2], turn[2][2], lastPhase[2][2], slow[2];
    juce::Random random;
    int64 lastStep = 0;
    float slowCoeff = 0.0f;
    bool first = true;
};

//==============================================================================
/** Cross-synthesis: each deck keeps its own phases but takes the other's magnitudes, bin for bin. */
struct BodySwap : SpectralEffect
{
    BodySwap() : SpectralEffect({ "Body Swap", "Spectral", "Each deck wears the other's spectrum over its own bones, flickering in rhythm",
                                  { { "Flicker", 0.4f }, { "Whiten", 0.2f } } }) {}

    void processFrame(const MorphContext& c) override
    {
        // Flicker switches the swap on and off in sixteenths, from never to nearly always moving
        const auto step = morph::wrap(static_cast<int64>(std::floor(c.beat * 4.0)), 32);
        const bool rest = morph::pattern(step, 3) < 0.7f * c.knob[0];
        const int lastBin = juce::jmin(numBins - 1, binFor(20000.0));
        float usual[2] = { tiny, tiny };
        for (int deck = 0; deck < 2; ++deck)
        {
            for (int k = 1; k < lastBin; ++k)
                usual[deck] += juce::square(magnitude(deck)[k]);
            usual[deck] = std::sqrt(usual[deck] / static_cast<float>(lastBin)) + tiny;
        }
        for (int k = 1; k < lastBin; ++k)
        {
            const float a = magnitude(0)[k] + tiny, b = magnitude(1)[k] + tiny;
            const float toB = std::log(b / a);
            for (int deck = 0; deck < 2; ++deck)
            {
                const float swap = (rest ? 0.15f : 1.0f) * c.influence(deck);
                // Whitening evens out the borrowed spectrum, which brings its noise floor up to sing
                const float gain = std::exp(juce::jlimit(-7.0f, 7.0f, swap * (deck == 0 ? toB : -toB)))
                                 * std::pow((deck == 0 ? b / usual[1] : a / usual[0]), -0.7f * swap * c.knob[1]);
                for (int ch = 0; ch < 2; ++ch)
                {
                    spectrum(deck, ch)[2 * k] *= gain;
                    spectrum(deck, ch)[2 * k + 1] *= gain;
                }
            }
        }
    }
};
}

MorphEffectPtr makeWeave() { return std::make_unique<Weave>(); }
MorphEffectPtr makeStairs() { return std::make_unique<Stairs>(); }
MorphEffectPtr makeShatter() { return std::make_unique<Shatter>(); }
MorphEffectPtr makeFreeze() { return std::make_unique<Freeze>(); }
MorphEffectPtr makeBodySwap() { return std::make_unique<BodySwap>(); }
