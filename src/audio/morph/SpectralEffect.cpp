#include "SpectralEffect.h"

void SpectralEffect::prepare(double sampleRate)
{
    rate = sampleRate;
    fftSize = windowSizeFor(sampleRate);
    hop = fftSize / overlap;
    numBins = fftSize / 2 + 1;
    fft = std::make_unique<juce::dsp::FFT>(juce::roundToInt(std::log2(fftSize)));

    const auto size = static_cast<size_t>(fftSize);
    window.resize(size);
    for (int i = 0; i < fftSize; ++i)
        window[static_cast<size_t>(i)] = std::sin(morph::pi * static_cast<float>(i) / static_cast<float>(fftSize));
    work.assign(size * 2, 0.0f);
    logBin.assign(static_cast<size_t>(numBins), 0.0f);
    // Octaves above 60 Hz: everything lower is one band
    for (int k = 0; k < numBins; ++k)
        logBin[static_cast<size_t>(k)] = juce::jmax(0.0f, std::log2(static_cast<float>(k * rate / fftSize) / 60.0f + 1.0e-6f));
    for (int deck = 0; deck < 2; ++deck)
    {
        magnitudes[deck].assign(static_cast<size_t>(numBins), 0.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            spectra[deck][ch].assign(size * 2, 0.0f);
            output[deck][ch].assign(size, 0.0f);
        }
    }
    prepareFrames();
}

void SpectralEffect::reset()
{
    for (auto& deck : output)
        for (auto& ch : deck)
            std::fill(ch.begin(), ch.end(), 0.0f);
    ringPos = sinceFrame = 0;
    resetFrames();
}

void SpectralEffect::process(const MorphContext& c, const MorphOutput& out)
{
    for (int done = 0; done < c.numSamples;)
    {
        if (sinceFrame == 0)
        {
            // The window starts at the sample about to play and ends at the newest one recorded
            const auto start = c.time + done;
            for (int deck = 0; deck < 2; ++deck)
            {
                auto& m = magnitudes[deck];
                std::fill(m.begin(), m.end(), 0.0f);
                for (int ch = 0; ch < 2; ++ch)
                {
                    auto& s = spectra[deck][ch];
                    for (int i = 0; i < fftSize; ++i)
                        s[static_cast<size_t>(i)] = c.past.at(deck, ch, start + i) * window[static_cast<size_t>(i)];
                    std::fill(s.begin() + fftSize, s.end(), 0.0f);
                    fft->performRealOnlyForwardTransform(s.data(), true);
                    for (size_t k = 0; k < m.size(); ++k)
                        m[k] += s[2 * k] * s[2 * k] + s[2 * k + 1] * s[2 * k + 1];
                }
                for (auto& v : m)
                    v = std::sqrt(v);
            }

            auto frame = c;
            frame.beat = c.beatAt(done + fftSize / 2);
            processFrame(frame);

            constexpr float scale = 2.0f / static_cast<float>(overlap);
            for (int deck = 0; deck < 2; ++deck)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto& s = spectra[deck][ch];
                    std::copy(s.begin(), s.begin() + 2 * numBins, work.begin());
                    fft->performRealOnlyInverseTransform(work.data());
                    for (int i = 0; i < fftSize; ++i)
                        output[deck][ch][static_cast<size_t>((ringPos + i) % fftSize)] += work[static_cast<size_t>(i)] * window[static_cast<size_t>(i)] * scale;
                }
        }

        const int n = juce::jmin(c.numSamples - done, hop - sinceFrame);  // never crosses the ring's end
        for (int deck = 0; deck < 2; ++deck)
            for (int ch = 0; ch < 2; ++ch)
            {
                auto* ring = output[deck][ch].data() + ringPos;
                for (int i = 0; i < n; ++i)
                    out.channel[deck][ch][done + i] = ring[i];
                std::fill(ring, ring + n, 0.0f);
            }
        done += n;
        ringPos = (ringPos + n) % fftSize;
        sinceFrame = (sinceFrame + n) % hop;
    }
}
