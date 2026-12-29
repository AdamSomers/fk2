#include "MorphProcessor.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr float pi = juce::MathConstants<float>::pi;
constexpr float tiny = 1.0e-9f;

float approach(float current, float target, float coeff)
{
    const float next = current + (target - current) * coeff;
    return std::abs(target - next) < 1.0e-4f ? target : next;
}
}

//==============================================================================
void MorphProcessor::prepare(double sampleRate)
{
    // Keep the window near 45 ms whatever the device rate
    const int order = sampleRate <= 50000.0 ? 11 : sampleRate <= 100000.0 ? 12 : 13;
    fft = std::make_unique<juce::dsp::FFT>(order);
    fftSize = 1 << order;
    hop = fftSize / overlap;
    numBins = fftSize / 2 + 1;
    firstGlideBin = juce::jmax(3, juce::roundToInt(150.0 * fftSize / sampleRate));
    endGlideBin = juce::jmin(numBins - 2, juce::roundToInt(8000.0 * fftSize / sampleRate));

    const auto size = static_cast<size_t>(fftSize);
    const auto bins = static_cast<size_t>(numBins);

    window.resize(size);
    for (int i = 0; i < fftSize; ++i)
        window[static_cast<size_t>(i)] = std::sin(pi * static_cast<float>(i) / static_cast<float>(fftSize));
    work.assign(size * 2, 0.0f);
    moved.assign(size * 2, 0.0f);
    prefix.assign(bins + 1, 0.0f);

    for (auto& d : decks)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            d.input[ch].assign(size, 0.0f);
            d.output[ch].assign(size, 0.0f);
            d.spectrum[ch].assign(size * 2, 0.0f);
        }
        for (auto* v : { &d.power, &d.envelope, &d.slowEnvelope, &d.slowMagnitude, &d.sustained,
                         &d.shift, &d.nextShift, &d.phase, &d.nextPhase })
            v->assign(bins, 0.0f);
        d.history.assign(bins * historyLength, 0.0f);
        d.peaks.assign(bins, Peak{});
    }

    const auto coeffFor = [&](double seconds) { return static_cast<float>(1.0 - std::exp(-hop / (seconds * sampleRate))); };
    modeCoeff = coeffFor(0.05);
    positionCoeff = coeffFor(0.015);
    slowCoeff = coeffFor(0.15);
    reset();
}

void MorphProcessor::reset()
{
    for (auto& d : decks)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill(d.input[ch].begin(), d.input[ch].end(), 0.0f);
            std::fill(d.output[ch].begin(), d.output[ch].end(), 0.0f);
        }
        for (auto* v : { &d.slowEnvelope, &d.slowMagnitude, &d.history, &d.shift, &d.phase })
            std::fill(v->begin(), v->end(), 0.0f);
        d.numPeaks = 0;
        d.presence = 0.0f;
    }
    ringPos = sinceFrame = historyRow = 0;
    shapeAmount = glideAmount = 0.0f;
    slowFadePower = slowMorphPower = 0.0f;
    positionKnown = false;
}

//==============================================================================
void MorphProcessor::process(juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int numSamples,
                             MorphMode mode, float position, bool aAudible, bool bAudible)
{
    juce::AudioBuffer<float>* buffers[2] = { &a, &b };

    for (int done = 0; done < numSamples;)
    {
        const int n = juce::jmin(numSamples - done, hop - sinceFrame);  // never crosses the ring's end

        for (int deck = 0; deck < 2; ++deck)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* io = buffers[deck]->getWritePointer(ch, done);
                auto* in = decks[deck].input[ch].data() + ringPos;
                auto* out = decks[deck].output[ch].data() + ringPos;
                for (int i = 0; i < n; ++i)
                {
                    // One bad sample in a float file would otherwise stay in the filters for good
                    in[i] = std::isfinite(io[i]) ? juce::jlimit(-8.0f, 8.0f, io[i]) : 0.0f;
                    io[i] = out[i];
                    out[i] = 0.0f;
                }
            }

        done += n;
        ringPos = (ringPos + n) % fftSize;
        sinceFrame += n;
        if (sinceFrame == hop)
        {
            sinceFrame = 0;
            processFrame(mode, position, aAudible, bAudible);
        }
    }
}

void MorphProcessor::processFrame(MorphMode mode, float position, bool aAudible, bool bAudible)
{
    // The first frames after a reset come before anything is heard, so start in place
    smoothedPosition = positionKnown ? approach(smoothedPosition, position, positionCoeff) : position;
    shapeAmount = positionKnown ? approach(shapeAmount, mode == MorphMode::shape ? 1.0f : 0.0f, modeCoeff)
                                : (mode == MorphMode::shape ? 1.0f : 0.0f);
    glideAmount = positionKnown ? approach(glideAmount, mode == MorphMode::glide ? 1.0f : 0.0f, modeCoeff)
                                : (mode == MorphMode::glide ? 1.0f : 0.0f);
    positionKnown = true;

    analyse(decks[0], aAudible);
    analyse(decks[1], bAudible);
    historyRow = (historyRow + 1) % historyLength;

    const float bothPresent = juce::jmin(decks[0].presence, decks[1].presence);
    if (glideAmount > 0.0f)
        applyGlide(glideAmount * bothPresent);
    if (shapeAmount > 0.0f)
        applyShape(shapeAmount * bothPresent);

    synthesise(decks[0]);
    synthesise(decks[1]);
}

//==============================================================================
void MorphProcessor::analyse(Deck& d, bool audible)
{
    std::fill(d.power.begin(), d.power.end(), 0.0f);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& s = d.spectrum[ch];
        for (int i = 0; i < fftSize; ++i)
            s[static_cast<size_t>(i)] = d.input[ch][static_cast<size_t>((ringPos + i) % fftSize)] * window[static_cast<size_t>(i)];
        std::fill(s.begin() + fftSize, s.end(), 0.0f);
        fft->performRealOnlyForwardTransform(s.data(), true);
        for (size_t k = 0; k < static_cast<size_t>(numBins); ++k)
            d.power[k] += s[2 * k] * s[2 * k] + s[2 * k + 1] * s[2 * k + 1];
    }

    // Smoothed power, about a third of an octave wide
    double total = 0.0;
    auto* row = d.history.data() + static_cast<size_t>(historyRow) * static_cast<size_t>(numBins);
    for (size_t k = 0; k < static_cast<size_t>(numBins); ++k)
    {
        total += d.power[k];
        prefix[k + 1] = static_cast<float>(total);
        const float magnitude = std::sqrt(d.power[k]);
        row[k] = magnitude;
        d.slowMagnitude[k] += (magnitude - d.slowMagnitude[k]) * slowCoeff;
    }
    for (int k = 0; k < numBins; ++k)
    {
        const int half = juce::jmax(1, k / 8);
        const int lo = juce::jmax(0, k - half), hi = juce::jmin(numBins, k + half + 1);
        d.envelope[static_cast<size_t>(k)] =
            juce::jmax(0.0f, prefix[static_cast<size_t>(hi)] - prefix[static_cast<size_t>(lo)]) / static_cast<float>(hi - lo);
        d.slowEnvelope[static_cast<size_t>(k)] += (d.envelope[static_cast<size_t>(k)] - d.slowEnvelope[static_cast<size_t>(k)]) * slowCoeff;
    }

    // About -60 dBFS: below that the deck is stopped or in a silent break
    const bool present = audible && total > 1.0e-6 * fftSize * fftSize * 0.25;
    d.presence = approach(d.presence, present ? 1.0f : 0.0f, slowCoeff);
}

//==============================================================================
void MorphProcessor::applyShape(float amount)
{
    const float towardsB = smoothedPosition;
    const float fadeA = juce::square(std::cos(towardsB * pi * 0.5f));
    const float fadeB = juce::square(std::sin(towardsB * pi * 0.5f));
    float fadePower = 0.0f, morphPower = 0.0f;

    for (int k = 0; k < numBins; ++k)
    {
        const auto i = static_cast<size_t>(k);
        // How the decks' tone differs, and how each is moving around it right now. Limited
        // to about 15 dB each, so silence in one deck thins the other instead of gating it.
        const auto& da = decks[0];
        const auto& db = decks[1];
        const float tone = std::log((db.slowEnvelope[i] + tiny) / (da.slowEnvelope[i] + tiny));
        const float now = std::log((db.envelope[i] + tiny) / (da.envelope[i] + tiny));
        const float logRatio = juce::jlimit(-3.5f, 3.5f, tone) + juce::jlimit(-3.5f, 3.5f, now - tone);
        const float gainA = std::exp(0.5f * amount * towardsB * logRatio);
        const float gainB = std::exp(-0.5f * amount * (1.0f - towardsB) * logRatio);

        const float a = fadeA * decks[0].power[i], b = fadeB * decks[1].power[i];
        fadePower += a + b;
        morphPower += a * gainA * gainA + b * gainB * gainB;

        for (int ch = 0; ch < 2; ++ch)
        {
            decks[0].spectrum[ch][2 * i] *= gainA;
            decks[0].spectrum[ch][2 * i + 1] *= gainA;
            decks[1].spectrum[ch][2 * i] *= gainB;
            decks[1].spectrum[ch][2 * i + 1] *= gainB;
        }
    }

    // The geometric middle is quieter than the plain fade; slowly make up the
    // difference, but only by 3 dB because the peaks come up with it
    slowFadePower += (fadePower - slowFadePower) * slowCoeff;
    slowMorphPower += (morphPower - slowMorphPower) * slowCoeff;
    const float makeup = juce::jlimit(1.0f, 1.41f, std::sqrt((slowFadePower + tiny) / (slowMorphPower + tiny)));
    // Fades out at both ends, where the audible deck has to come through untouched
    const float gain = 1.0f + (makeup - 1.0f) * juce::jmin(1.0f, 8.0f * juce::jmin(towardsB, 1.0f - towardsB));
    for (auto& d : decks)
        for (auto& s : d.spectrum)
            juce::FloatVectorOperations::multiply(s.data(), gain, 2 * numBins);
}

//==============================================================================
void MorphProcessor::applyGlide(float amount)
{
    for (auto& d : decks)
    {
        findSustained(d);
        findPeaks(d);
    }
    matchPeaks();
    movePeaks(decks[0], amount * smoothedPosition);
    movePeaks(decks[1], amount * (1.0f - smoothedPosition));
}

void MorphProcessor::findSustained(Deck& d)
{
    // Median filtering: steady over time is tonal, spread over frequency is percussive
    const auto newest = static_cast<size_t>((historyRow + historyLength - 1) % historyLength);
    const auto* now = d.history.data() + newest * static_cast<size_t>(numBins);
    std::array<float, historyLength> overTime;
    std::array<float, medianWidth> overFrequency;

    for (int k = firstGlideBin; k < endGlideBin; ++k)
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

void MorphProcessor::findPeaks(Deck& d)
{
    const auto& m = d.slowMagnitude;
    d.numPeaks = 0;
    for (int k = firstGlideBin; k < endGlideBin; ++k)
    {
        const auto i = static_cast<size_t>(k);
        if (m[i] > m[i - 1] && m[i] >= m[i + 1] && m[i] > m[i - 2] && m[i] >= m[i + 2])
            d.peaks[static_cast<size_t>(d.numPeaks++)] = { k, k, k + 1, 0.0f };
    }

    // Each peak owns the bins down to the lowest point between it and its neighbours
    int start = firstGlideBin;
    for (int p = 0; p < d.numPeaks; ++p)
    {
        auto& peak = d.peaks[static_cast<size_t>(p)];
        int end = endGlideBin;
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

void MorphProcessor::matchPeaks()
{
    for (auto& d : decks)
        std::fill(d.nextShift.begin(), d.nextShift.end(), 0.0f);

    // In one dimension optimal transport is just walking both mass distributions in
    // order. Doing it octave by octave keeps every move under an octave.
    int ia = 0, ib = 0;
    for (int bandStart = firstGlideBin; bandStart < endGlideBin; bandStart *= 2)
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

void MorphProcessor::movePeaks(Deck& d, float travel)
{
    float* spectra[2] = { d.spectrum[0].data(), d.spectrum[1].data() };
    std::fill(d.nextPhase.begin(), d.nextPhase.end(), 0.0f);

    // Remember where each peak wants to go in octaves, smoothed so a new match is a slide, not a jump
    for (int p = 0; p < d.numPeaks; ++p)
    {
        const auto& peak = d.peaks[static_cast<size_t>(p)];
        const auto c = static_cast<size_t>(peak.centre);
        const float partner = d.nextShift[c];
        const float octaves = partner > 0.0f ? std::log2(partner / static_cast<float>(peak.centre)) : 0.0f;
        const float smoothed = d.shift[c] + (octaves - d.shift[c]) * slowCoeff;
        std::fill(d.nextShift.begin() + peak.start, d.nextShift.begin() + peak.end, smoothed);
    }
    std::swap(d.shift, d.nextShift);

    // Take the sustained part of every moving peak out of the spectrum and put it back shifted
    auto* out = moved.data();
    for (int ch = 0; ch < 2; ++ch)
    {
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
            auto* s = spectra[ch];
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
        juce::FloatVectorOperations::add(spectra[ch], out, 2 * numBins);
    }
    std::swap(d.phase, d.nextPhase);
}

//==============================================================================
void MorphProcessor::synthesise(Deck& d)
{
    const float scale = 2.0f / static_cast<float>(overlap);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& s = d.spectrum[ch];
        std::copy(s.begin(), s.begin() + 2 * numBins, work.begin());
        fft->performRealOnlyInverseTransform(work.data());
        for (int i = 0; i < fftSize; ++i)
            d.output[ch][static_cast<size_t>((ringPos + i) % fftSize)] += work[static_cast<size_t>(i)] * window[static_cast<size_t>(i)] * scale;
    }
}
