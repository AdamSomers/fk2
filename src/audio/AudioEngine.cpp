#include "AudioEngine.h"
#include <cmath>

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
    // Store sample rate for time<->sample conversion
    currentSampleRate = sampleRate;

    // Prepare both decks
    deckA.prepareToPlay(samplesPerBlockExpected, sampleRate);
    deckB.prepareToPlay(samplesPerBlockExpected, sampleRate);

    // Pre-allocate mixing buffers (CRITICAL: avoid allocation on audio thread)
    bufferA.setSize(2, samplesPerBlockExpected);
    bufferB.setSize(2, samplesPerBlockExpected);

    // Initialize gain ramping state
    prevGainA = 1.0f;
    prevGainB = 1.0f;

    // Initialize master sample position tracking
    masterAccumulatedSamples_.store(0, std::memory_order_relaxed);
}

void AudioEngine::releaseResources()
{
    deckA.releaseResources();
    deckB.releaseResources();

    // Release mixing buffers
    bufferA.setSize(0, 0);
    bufferB.setSize(0, 0);
}

//==============================================================================
void AudioEngine::requestQuantizedLaunch(fk2::DeckIndex slaveDeck, int64_t masterTriggerSample, int64_t slaveStartSample, bool slavePreSeeked)
{
    auto& state = (slaveDeck == fk2::DeckIndex::A) ? quantizedLaunchA : quantizedLaunchB;
    state.masterTriggerSample.store(masterTriggerSample, std::memory_order_relaxed);
    state.slaveStartSample.store(slaveStartSample, std::memory_order_relaxed);
    state.slavePreSeeked.store(slavePreSeeked, std::memory_order_relaxed);
    state.pending.store(true, std::memory_order_release);  // Release ensures other stores are visible
}

void AudioEngine::syncMasterSamplePosition(fk2::DeckIndex deck)
{
    // Update accumulated samples to match deck's current position
    // Called when deck position changes externally (e.g., seek, load)
    fk2::DeckIndex masterIdx = syncManager.getMasterDeck();
    if (deck == masterIdx && masterIdx != fk2::DeckIndex::None)
    {
        DeckAudioSource& masterDeck = (masterIdx == fk2::DeckIndex::A) ? deckA : deckB;
        double position = masterDeck.getPosition();
        // Use rounding to minimize sample position error
        int64_t samplePos = static_cast<int64_t>(std::round(position * currentSampleRate));
        masterAccumulatedSamples_.store(samplePos, std::memory_order_relaxed);
    }
}

void AudioEngine::resetMasterSamplePosition()
{
    // Sync accumulated samples to current master position
    // Called when master deck position changes (seek, track load, master designation change)
    fk2::DeckIndex masterIdx = syncManager.getMasterDeck();
    if (masterIdx == fk2::DeckIndex::A) {
        double pos = deckA.getPosition();
        // Use rounding to minimize sample position error
        masterAccumulatedSamples_.store(static_cast<int64_t>(std::round(pos * currentSampleRate)),
                                        std::memory_order_relaxed);
    } else if (masterIdx == fk2::DeckIndex::B) {
        double pos = deckB.getPosition();
        // Use rounding to minimize sample position error
        masterAccumulatedSamples_.store(static_cast<int64_t>(std::round(pos * currentSampleRate)),
                                        std::memory_order_relaxed);
    }
}

void AudioEngine::cancelQuantizedLaunch(fk2::DeckIndex deck)
{
    auto& state = (deck == fk2::DeckIndex::A) ? quantizedLaunchA : quantizedLaunchB;
    state.pending.store(false, std::memory_order_relaxed);
}

bool AudioEngine::hasQuantizedLaunchPending(fk2::DeckIndex deck) const
{
    const auto& state = (deck == fk2::DeckIndex::A) ? quantizedLaunchA : quantizedLaunchB;
    return state.pending.load(std::memory_order_relaxed);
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

    // ============================================================
    // SAMPLE-ACCURATE QUANTIZED LAUNCH WITH SUB-BUFFER SPLITTING
    // Check if any pending launches should trigger within this buffer.
    // When trigger falls mid-buffer, pre-trigger portion is silence,
    // post-trigger portion is slave audio from exact source position.
    // ============================================================
    fk2::DeckIndex masterIdx = syncManager.getMasterDeck();

    // Flags to track if we rendered audio during launch (skip normal getNextAudioBlock)
    bool deckALaunchedThisBuffer = false;
    bool deckBLaunchedThisBuffer = false;

    // Get master sample position and accumulate samples for this buffer
    int64_t masterSamplePos = masterAccumulatedSamples_.load(std::memory_order_relaxed);
    double masterRate = 1.0;
    if (masterIdx == fk2::DeckIndex::A) {
        masterRate = deckA.getEffectivePlaybackRate();
    } else if (masterIdx == fk2::DeckIndex::B) {
        masterRate = deckB.getEffectivePlaybackRate();
    }

    // Calculate samples advanced this buffer (rate-adjusted)
    int64_t samplesAdvanced = static_cast<int64_t>(numSamples * masterRate);
    int64_t masterEndSample = masterSamplePos + samplesAdvanced;

    // Process pending launch for deck A (if deck B is master)
    if (quantizedLaunchA.pending.load(std::memory_order_acquire) && masterIdx == fk2::DeckIndex::B)
    {
        int64_t targetSample = quantizedLaunchA.masterTriggerSample.load(std::memory_order_relaxed);
        int64_t slaveStartSample = quantizedLaunchA.slaveStartSample.load(std::memory_order_relaxed);
        bool preSeeked = quantizedLaunchA.slavePreSeeked.load(std::memory_order_relaxed);

        // Check if target sample falls within this buffer
        if (masterSamplePos <= targetSample && targetSample < masterEndSample)
        {
            // SAMPLE-ACCURATE TRIGGER: Calculate exact offset within buffer
            // Use rounding to minimize sample position error
            int offsetInBuffer = static_cast<int>(std::round((targetSample - masterSamplePos) / masterRate));

            // Clamp to valid range (defensive)
            offsetInBuffer = juce::jlimit(0, numSamples - 1, offsetInBuffer);

            // Clear the pre-trigger portion of deck A's buffer (silence before launch)
            bufferA.clear(0, offsetInBuffer);

            // Render slave deck audio starting at the trigger offset
            int samplesToRender = numSamples - offsetInBuffer;
            if (preSeeked)
            {
                // Slave was pre-seeked from UI thread - render from current position
                // This avoids BufferingAudioSource cache miss that causes phase offset
                deckA.getNextAudioBlockFromCurrentPosition(bufferA, offsetInBuffer, samplesToRender);
            }
            else
            {
                // Legacy path: seek on audio thread (may cause phase offset)
                deckA.getNextAudioBlockFrom(bufferA, offsetInBuffer, samplesToRender, slaveStartSample);
            }

            // Mark deck as playing (for isPlaying() queries)
            deckA.play();

            deckALaunchedThisBuffer = true;
            quantizedLaunchA.pending.store(false, std::memory_order_relaxed);
        }
        else if (masterSamplePos >= targetSample)
        {
            // Master already passed target - launch immediately with sample-accurate compensation
            // masterSamplePos and targetSample are both in master-track-time samples at output sample rate
            // The overshoot in track time (seconds) is: (masterSamplePos - targetSample) / currentSampleRate
            // Convert to slave file samples by multiplying by slave's file sample rate
            double overshootTimeSeconds = static_cast<double>(masterSamplePos - targetSample) / currentSampleRate;
            int64_t overshootFileSamples = static_cast<int64_t>(std::round(overshootTimeSeconds * deckA.getFileSampleRate()));
            int64_t compensatedStartSample = slaveStartSample + overshootFileSamples;

            // Seek and flush resampler to avoid stale buffer data causing phase offset
            // Note: "already passed" case MUST seek since we need to compensate for overshoot
            deckA.setPositionAndFlush(static_cast<double>(compensatedStartSample) / deckA.getFileSampleRate());
            deckA.play();
            quantizedLaunchA.pending.store(false, std::memory_order_relaxed);
        }
    }

    // Process pending launch for deck B (if deck A is master)
    if (quantizedLaunchB.pending.load(std::memory_order_acquire) && masterIdx == fk2::DeckIndex::A)
    {
        int64_t targetSample = quantizedLaunchB.masterTriggerSample.load(std::memory_order_relaxed);
        int64_t slaveStartSample = quantizedLaunchB.slaveStartSample.load(std::memory_order_relaxed);
        bool preSeeked = quantizedLaunchB.slavePreSeeked.load(std::memory_order_relaxed);

        // Check if target sample falls within this buffer
        if (masterSamplePos <= targetSample && targetSample < masterEndSample)
        {
            // SAMPLE-ACCURATE TRIGGER: Calculate exact offset within buffer
            // Use rounding to minimize sample position error
            int offsetInBuffer = static_cast<int>(std::round((targetSample - masterSamplePos) / masterRate));

            // Clamp to valid range (defensive)
            offsetInBuffer = juce::jlimit(0, numSamples - 1, offsetInBuffer);

            // Clear the pre-trigger portion of deck B's buffer (silence before launch)
            bufferB.clear(0, offsetInBuffer);

            // Render slave deck audio starting at the trigger offset
            int samplesToRender = numSamples - offsetInBuffer;
            if (preSeeked)
            {
                // Slave was pre-seeked from UI thread - render from current position
                // This avoids BufferingAudioSource cache miss that causes phase offset
                deckB.getNextAudioBlockFromCurrentPosition(bufferB, offsetInBuffer, samplesToRender);
            }
            else
            {
                // Legacy path: seek on audio thread (may cause phase offset)
                deckB.getNextAudioBlockFrom(bufferB, offsetInBuffer, samplesToRender, slaveStartSample);
            }

            // Mark deck as playing (for isPlaying() queries)
            deckB.play();

            deckBLaunchedThisBuffer = true;
            quantizedLaunchB.pending.store(false, std::memory_order_relaxed);
        }
        else if (masterSamplePos >= targetSample)
        {
            // Master already passed target - launch immediately with sample-accurate compensation
            // masterSamplePos and targetSample are both in master-track-time samples at output sample rate
            // The overshoot in track time (seconds) is: (masterSamplePos - targetSample) / currentSampleRate
            // Convert to slave file samples by multiplying by slave's file sample rate
            double overshootTimeSeconds = static_cast<double>(masterSamplePos - targetSample) / currentSampleRate;
            int64_t overshootFileSamples = static_cast<int64_t>(std::round(overshootTimeSeconds * deckB.getFileSampleRate()));
            int64_t compensatedStartSample = slaveStartSample + overshootFileSamples;

            // Seek and flush resampler to avoid stale buffer data causing phase offset
            // Note: "already passed" case MUST seek since we need to compensate for overshoot
            deckB.setPositionAndFlush(static_cast<double>(compensatedStartSample) / deckB.getFileSampleRate());
            deckB.play();
            quantizedLaunchB.pending.store(false, std::memory_order_relaxed);
        }
    }

    // Update accumulated samples for next callback
    masterAccumulatedSamples_.store(masterEndSample, std::memory_order_relaxed);

    // Calculate and apply sync rates before getting audio
    // Sync rate must account for master's manual pitch rate
    // (masterIdx already declared above for quantized launch)
    double masterManualRate = 1.0;

    // Get master's manual pitch rate if there's a master
    if (masterIdx == fk2::DeckIndex::A) {
        masterManualRate = deckA.getPlaybackRate();
    } else if (masterIdx == fk2::DeckIndex::B) {
        masterManualRate = deckB.getPlaybackRate();
    }

    // Deck A sync rate calculation
    if (syncManager.isSyncEnabled(fk2::DeckIndex::A)) {
        if (masterIdx == fk2::DeckIndex::A) {
            // Master deck: use manual rate (deck defines tempo)
            deckA.setSyncedPlaybackRate(deckA.getPlaybackRate());
        } else {
            const auto* gridA = syncManager.getBeatGrid(fk2::DeckIndex::A);
            if (gridA != nullptr && gridA->getBpm() > 0.0) {
                // Slave deck: match master's effective tempo
                double baseSyncRate = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::A, gridA->getBpm());
                // Include master's manual pitch adjustment
                deckA.setSyncedPlaybackRate(baseSyncRate * masterManualRate);
            }
        }
    } else {
        deckA.setSyncedPlaybackRate(0.0);  // 0.0 = sync disabled, use manual rate
    }

    // Deck B sync rate calculation
    if (syncManager.isSyncEnabled(fk2::DeckIndex::B)) {
        if (masterIdx == fk2::DeckIndex::B) {
            // Master deck: use manual rate (deck defines tempo)
            deckB.setSyncedPlaybackRate(deckB.getPlaybackRate());
        } else {
            const auto* gridB = syncManager.getBeatGrid(fk2::DeckIndex::B);
            if (gridB != nullptr && gridB->getBpm() > 0.0) {
                // Slave deck: match master's effective tempo
                double baseSyncRate = syncManager.getSyncedPlaybackRate(fk2::DeckIndex::B, gridB->getBpm());
                // Include master's manual pitch adjustment
                deckB.setSyncedPlaybackRate(baseSyncRate * masterManualRate);
            }
        }
    } else {
        deckB.setSyncedPlaybackRate(0.0);  // 0.0 = sync disabled, use manual rate
    }

    // Get audio from both decks into pre-allocated buffers
    // Skip decks that were launched this buffer (audio already rendered by getNextAudioBlockFrom)
    juce::AudioSourceChannelInfo infoA(&bufferA, 0, numSamples);
    juce::AudioSourceChannelInfo infoB(&bufferB, 0, numSamples);

    if (!deckALaunchedThisBuffer)
        deckA.getNextAudioBlock(infoA);
    if (!deckBLaunchedThisBuffer)
        deckB.getNextAudioBlock(infoB);

    // Read atomic parameters (lock-free)
    const float volA = mixParams.getVolumeA();
    const float volB = mixParams.getVolumeB();
    const bool muteA = mixParams.getMuteA();
    const bool muteB = mixParams.getMuteB();
    const float xfade = mixParams.getCrossfader();

    // Calculate effective gains with crossfader
    // Constant power curve: -3dB per channel at center, sums to 0dB
    // theta maps xfade [-1,+1] to [0, pi/2]
    const float theta = (xfade + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float xfadeGainA = std::cos(theta);
    const float xfadeGainB = std::sin(theta);

    const float gainA = muteA ? 0.0f : (volA * xfadeGainA);
    const float gainB = muteB ? 0.0f : (volB * xfadeGainB);

    // Apply gains with ramping (avoid click artifacts)
    bufferA.applyGainRamp(0, numSamples, prevGainA, gainA);
    bufferB.applyGainRamp(0, numSamples, prevGainB, gainB);
    prevGainA = gainA;
    prevGainB = gainB;

    // Calculate per-deck levels AFTER gain is applied (post-fader metering)
    // Note: This is post-volume-fader but pre-crossfader, showing deck contribution to mix
    for (int ch = 0; ch < 2; ++ch)
    {
        const float peakA = bufferA.getMagnitude(ch, 0, numSamples);
        const float rmsA = bufferA.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckA[ch].update(peakA, rmsA);

        const float peakB = bufferB.getMagnitude(ch, 0, numSamples);
        const float rmsB = bufferB.getRMSLevel(ch, 0, numSamples);
        meterLevels.deckB[ch].update(peakB, rmsB);
    }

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
