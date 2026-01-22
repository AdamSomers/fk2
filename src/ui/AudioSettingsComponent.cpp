#include "AudioSettingsComponent.h"

//==============================================================================
AudioSettingsComponent::AudioSettingsComponent(juce::AudioDeviceManager& deviceManager)
    : deviceSelector(deviceManager,
                     0,      // minAudioInputChannels - no inputs for DJ app
                     0,      // maxAudioInputChannels
                     0,      // minAudioOutputChannels
                     2,      // maxAudioOutputChannels - stereo output
                     false,  // showMidiInputOptions
                     false,  // showMidiOutputSelector
                     false,  // showChannelsAsStereoPairs
                     false)  // hideAdvancedOptionsWithButton
{
    addAndMakeVisible(deviceSelector);
    setSize(preferredWidth, preferredHeight);
}

//==============================================================================
void AudioSettingsComponent::resized()
{
    // Device selector fills the entire component
    deviceSelector.setBounds(getLocalBounds());
}
