#include "MorphEffects.h"
#include "SpectralEffect.h"
#include <algorithm>
#include <array>

namespace
{
constexpr float tiny = 1.0e-9f;
constexpr float pi = morph::pi;

//==============================================================================
/**
 * Both decks' smoothed spectra are pulled to their geometric interpolation at the
 * crossfader position. Because this happens every ~12 ms it carries rhythm as well as
 * tone. The two are limited separately, so tracks with very different tone still trade rhythm.
 */
struct Shape : SpectralEffect
{
    Shape() : SpectralEffect({ "Shape", "Blend", "Each deck takes on the other's tone and movement",
                               { { "Tone", 0.5f }, { "Movement", 0.5f } } }) {}
    bool isCleanAtEnds() const override { return true; }

    void prepareFrames() override
    {
        for (int d = 0; d < 2; ++d)
            for (auto* v : { &envelope[d], &slowEnvelope[d] })
                v->assign(static_cast<size_t>(numBins), 0.0f);
        prefix.assign(static_cast<size_t>(numBins) + 1, 0.0f);
        slowCoeff = frameCoeff(0.15);
    }
    void resetFrames() override { first = true; }

    void processFrame(const MorphContext& c) override
    {
        for (int d = 0; d < 2; ++d)
        {
            // Smoothed power, about a third of an octave wide
            double total = 0.0;
            for (int k = 0; k < numBins; ++k)
            {
                total += juce::square(magnitude(d)[k]);
                prefix[static_cast<size_t>(k) + 1] = static_cast<float>(total);
            }
            for (int k = 0; k < numBins; ++k)
            {
                const int half = juce::jmax(1, k / 8);
                const int lo = juce::jmax(0, k - half), hi = juce::jmin(numBins, k + half + 1);
                const auto i = static_cast<size_t>(k);
                envelope[d][i] = juce::jmax(0.0f, prefix[static_cast<size_t>(hi)] - prefix[static_cast<size_t>(lo)]) / static_cast<float>(hi - lo);
                slowEnvelope[d][i] += (envelope[d][i] - slowEnvelope[d][i]) * (first ? 1.0f : slowCoeff);
            }
        }
        first = false;

        const float toneAmount = 2.0f * c.knob[0], moveAmount = 2.0f * c.knob[1];
        for (size_t i = 0; i < static_cast<size_t>(numBins); ++i)
        {
            // How the decks' tone differs, and how each is moving around it right now. Limited
            // to about 15 dB each, so silence in one deck thins the other instead of gating it.
            const float tone = std::log((slowEnvelope[1][i] + tiny) / (slowEnvelope[0][i] + tiny));
            const float now = std::log((envelope[1][i] + tiny) / (envelope[0][i] + tiny));
            const float logRatio = toneAmount * juce::jlimit(-3.5f, 3.5f, tone) + moveAmount * juce::jlimit(-3.5f, 3.5f, now - tone);
            const float gains[2] = { std::exp(0.5f * c.position * logRatio), std::exp(-0.5f * (1.0f - c.position) * logRatio) };
            for (int d = 0; d < 2; ++d)
                for (int ch = 0; ch < 2; ++ch)
                {
                    spectrum(d, ch)[2 * i] *= gains[d];
                    spectrum(d, ch)[2 * i + 1] *= gains[d];
                }
        }
    }

    std::vector<float> envelope[2], slowEnvelope[2], prefix;
    float slowCoeff = 0.0f;
    bool first = true;
};

//==============================================================================
/**
 * Spectral peaks of the sustained part are matched between the decks by 1-D optimal
 * transport within each octave, and moved along a log frequency line. Percussion and
 * everything outside 150 Hz - 8 kHz stay put.
 */
struct Glide : SpectralEffect
{
    Glide() : SpectralEffect({ "Glide", "Blend", "Sustained tones slide towards the other deck's",
                               { { "Travel", 0.5f }, { "Lag", 0.4f } } }) {}
    bool isCleanAtEnds() const override { return true; }

    static constexpr int historyLength = 11;    // frames, ~130 ms: what counts as sustained
    static constexpr int medianWidth = 17;      // bins: what counts as broadband
    struct Peak { int centre, start, end; float mass; };
    struct Deck
    {
        std::vector<float> slowMagnitude, sustained, history, shift, nextShift, phase, nextPhase;
        std::vector<Peak> peaks;
        int numPeaks = 0;
    };

    void prepareFrames() override
    {
        firstBin = juce::jmax(3, binFor(150.0));
        endBin = juce::jmin(numBins - 2, binFor(8000.0));
        const auto bins = static_cast<size_t>(numBins);
        for (auto& d : decks)
        {
            for (auto* v : { &d.slowMagnitude, &d.sustained, &d.shift, &d.nextShift, &d.phase, &d.nextPhase })
                v->assign(bins, 0.0f);
            d.history.assign(bins * historyLength, 0.0f);
            d.peaks.assign(bins, Peak{});
        }
        moved.assign(bins * 2, 0.0f);
        slowCoeff = frameCoeff(0.15);
    }

    void resetFrames() override
    {
        for (auto& d : decks)
        {
            for (auto* v : { &d.slowMagnitude, &d.history, &d.shift, &d.phase })
                std::fill(v->begin(), v->end(), 0.0f);
            d.numPeaks = 0;
        }
        historyRow = 0;
    }

    void processFrame(const MorphContext& c) override
    {
        shiftCoeff = frameCoeff(morph::sweep(c.knob[1], 0.03f, 1.6f));
        for (int d = 0; d < 2; ++d)
        {
            const auto* m = magnitude(d);
            std::copy(m, m + numBins, decks[d].history.begin() + historyRow * numBins);
            for (int k = 0; k < numBins; ++k)
                decks[d].slowMagnitude[static_cast<size_t>(k)] += (m[k] - decks[d].slowMagnitude[static_cast<size_t>(k)]) * slowCoeff;
            findSustained(decks[d], m);
            findPeaks(decks[d]);
        }
        historyRow = (historyRow + 1) % historyLength;
        matchPeaks();
        // Past the middle of the knob, tones overshoot each other and cross
        const float travel = 2.0f * c.knob[0];
        movePeaks(0, travel * c.position);
        movePeaks(1, travel * (1.0f - c.position));
    }

    void findSustained(Deck& d, const float* now)
    {
        // Median filtering: steady over time is tonal, spread over frequency is percussive
        std::array<float, historyLength> overTime;
        std::array<float, medianWidth> overFrequency;
        for (int k = firstBin; k < endBin; ++k)
        {
            for (int r = 0; r < historyLength; ++r)
                overTime[static_cast<size_t>(r)] = d.history[static_cast<size_t>(r * numBins + k)];
            for (int w = 0; w < medianWidth; ++w)
                overFrequency[static_cast<size_t>(w)] = now[juce::jlimit(0, numBins - 1, k + w - medianWidth / 2)];
            std::nth_element(overTime.begin(), overTime.begin() + historyLength / 2, overTime.end());
            std::nth_element(overFrequency.begin(), overFrequency.begin() + medianWidth / 2, overFrequency.end());
            const float t = juce::square(overTime[historyLength / 2]), f = juce::square(overFrequency[medianWidth / 2]);
            d.sustained[static_cast<size_t>(k)] = t / (t + f + tiny);
        }
    }

    void findPeaks(Deck& d)
    {
        const auto& m = d.slowMagnitude;
        d.numPeaks = 0;
        for (int k = firstBin; k < endBin; ++k)
        {
            const auto i = static_cast<size_t>(k);
            if (m[i] > m[i - 1] && m[i] >= m[i + 1] && m[i] > m[i - 2] && m[i] >= m[i + 2])
                d.peaks[static_cast<size_t>(d.numPeaks++)] = { k, k, k + 1, 0.0f };
        }

        // Each peak owns the bins down to the lowest point between it and its neighbours
        int start = firstBin;
        for (int p = 0; p < d.numPeaks; ++p)
        {
            auto& peak = d.peaks[static_cast<size_t>(p)];
            int end = endBin;
            if (p + 1 < d.numPeaks)
                end = static_cast<int>(std::min_element(m.begin() + peak.centre, m.begin() + d.peaks[static_cast<size_t>(p + 1)].centre) - m.begin());
            end = juce::jmax(end, peak.centre + 1);
            peak.start = start;
            peak.end = end;
            for (int k = start; k < end; ++k)
                peak.mass += juce::square(m[static_cast<size_t>(k)]) * d.sustained[static_cast<size_t>(k)];
            start = end;
        }
    }

    void matchPeaks()
    {
        for (auto& d : decks)
            std::fill(d.nextShift.begin(), d.nextShift.end(), 0.0f);

        // In one dimension optimal transport is just walking both mass distributions in
        // order. Doing it octave by octave keeps every move under an octave.
        int ia = 0, ib = 0;
        for (int bandStart = firstBin; bandStart < endBin; bandStart *= 2)
        {
            const int bandEnd = bandStart * 2;
            auto& a = decks[0];
            auto& b = decks[1];
            int endA = ia, endB = ib;
            float massA = 0.0f, massB = 0.0f;
            while (endA < a.numPeaks && a.peaks[static_cast<size_t>(endA)].centre < bandEnd) massA += a.peaks[static_cast<size_t>(endA++)].mass;
            while (endB < b.numPeaks && b.peaks[static_cast<size_t>(endB)].centre < bandEnd) massB += b.peaks[static_cast<size_t>(endB++)].mass;

            if (massA > tiny && massB > tiny)
            {
                const auto fraction = [](const Deck& d, int i, float total) { return d.peaks[static_cast<size_t>(i)].mass / total; };
                int i = ia, j = ib;
                float leftA = fraction(a, i, massA), leftB = fraction(b, j, massB), bestA = 0.0f, bestB = 0.0f;

                // A peak heads for the partner it shares the most mass with
                while (i < endA && j < endB)
                {
                    const float shared = juce::jmin(leftA, leftB);
                    const int ca = a.peaks[static_cast<size_t>(i)].centre, cb = b.peaks[static_cast<size_t>(j)].centre;
                    if (shared > bestA) { bestA = shared; a.nextShift[static_cast<size_t>(ca)] = static_cast<float>(cb); }
                    if (shared > bestB) { bestB = shared; b.nextShift[static_cast<size_t>(cb)] = static_cast<float>(ca); }

                    if (leftA <= leftB)
                    {
                        leftB -= leftA;
                        bestA = 0.0f;
                        if (++i < endA) leftA = fraction(a, i, massA);
                    }
                    else
                    {
                        leftA -= leftB;
                        bestB = 0.0f;
                        if (++j < endB) leftB = fraction(b, j, massB);
                    }
                }
            }
            ia = endA;
            ib = endB;
        }
    }

    void movePeaks(int deck, float travel)
    {
        auto& d = decks[deck];
        std::fill(d.nextPhase.begin(), d.nextPhase.end(), 0.0f);

        // Remember where each peak wants to go in octaves, smoothed so a new match is a slide, not a jump
        for (int p = 0; p < d.numPeaks; ++p)
        {
            const auto& peak = d.peaks[static_cast<size_t>(p)];
            const auto c = static_cast<size_t>(peak.centre);
            const float partner = d.nextShift[c];
            const float octaves = partner > 0.0f ? std::log2(partner / static_cast<float>(peak.centre)) : 0.0f;
            const float smoothed = d.shift[c] + (octaves - d.shift[c]) * shiftCoeff;
            std::fill(d.nextShift.begin() + peak.start, d.nextShift.begin() + peak.end, smoothed);
        }
        std::swap(d.shift, d.nextShift);

        // Take the sustained part of every moving peak out of the spectrum and put it back shifted
        auto* out = moved.data();
        for (int ch = 0; ch < 2; ++ch)
        {
            auto* s = spectrum(deck, ch);
            std::fill(moved.begin(), moved.end(), 0.0f);
            for (int p = 0; p < d.numPeaks; ++p)
            {
                const auto& peak = d.peaks[static_cast<size_t>(p)];
                const auto c = static_cast<size_t>(peak.centre);
                const float bins = static_cast<float>(peak.centre) * (std::exp2(d.shift[c] * travel) - 1.0f);

                // Each hop the moved tone gains this much phase on the original. At rest it eases back to none.
                float phase = std::remainder(d.phase[c] + 2.0f * pi * bins / static_cast<float>(overlap), 2.0f * pi);
                if (travel <= 0.0f)
                    phase *= 0.8f;
                if (std::abs(phase) < 1.0e-3f && travel <= 0.0f)
                    phase = 0.0f;
                std::fill(d.nextPhase.begin() + peak.start, d.nextPhase.begin() + peak.end, phase);
                if (phase == 0.0f && bins == 0.0f)
                    continue;

                const int whole = juce::roundToInt(bins);
                const float sign = (whole & 1) != 0 ? -1.0f : 1.0f;  // keeps phase anchored mid-window
                const float re = sign * std::cos(phase), im = sign * std::sin(phase);
                for (int k = peak.start; k < peak.end; ++k)
                {
                    const float mask = d.sustained[static_cast<size_t>(k)];
                    const float x = s[2 * k] * mask, y = s[2 * k + 1] * mask;
                    s[2 * k] -= x;
                    s[2 * k + 1] -= y;
                    const int target = k + whole;
                    if (target > 0 && target < numBins - 1)
                    {
                        out[2 * target] += x * re - y * im;
                        out[2 * target + 1] += x * im + y * re;
                    }
                }
            }
            juce::FloatVectorOperations::add(s, out, 2 * numBins);
        }
        std::swap(d.phase, d.nextPhase);
    }

    Deck decks[2];
    std::vector<float> moved;
    int firstBin = 0, endBin = 0, historyRow = 0;
    float slowCoeff = 0.0f, shiftCoeff = 0.0f;
};
}

MorphEffectPtr makeShape() { return std::make_unique<Shape>(); }
MorphEffectPtr makeGlide() { return std::make_unique<Glide>(); }
