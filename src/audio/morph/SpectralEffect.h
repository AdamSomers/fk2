#pragma once

#include "MorphEffect.h"

//==============================================================================
/**
 * SpectralEffect - base for effects that work on both decks' spectra
 *
 * Calls processFrame() about every 12 ms with ~46 ms windows of both decks. Whatever it
 * leaves in the spectra comes out as that deck. Leaving them alone gives the input back.
 */
class SpectralEffect : public MorphEffect
{
public:
    static int windowSizeFor(double sampleRate)
    {
        return 1 << (sampleRate <= 50000.0 ? 11 : sampleRate <= 100000.0 ? 12 : 13);
    }

    using MorphEffect::MorphEffect;
    void prepare(double sampleRate) override;
    void reset() override;
    void process(const MorphContext&, const MorphOutput&) final;
    int getWarmUp() const override { return fftSize; }

protected:
    static constexpr int overlap = 4;

    /** The context's beat is the one in the middle of the window. */
    virtual void processFrame(const MorphContext&) = 0;
    virtual void prepareFrames() {}
    virtual void resetFrames() {}

    /** Interleaved real and imaginary parts, numBins of them. */
    float* spectrum(int deck, int ch) { return spectra[deck][ch].data(); }
    /** Magnitude over both channels, before the effect touched anything. */
    const float* magnitude(int deck) const { return magnitudes[deck].data(); }

    int binFor(double hz) const { return juce::jlimit(1, numBins - 1, juce::roundToInt(hz * fftSize / rate)); }
    float frameCoeff(double seconds) const { return static_cast<float>(1.0 - std::exp(-hop / (seconds * rate))); }
    /** Splits the bins into bands of equal width in octaves. Returns the band of each bin from firstBin up. */
    int bandOf(int bin, int firstBin, int numBands) const
    {
        return bin < firstBin ? 0 : juce::jmin(numBands - 1, static_cast<int>(static_cast<float>(numBands)
                                               * logBin[static_cast<size_t>(bin)] / logBin[static_cast<size_t>(numBins - 1)]));
    }

    int fftSize = 0, hop = 0, numBins = 0;
    double rate = 44100.0;

private:
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work, spectra[2][2], output[2][2], magnitudes[2], logBin;
    int ringPos = 0, sinceFrame = 0;
};
