#pragma once

#include <JuceHeader.h>

//==============================================================================
// Placeholder - will be implemented in Task 2
class DeckAudioSource : public juce::AudioSource
{
public:
    DeckAudioSource();
    ~DeckAudioSource() override;

    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeckAudioSource)
};
