#include "MorphEffects.h"
#include "SpectralEffect.h"
#include <algorithm>
#include <array>

using juce::int64;

namespace
{
//==============================================================================
/** Each deck bends the other's time (through-zero phase modulation) and multiplies its sound (ring modulation). */
struct Collide : MorphEffect
{
    Collide() : MorphEffect({ "Collide", "Modulation", "The decks modulate each other: one shakes the other's time and rings its sound",
                              { { "Shake", 0.4f }, { "Ring", 0.4f } } }) {}

    void prepare(double sampleRate) override
    {
        smooth = static_cast<float>(1.0 - std::exp(-2.0 * morph::pi * 700.0 / sampleRate));
        follow = static_cast<float>(1.0 - std::exp(-1.0 / (0.05 * sampleRate)));
    }
    void reset() override
    {
        for (int d = 0; d < 2; ++d)
            low[d] = level[d] = 0.0f;
    }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const auto depth = static_cast<float>(c.knob[0] * c.knob[0] * 0.006 * c.sampleRate);
        for (int i = 0; i < c.numSamples; ++i)
        {
            float shake[2], ring[2];
            for (int d = 0; d < 2; ++d)
            {
                const float v = c.past.mono(d, c.time + i);
                low[d] += (v - low[d]) * smooth;
                level[d] += (v * v - level[d]) * follow;
                const float scale = 1.0f / std::sqrt(level[d] + 1.0e-4f);
                shake[d] = juce::jlimit(-3.0f, 3.0f, low[d] * scale);
                ring[d] = juce::jlimit(-3.0f, 3.0f, v * scale);
            }
            for (int d = 0; d < 2; ++d)
            {
                const float amount = c.influence(d), wet = amount * c.knob[1];
                const double t = static_cast<double>(c.time + i) + static_cast<double>(amount * depth * shake[1 - d]);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float v = c.past.at(d, ch, t);
                    out.add(d, ch, i, v * (1.0f - wet + wet * 1.2f * ring[1 - d]));
                }
            }
        }
    }

    float smooth = 0.0f, follow = 0.0f, low[2] = {}, level[2] = {};
};

//==============================================================================
/**
 * Finds the strongest notes in each deck and tunes a set of ringing strings to them, then
 * hits those strings with the other deck. Drums from one play the harmony of the other.
 */
struct Resonate : MorphEffect
{
    Resonate() : MorphEffect({ "Resonate", "Modulation", "Strings tuned to one deck's notes, struck by the other deck",
                               { { "Ring", 0.5f }, { "Retune", 0.5f } } }) {}

    static constexpr int numStrings = 14;
    struct String { float re = 1.0f, im = 0.0f, gain = 0.0f, hz = 0.0f, x[2] = {}, y[2] = {}; };

    void prepare(double sampleRate) override
    {
        size = SpectralEffect::windowSizeFor(sampleRate);
        fft = std::make_unique<juce::dsp::FFT>(juce::roundToInt(std::log2(size)));
        work.assign(static_cast<size_t>(size) * 2, 0.0f);
        highPass = static_cast<float>(1.0 - std::exp(-2.0 * morph::pi * 200.0 / sampleRate));
    }
    void reset() override
    {
        for (auto& deck : strings)
            deck.fill({});
        lastStep[0] = lastStep[1] = std::numeric_limits<int64>::min();
        for (auto& deck : low)
            for (auto& v : deck)
                v = 0.0f;
    }

    void process(const MorphContext& c, const MorphOutput& out) override
    {
        const double beats = morph::choose({ 8.0, 4.0, 2.0, 1.0, 0.5 }, c.knob[1]);
        const float ring = morph::sweep(c.knob[0], 0.06f, 3.0f);
        for (int deck = 0; deck < 2; ++deck)
        {
            // Half a step apart, so the two analyses never land in the same block
            const auto step = static_cast<int64>(std::floor(c.beat / beats + 0.5 * deck));
            if (step != lastStep[deck])
            {
                lastStep[deck] = step;
                tune(c, deck);
                break;
            }
        }

        const float decay = std::exp(-1.0f / (ring * static_cast<float>(c.sampleRate)));
        // Longer strings collect more energy
        const float drive = 6.0f * std::sqrt(1.0f - decay) * std::sqrt(44100.0f / static_cast<float>(c.sampleRate)) * 0.2f;
        for (int deck = 0; deck < 2; ++deck)
        {
            const float amount = c.influence(deck);
            for (int ch = 0; ch < 2; ++ch)
            {
                float hit[64], sum[64] = {};
                jassert(c.numSamples <= 64);
                for (int i = 0; i < c.numSamples; ++i)
                {
                    const float v = c.past.at(deck, ch, c.time + i);
                    low[deck][ch] += (v - low[deck][ch]) * highPass;
                    hit[i] = (v - low[deck][ch]) * drive;
                }
                for (auto& s : strings[1 - deck])
                {
                    if (s.gain <= 0.0f)
                        continue;
                    const float re = s.re * decay, im = s.im * decay;
                    float x = s.x[ch], y = s.y[ch];
                    for (int i = 0; i < c.numSamples; ++i)
                    {
                        // A decaying spinning point can be retuned at any moment without blowing up
                        const float next = x * re - y * im + hit[i] * s.gain;
                        y = x * im + y * re;
                        x = next;
                        sum[i] += y;
                    }
                    s.x[ch] = x;
                    s.y[ch] = y;
                }
                for (int i = 0; i < c.numSamples; ++i)
                {
                    const float dry = c.past.at(deck, ch, c.time + i);
                    out.add(deck, ch, i, dry + amount * (0.25f * dry + sum[i] - dry));
                }
            }
        }
    }

    void tune(const MorphContext& c, int deck)
    {
        const auto start = c.past.getNow() - size;
        for (int i = 0; i < size; ++i)
            work[static_cast<size_t>(i)] = c.past.mono(deck, start + i) * (0.5f - 0.5f * std::cos(2.0f * morph::pi * static_cast<float>(i) / static_cast<float>(size)));
        std::fill(work.begin() + size, work.end(), 0.0f);
        fft->performFrequencyOnlyForwardTransform(work.data(), true);

        struct Peak { float hz = 0.0f, level = 0.0f; };
        std::array<Peak, numStrings> best {};
        const float binHz = static_cast<float>(c.sampleRate) / static_cast<float>(size);
        const int from = juce::jmax(2, juce::roundToInt(180.0f / binHz)), to = juce::jmin(size / 2 - 2, juce::roundToInt(6000.0f / binHz));
        for (int k = from; k < to; ++k)
        {
            const float l = work[static_cast<size_t>(k) - 1], m = work[static_cast<size_t>(k)], r = work[static_cast<size_t>(k) + 1];
            // Higher partials are quieter but matter as much
            const float level = m * std::sqrt(static_cast<float>(k));
            if (m <= l || m < r || level <= best.back().level)
                continue;
            const float offset = 0.5f * (l - r) / juce::jmin(-1.0e-9f, l - 2.0f * m + r);
            best.back() = { (static_cast<float>(k) + juce::jlimit(-0.5f, 0.5f, offset)) * binHz, level };
            for (size_t p = best.size() - 1; p > 0 && best[p].level > best[p - 1].level; --p)
                std::swap(best[p], best[p - 1]);
        }
        if (best[0].level < 0.01f)
            return;  // too quiet to hear notes in, so keep the old tuning
        for (size_t p = 0; p < best.size(); ++p)
        {
            auto& s = strings[deck][p];
            s.hz = best[p].hz;
            const float w = 2.0f * morph::pi * s.hz / static_cast<float>(c.sampleRate);
            s.re = std::cos(w);
            s.im = std::sin(w);
            s.gain = best[p].level > 0.0f ? std::sqrt(best[p].level / best[0].level) : 0.0f;
        }
    }

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> work;
    std::array<String, numStrings> strings[2];
    int64 lastStep[2] = {};
    int size = 0;
    float highPass = 0.0f, low[2][2] = {};
};
}

MorphEffectPtr makeCollide() { return std::make_unique<Collide>(); }
MorphEffectPtr makeResonate() { return std::make_unique<Resonate>(); }
