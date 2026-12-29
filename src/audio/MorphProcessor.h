#pragma once

#include <JuceHeader.h>
#include <vector>

/** What the crossfader does between its two ends. */
enum class MorphMode
{
    fade,   // only the levels change
    shape,  // each deck takes on the other's tone and movement
    glide   // sustained tones also slide towards the other deck's tones
};

//==============================================================================
/**
 * MorphProcessor - spectral morph between two decks
 *
 * Takes both decks before gain and hands both back, reshaped, so volume, mute,
 * crossfader and metering stay in the time domain and respond at once.
 *
 * shape: per frame, both decks' smoothed spectra are pulled to their geometric
 *        interpolation at the crossfader position. Because this happens every
 *        ~12 ms it carries rhythm as well as tone. The two are limited separately,
 *        so tracks with very different tone still trade rhythm.
 * glide: spectral peaks of the sustained part are matched between the decks by
 *        1-D optimal transport within each octave, and moved along a log
 *        frequency line. Percussion and everything outside 150 Hz - 8 kHz stay put.
 *
 * At either end of the crossfader the audible deck comes out unchanged. With a
 * silent deck both modes fall back to a plain fade.
 *
 * Output is delayed by getLatency() samples; AudioEngine hides that by rendering
 * the decks ahead. process() never allocates or locks.
 */
class MorphProcessor
{
public:
    void prepare(double sampleRate);
    void reset();
    int getLatency() const { return fftSize; }

    /** position is 0 at deck A and 1 at deck B. A deck that isn't audible doesn't shape the other. */
    void process(juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int numSamples,
                 MorphMode mode, float position, bool aAudible, bool bAudible);

private:
    static constexpr int overlap = 4;
    static constexpr int historyLength = 11;    // frames, ~130 ms: what counts as sustained
    static constexpr int medianWidth = 17;      // bins: what counts as broadband

    struct Peak { int centre, start, end; float mass; };

    struct Deck
    {
        std::vector<float> input[2], output[2];        // rings, fftSize long
        std::vector<float> spectrum[2];                // interleaved complex
        std::vector<float> power, envelope, slowEnvelope, slowMagnitude, sustained;
        std::vector<float> history;                    // historyLength rows of magnitudes
        std::vector<float> shift, nextShift, phase, nextPhase;
        std::vector<Peak> peaks;
        int numPeaks = 0;
        float presence = 0.0f;
    };

    void processFrame(MorphMode mode, float position, bool aAudible, bool bAudible);
    void analyse(Deck&, bool audible);
    void applyShape(float amount);
    void applyGlide(float amount);
    void findSustained(Deck&);
    void findPeaks(Deck&);
    void matchPeaks();
    void movePeaks(Deck&, float travel);
    void synthesise(Deck&);

    std::unique_ptr<juce::dsp::FFT> fft;
    int fftSize = 0, hop = 0, numBins = 0, firstGlideBin = 0, endGlideBin = 0;
    int ringPos = 0, sinceFrame = 0, historyRow = 0;
    float shapeAmount = 0.0f, glideAmount = 0.0f, smoothedPosition = 0.0f;
    float slowFadePower = 0.0f, slowMorphPower = 0.0f;
    float modeCoeff = 0.0f, positionCoeff = 0.0f, slowCoeff = 0.0f;
    bool positionKnown = false;

    Deck decks[2];
    std::vector<float> window, work, moved, prefix;
};
