#include "AudioEngine.h"

//==============================================================================
AudioEngine::AudioEngine()
{
    // DeckAudioSources initialize their own TimeSliceThreads
}

AudioEngine::~AudioEngine()
{
    // DeckAudioSources clean up in their destructors
}

//==============================================================================
void AudioEngine::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    // Prepare both decks
    deckA.prepareToPlay(samplesPerBlockExpected, sampleRate);
    deckB.prepareToPlay(samplesPerBlockExpected, sampleRate);

    // Pre-allocate mixing buffers (CRITICAL: avoid allocation on audio thread)
    bufferA.setSize(2, samplesPerBlockExpected);
    bufferB.setSize(2, samplesPerBlockExpected);

    // Initialize gain ramping state
    prevGainA = 1.0f;
    prevGainB = 1.0f;
}

void AudioEngine::releaseResources()
{
    deckA.releaseResources();
    deckB.releaseResources();

    // Release mixing buffers
    bufferA.setSize(0, 0);
    bufferB.setSize(0, 0);
}

void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // CRITICAL: Lock-free audio thread
    // - NO memory allocation
    // - NO mutex/lock acquisition
    // - Only atomic reads for parameters

    const int numSamples = bufferToFill.numSamples;
    const int numChannels = bufferToFill.buffer->getNumChannels();

    // Ensure buffers are sized correctly (may differ from prepareToPlay)
    if (bufferA.getNumSamples() < numSamples)
    {
        bufferA.setSize(2, numSamples, false, false, true);
        bufferB.setSize(2, numSamples, false, false, true);
    }

    // Calculate and apply sync rates before getting audio
    // Deck A sync rate calculation
    if (syncManager.isSyncEnabled(fk2::DeckIndex::A)) {
        const auto* gridA = syncManager.getBeatGrid(fk2::DeckIndex::A);
        if (gridA != nullptr && gridA->getBpm() > 0.0) {
            double syncRateA = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::A, gridA->getBpm());
            deckA.setSyncedPlaybackRate(syncRateA);
        }
    } else {
        deckA.setSyncedPlaybackRate(1.0);
    }

    // Deck B sync rate calculation
    if (syncManager.isSyncEnabled(fk2::DeckIndex::B)) {
        const auto* gridB = syncManager.getBeatGrid(fk2::DeckIndex::B);
        if (gridB != nullptr && gridB->getBpm() > 0.0) {
            double syncRateB = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::B, gridB->getBpm());
            deckB.setSyncedPlaybackRate(syncRateB);
        }
    } else {
        deckB.setSyncedPlaybackRate(1.0);
    }

    // Get audio from both decks into pre-allocated buffers
    juce::AudioSourceChannelInfo infoA(&bufferA, 0, numSamples);
    juce::AudioSourceChannelInfo infoB(&bufferB, 0, numSamples);

    deckA.getNextAudioBlock(infoA);
    deckB.getNextAudioBlock(infoB);

    // Calculate per-deck levels BEFORE gain is applied (pre-fader metering)
    for (int ch = 0; ch < 2; ++ch)
    {
        const float peakA = bufferA.getMagnitude(ch, 0, numSamples);
        const float rmsA = bufferA.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckA[ch].update(peakA, rmsA);

        const float peakB = bufferB.getMagnitude(ch, 0, numSamples);
        const float rmsB = bufferB.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckB[ch].update(peakB, rmsB);
    }

    // Read atomic parameters (lock-free)
    const float volA = mixParams.getVolumeA();
    const float volB = mixParams.getVolumeB();
    const bool muteA = mixParams.getMuteA();
    const bool muteB = mixParams.getMuteB();
    const float xfade = mixParams.getCrossfader();

    // Calculate effective gains with crossfader
    // Linear curve: xfade -1.0 = A full/B silent, 0.0 = both full, +1.0 = A silent/B full
    const float xfadeGainA = (xfade <= 0.0f) ? 1.0f : (1.0f - xfade);
    const float xfadeGainB = (xfade >= 0.0f) ? 1.0f : (1.0f + xfade);

    const float gainA = muteA ? 0.0f : (volA * xfadeGainA);
    const float gainB = muteB ? 0.0f : (volB * xfadeGainB);

    // Apply gains with ramping (avoid click artifacts)
    bufferA.applyGainRamp(0, numSamples, prevGainA, gainA);
    bufferB.applyGainRamp(0, numSamples, prevGainB, gainB);
    prevGainA = gainA;
    prevGainB = gainB;

    // Mix into output buffer
    auto* output = bufferToFill.buffer;
    output->clear(bufferToFill.startSample, numSamples);

    for (int ch = 0; ch < juce::jmin(numChannels, 2); ++ch)
    {
        output->addFrom(ch, bufferToFill.startSample, bufferA, ch, 0, numSamples);
        output->addFrom(ch, bufferToFill.startSample, bufferB, ch, 0, numSamples);
    }

    // Calculate master output levels (post-mix)
    for (int ch = 0; ch < juce::jmin(numChannels, 2); ++ch)
    {
        const float peakMaster = output->getMagnitude(ch, bufferToFill.startSample, numSamples);
        const float rmsMaster = output->getRMSLevel(ch, bufferToFill.startSample, numSamples);
        meterLevels.master[ch].update(peakMaster, rmsMaster);

        // Clip detection: flag if master reaches 1.0 or above
        if (peakMaster >= 1.0f)
            meterLevels.masterClipped.store(true, std::memory_order_relaxed);
    }
}
