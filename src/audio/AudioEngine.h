#pragma once

#include <JuceHeader.h>
#include "DeckAudioSource.h"
#include "MixerParameters.h"
#include "MeterLevels.h"
#include "SyncManager.h"
#include "morph/MorphRack.h"

//==============================================================================
/**
 * AudioEngine - Lock-free dual-deck mixer for the application
 *
 * Owns two DeckAudioSource instances and mixes them with per-deck volume,
 * crossfader, and mute controls. All UI/audio thread communication uses
 * std::atomic via MixerParameters for lock-free operation.
 *
 * MainComponent uses this via AudioAppComponent's audio device management.
 */
class AudioEngine : public juce::AudioSource
{
public:
    //==============================================================================
    AudioEngine();
    ~AudioEngine() override;

    //==============================================================================
    // Deck access for UI control
    DeckAudioSource& getDeckA() { return deckA; }
    DeckAudioSource& getDeckB() { return deckB; }
    const DeckAudioSource& getDeckA() const { return deckA; }
    const DeckAudioSource& getDeckB() const { return deckB; }

    // Backward compatibility alias for Phase 1 code
    DeckAudioSource& getDeck() { return deckA; }
    const DeckAudioSource& getDeck() const { return deckA; }

    //==============================================================================
    // Mixer parameter access
    MixerParameters& getMixerParams() { return mixParams; }
    const MixerParameters& getMixerParams() const { return mixParams; }

    //==============================================================================
    // The morph effects the crossfader can use (names, descriptions, knobs)
    const MorphRack& getMorph() const { return morph; }

    //==============================================================================
    // Level metering access (lock-free, safe from any thread)
    MeterLevels& getMeterLevels() { return meterLevels; }
    const MeterLevels& getMeterLevels() const { return meterLevels; }

    //==============================================================================
    // Sync manager access for tempo sync control
    fk2::SyncManager& getSyncManager() { return syncManager; }
    const fk2::SyncManager& getSyncManager() const { return syncManager; }

    //==============================================================================
    // Sample-accurate quantized launch (called from UI, processed in audio thread)
    // Sets up a pending launch that will trigger at the exact sample when master reaches targetBeat
    // If slavePreSeeked is true, the slave deck was already seeked from UI thread and the audio
    // thread should NOT seek again (avoids BufferingAudioSource cache miss causing phase offset)
    void requestQuantizedLaunch(fk2::DeckIndex slaveDeck, int64_t masterTriggerSample, int64_t slaveStartSample, bool slavePreSeeked = false);
    void cancelQuantizedLaunch(fk2::DeckIndex deck);
    bool hasQuantizedLaunchPending(fk2::DeckIndex deck) const;

    // Sample rate accessor for UI thread sample calculations
    double getSampleRate() const { return currentSampleRate; }

    // Sync master sample position when deck position changes externally
    void syncMasterSamplePosition(fk2::DeckIndex deck);

    //==============================================================================
    // Sync changes that must not disturb the tempo of a playing deck (message thread)

    // Turning sync on while both decks play also lines the beats up.
    // Turning it off keeps the tempo the deck was synced to.
    void setSyncEnabled(fk2::DeckIndex deck, bool enabled);

    // The new master keeps the tempo it is currently playing at.
    void setMasterDeck(fk2::DeckIndex deck);

    // Ask the audio thread to jump a playing synced deck forward onto the master's
    // beat (or bar, in bar mode). Does nothing unless both decks are playing.
    void requestBeatAlign(fk2::DeckIndex deck);

    // Reset/sync master sample position when master deck position changes (seek, track load, master change)
    void resetMasterSamplePosition();

    //==============================================================================
    // AudioSource interface - mixes both decks
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

private:
    //==============================================================================
    // Dual decks
    DeckAudioSource deckA;
    DeckAudioSource deckB;

    //==============================================================================
    // Lock-free mixer parameters
    MixerParameters mixParams;

    //==============================================================================
    // Lock-free level metering (updated by audio thread, read by UI thread)
    MeterLevels meterLevels;

    //==============================================================================
    // Sync manager for tempo sync coordination
    fk2::SyncManager syncManager;

    //==============================================================================
    // Pre-allocated mixing buffers (avoid allocation on audio thread)
    juce::AudioBuffer<float> bufferA;
    juce::AudioBuffer<float> bufferB;

    //==============================================================================
    // Morph effects between the decks. While it runs, the decks are rendered ahead by
    // its latency, so what comes out stays in time. Audio thread only.
    MorphRack morph;
    bool morphRunning = false;
    int samplesSinceStopped = 0;

    double morphBeat = 0.0, morphBeatsPerSample = 0.0;

    void renderDecks(int numSamples);
    void renderMorph(int numSamples);
    void updateMorphClock(int numSamples);

    //==============================================================================
    // Previous gain values for ramping (avoid clicks)
    float prevGainA = 1.0f;
    float prevGainB = 1.0f;

    //==============================================================================
    // Sample-accurate quantized launch state (lock-free atomics for UI/audio thread communication)
    struct QuantizedLaunchState {
        std::atomic<bool> pending { false };
        std::atomic<int64_t> masterTriggerSample { 0 };  // Sample position when master should trigger
        std::atomic<int64_t> slaveStartSample { 0 };     // Sample position where slave should start (only used for "already passed" compensation)
        std::atomic<bool> slavePreSeeked { false };      // True if slave was pre-seeked from UI thread
    };
    QuantizedLaunchState quantizedLaunchA;  // For launching deck A
    QuantizedLaunchState quantizedLaunchB;  // For launching deck B

    // Current sample rate for time<->sample conversion
    double currentSampleRate = 44100.0;

    // Master position in samples, accumulated in the audio callback. Fractional, because
    // a pitched master does not advance a whole number of samples per buffer.
    std::atomic<double> masterAccumulatedSamples_ { 0.0 };

    // Beat alignment: requested by the UI, done by the audio thread
    struct BeatAlignState {
        std::atomic<bool> requested { false };
        bool fadeInNextBlock = false;  // audio thread only
    };
    BeatAlignState beatAlignA;
    BeatAlignState beatAlignB;

    void alignIfRequested(BeatAlignState& state, DeckAudioSource& slave, fk2::DeckIndex slaveIdx,
                          juce::AudioBuffer<float>& slaveBuffer, int numSamples);
    void processQuantizedLaunch(QuantizedLaunchState& launch, DeckAudioSource& slave, fk2::DeckIndex slaveIdx,
                                juce::AudioBuffer<float>& slaveBuffer, int numSamples,
                                double masterStart, double masterRate, bool& launched);
    void updateSyncedRate(DeckAudioSource& deck, fk2::DeckIndex idx, double masterManualRate);

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
