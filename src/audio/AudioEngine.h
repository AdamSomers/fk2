#pragma once

#include <JuceHeader.h>
#include "DeckAudioSource.h"

//==============================================================================
/**
 * AudioEngine - Coordinates audio playback for the application
 *
 * Owns the DeckAudioSource and delegates audio callbacks to it.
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
    DeckAudioSource& getDeck() { return deck; }
    const DeckAudioSource& getDeck() const { return deck; }

    //==============================================================================
    // AudioSource interface - delegates to deck
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

private:
    //==============================================================================
    // Single deck for Phase 1 (Phase 2 will add second deck and mixer)
    DeckAudioSource deck;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioEngine)
};
