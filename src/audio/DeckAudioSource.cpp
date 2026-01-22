#include "DeckAudioSource.h"

//==============================================================================
// Placeholder - will be implemented in Task 2
DeckAudioSource::DeckAudioSource()
{
}

DeckAudioSource::~DeckAudioSource()
{
}

void DeckAudioSource::prepareToPlay(int /*samplesPerBlockExpected*/, double /*sampleRate*/)
{
}

void DeckAudioSource::releaseResources()
{
}

void DeckAudioSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();
}
