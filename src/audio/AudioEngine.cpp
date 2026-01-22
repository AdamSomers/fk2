#include "AudioEngine.h"

//==============================================================================
// Placeholder - will be implemented in Task 3
AudioEngine::AudioEngine()
{
}

AudioEngine::~AudioEngine()
{
}

void AudioEngine::prepareToPlay(int /*samplesPerBlockExpected*/, double /*sampleRate*/)
{
}

void AudioEngine::releaseResources()
{
}

void AudioEngine::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();
}
