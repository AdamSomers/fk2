#include "AudioEngine.h"
#include <cmath>

//==============================================================================
AudioEngine::AudioEngine()
{
    // DeckAudioSources initialize their own TimeSliceThreads

    jassert(morph.getNumEffects() <= MixerParameters::maxMorphEffects);
    for (int i = 0; i < morph.getNumEffects(); ++i)
        for (int knob = 0; knob < 2; ++knob)
            mixParams.setMorphKnob(i, knob, morph.getInfo(i).knobs[knob].start);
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

    morph.prepare(sampleRate);
    morphRunning = false;
    morphBeat = 0.0;
    morphBeatsPerSample = 120.0 / 60.0 / sampleRate;

    // Initialize gain ramping state
    prevGainA = 1.0f;
    prevGainB = 1.0f;

    // Initialize master sample position tracking
    masterAccumulatedSamples_.store(0.0, std::memory_order_relaxed);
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
        masterAccumulatedSamples_.store(position * currentSampleRate, std::memory_order_relaxed);
    }
}

void AudioEngine::resetMasterSamplePosition()
{
    // Sync accumulated samples to current master position
    // Called when master deck position changes (seek, track load, master designation change)
    fk2::DeckIndex masterIdx = syncManager.getMasterDeck();
    if (masterIdx == fk2::DeckIndex::A) {
        double pos = deckA.getPosition();
        masterAccumulatedSamples_.store(pos * currentSampleRate,
                                        std::memory_order_relaxed);
    } else if (masterIdx == fk2::DeckIndex::B) {
        double pos = deckB.getPosition();
        masterAccumulatedSamples_.store(pos * currentSampleRate,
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

//==============================================================================
void AudioEngine::setSyncEnabled(fk2::DeckIndex deck, bool enabled)
{
    auto& source = (deck == fk2::DeckIndex::A) ? deckA : deckB;

    if (!enabled && syncManager.isSyncEnabled(deck))
        source.setPlaybackRate(source.getEffectivePlaybackRate());

    syncManager.setSyncEnabled(deck, enabled);

    if (enabled)
        requestBeatAlign(deck);
}

void AudioEngine::setMasterDeck(fk2::DeckIndex deck)
{
    if (deck != fk2::DeckIndex::None && deck != syncManager.getMasterDeck())
    {
        auto& source = (deck == fk2::DeckIndex::A) ? deckA : deckB;
        source.setPlaybackRate(source.getEffectivePlaybackRate());
    }

    syncManager.setMasterDeck(deck);
    resetMasterSamplePosition();
}

void AudioEngine::requestBeatAlign(fk2::DeckIndex deck)
{
    if (deck != fk2::DeckIndex::None)
        ((deck == fk2::DeckIndex::A) ? beatAlignA : beatAlignB).requested.store(true, std::memory_order_release);
}

void AudioEngine::alignIfRequested(BeatAlignState& state, DeckAudioSource& slave, fk2::DeckIndex slaveIdx,
                                   juce::AudioBuffer<float>& slaveBuffer, int numSamples)
{
    if (state.fadeInNextBlock)
    {
        slaveBuffer.applyGainRamp(0, numSamples, 0.0f, 1.0f);
        state.fadeInNextBlock = false;
    }

    if (!state.requested.exchange(false, std::memory_order_acquire))
        return;

    const auto masterIdx = syncManager.getMasterDeck();
    if (masterIdx == fk2::DeckIndex::None || masterIdx == slaveIdx || !syncManager.isSyncEnabled(slaveIdx))
        return;

    auto& master = (masterIdx == fk2::DeckIndex::A) ? deckA : deckB;
    const auto masterGrid = syncManager.getBeatGrid(masterIdx);
    const auto slaveGrid = syncManager.getBeatGrid(slaveIdx);
    if (!master.isPlaying() || !slave.isPlaying() || !masterGrid.hasValidGrid() || !slaveGrid.hasValidGrid())
        return;

    // Both decks have just rendered this block, so both positions are for the same moment.
    // Always jump forward: that audio is already in the read-ahead buffer.
    const bool toBar = syncManager.isSyncToDownbeat();
    const double span = toBar ? 4.0 : 1.0;
    auto beatsIn = [toBar](const fk2::BeatGrid& grid, double position)
    {
        return (position - grid.getFirstBeatTime()) * grid.getBpm() / 60.0
             - (toBar ? grid.getDownbeatPosition() : 0);
    };
    const double slavePos = slave.getPosition();
    double ahead = std::fmod(beatsIn(masterGrid, master.getPosition()) - beatsIn(slaveGrid, slavePos), span);
    if (ahead < 0.0)
        ahead += span;

    const double secondsPerBeat = 60.0 / slaveGrid.getBpm();
    constexpr double alreadyAligned = 0.001;  // seconds
    if (ahead * secondsPerBeat < alreadyAligned || (span - ahead) * secondsPerBeat < alreadyAligned)
        return;

    double target = slavePos + ahead * secondsPerBeat;
    if (target >= slave.getLength())
        target -= span * secondsPerBeat;
    if (target < 0.0)
        return;

    // Fade out what was just rendered and fade back in from the new position, so the jump doesn't click
    slaveBuffer.applyGainRamp(0, numSamples, 1.0f, 0.0f);
    slave.setPositionAndFlush(target);
    state.fadeInNextBlock = true;
}

void AudioEngine::processQuantizedLaunch(QuantizedLaunchState& launch, DeckAudioSource& slave, fk2::DeckIndex slaveIdx,
                                         juce::AudioBuffer<float>& slaveBuffer, int numSamples,
                                         double masterStart, double masterRate, bool& launched)
{
    const auto masterIdx = syncManager.getMasterDeck();
    if (masterIdx == fk2::DeckIndex::None || masterIdx == slaveIdx || masterRate <= 0.0
        || !launch.pending.load(std::memory_order_acquire))
        return;

    const auto target = static_cast<double>(launch.masterTriggerSample.load(std::memory_order_relaxed));
    const int64_t slaveStart = launch.slaveStartSample.load(std::memory_order_relaxed);

    if (target >= masterStart + numSamples * masterRate)
        return;  // not in this buffer yet

    if (target >= masterStart)
    {
        // The trigger is inside this buffer: silence before it, slave audio from it
        const int offset = juce::jlimit(0, numSamples - 1,
                                        static_cast<int>(std::round((target - masterStart) / masterRate)));
        slaveBuffer.clear(0, offset);

        if (launch.slavePreSeeked.load(std::memory_order_relaxed))
            // Already seeked by the UI thread, so the read-ahead buffer is warm
            slave.getNextAudioBlockFromCurrentPosition(slaveBuffer, offset, numSamples - offset);
        else
            slave.getNextAudioBlockFrom(slaveBuffer, offset, numSamples - offset, slaveStart);

        launched = true;
    }
    else
    {
        // The master has just passed the trigger: start now, further in by the same number
        // of beats. The master's overshoot is in its own track time, so scale it by tempo.
        const double slaveBpm = syncManager.getBeatGrid(slaveIdx).getBpm();
        const double tempoRatio = slaveBpm > 0.0 ? syncManager.getBeatGrid(masterIdx).getBpm() / slaveBpm : 1.0;
        const double overshoot = (masterStart - target) / currentSampleRate * tempoRatio;
        slave.setPositionAndFlush(static_cast<double>(slaveStart) / slave.getFileSampleRate() + overshoot);
    }

    slave.play();
    launch.pending.store(false, std::memory_order_relaxed);
}

void AudioEngine::updateSyncedRate(DeckAudioSource& deck, fk2::DeckIndex idx, double masterManualRate)
{
    if (!syncManager.isSyncEnabled(idx))
    {
        deck.setSyncedPlaybackRate(0.0);  // 0.0 = sync disabled, use manual rate
    }
    else if (syncManager.getMasterDeck() == idx)
    {
        deck.setSyncedPlaybackRate(deck.getPlaybackRate());  // the master defines the tempo
    }
    else
    {
        const auto grid = syncManager.getBeatGrid(idx);
        if (grid.hasValidGrid())
            deck.setSyncedPlaybackRate(syncManager.getSyncedPlaybackRate(idx, grid.getBpm()) * masterManualRate);
    }
}

//==============================================================================
void AudioEngine::renderDecks(int numSamples)
{
    const fk2::DeckIndex masterIdx = syncManager.getMasterDeck();
    const auto* master = masterIdx == fk2::DeckIndex::A ? &deckA
                       : masterIdx == fk2::DeckIndex::B ? &deckB : nullptr;

    // Sync rates first, so a deck launched in this buffer starts at the right tempo
    const double masterManualRate = master != nullptr ? master->getPlaybackRate() : 1.0;
    updateSyncedRate(deckA, fk2::DeckIndex::A, masterManualRate);
    updateSyncedRate(deckB, fk2::DeckIndex::B, masterManualRate);

    // Start any deck waiting for a master beat that falls in this buffer
    const double masterStart = masterAccumulatedSamples_.load(std::memory_order_relaxed);
    const double masterRate = master != nullptr ? master->getEffectivePlaybackRate() : 1.0;
    bool deckALaunchedThisBuffer = false;
    bool deckBLaunchedThisBuffer = false;
    processQuantizedLaunch(quantizedLaunchA, deckA, fk2::DeckIndex::A, bufferA, numSamples,
                           masterStart, masterRate, deckALaunchedThisBuffer);
    processQuantizedLaunch(quantizedLaunchB, deckB, fk2::DeckIndex::B, bufferB, numSamples,
                           masterStart, masterRate, deckBLaunchedThisBuffer);
    masterAccumulatedSamples_.store(masterStart + numSamples * masterRate, std::memory_order_relaxed);

    // Get audio from both decks into pre-allocated buffers
    // Skip decks that were launched this buffer (audio already rendered by getNextAudioBlockFrom)
    juce::AudioSourceChannelInfo infoA(&bufferA, 0, numSamples);
    juce::AudioSourceChannelInfo infoB(&bufferB, 0, numSamples);

    if (!deckALaunchedThisBuffer)
        deckA.getNextAudioBlock(infoA);
    if (!deckBLaunchedThisBuffer)
        deckB.getNextAudioBlock(infoB);

    alignIfRequested(beatAlignA, deckA, fk2::DeckIndex::A, bufferA, numSamples);
    alignIfRequested(beatAlignB, deckB, fk2::DeckIndex::B, bufferB, numSamples);
}

void AudioEngine::updateMorphClock(int numSamples)
{
    // Effects follow the master, or whichever deck is playing. With no beats to follow they
    // carry on at the last tempo.
    const fk2::DeckIndex order[] = { syncManager.getMasterDeck(), fk2::DeckIndex::A, fk2::DeckIndex::B };
    for (const auto idx : order)
    {
        if (idx == fk2::DeckIndex::None)
            continue;
        const auto& deck = idx == fk2::DeckIndex::A ? deckA : deckB;
        const auto grid = syncManager.getBeatGrid(idx);
        const double rate = deck.getEffectivePlaybackRate();
        if (!deck.isPlaying() || !grid.hasValidGrid() || rate <= 0.0)
            continue;

        // The deck has just rendered this block, so its position is the end of it
        morphBeatsPerSample = grid.getBpm() / 60.0 * rate / currentSampleRate;
        morphBeat = (deck.getPosition() - grid.getFirstBeatTime()) * grid.getBpm() / 60.0
                  - grid.getDownbeatPosition() - numSamples * morphBeatsPerSample;
        return;
    }
    morphBeat += numSamples * morphBeatsPerSample;
}

void AudioEngine::renderMorph(int numSamples)
{
    updateMorphClock(numSamples);

    MorphRack::Settings s;
    s.effect = juce::jlimit(0, morph.getNumEffects() - 1, mixParams.getMorphEffect());
    s.position = (mixParams.getCrossfader() + 1.0f) * 0.5f;
    s.knobs[0] = mixParams.getMorphKnob(s.effect, 0);
    s.knobs[1] = mixParams.getMorphKnob(s.effect, 1);
    s.audible[0] = deckA.isPlaying() && !mixParams.getMuteA() && mixParams.getVolumeA() > 0.001f;
    s.audible[1] = deckB.isPlaying() && !mixParams.getMuteB() && mixParams.getVolumeB() > 0.001f;
    s.beat = morphBeat;
    s.beatsPerSample = morphBeatsPerSample;
    morph.process(bufferA, bufferB, numSamples, s);
}

//==============================================================================
void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // CRITICAL: Lock-free audio thread
    // - NO memory allocation
    // - NO mutex/lock acquisition
    // - Only atomic reads for parameters
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = bufferToFill.numSamples;
    const int numChannels = bufferToFill.buffer->getNumChannels();
    if (numSamples <= 0)
        return;

    // Ensure buffers are sized correctly (may differ from prepareToPlay)
    if (bufferA.getNumSamples() < numSamples)
    {
        bufferA.setSize(2, numSamples, false, false, true);
        bufferB.setSize(2, numSamples, false, false, true);
    }

    const bool playing = deckA.isPlaying() || deckB.isPlaying();
    if (!morphRunning && playing && mixParams.getMorphEffect() != 0)
    {
        // Fill the morph's delay with the next few milliseconds of both decks, so
        // switching it on (or pressing play with it on) doesn't shift the music.
        for (int left = morph.getLatency(); left > 0;)
        {
            const int n = juce::jmin(left, numSamples);
            renderDecks(n);
            renderMorph(n);
            left -= n;
        }
        morphRunning = true;
        samplesSinceStopped = 0;
    }

    renderDecks(numSamples);

    if (morphRunning)
    {
        // Back on Fade the decks are still ahead, so keep the delay until both stop:
        // dropping it mid-track would skip.
        renderMorph(numSamples);
        samplesSinceStopped = playing ? 0 : samplesSinceStopped + numSamples;
        if (samplesSinceStopped > 2 * morph.getLatency())
            morphRunning = false;
    }
    else
    {
        morph.remember(bufferA, bufferB, numSamples);
    }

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
