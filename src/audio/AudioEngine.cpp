#include "AudioEngine.h"

//==============================================================================
AudioEngine::AudioEngine()
{
    // DeckAudioSource initializes its own TimeSliceThread
}

AudioEngine::~AudioEngine()
{
    // DeckAudioSource cleans up in its destructor
}

//==============================================================================
void AudioEngine::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    deck.prepareToPlay(samplesPerBlockExpected, sampleRate);
}

void AudioEngine::releaseResources()
{
    deck.releaseResources();
}

void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Delegate to the deck for audio output
    deck.getNextAudioBlock(bufferToFill);
}
