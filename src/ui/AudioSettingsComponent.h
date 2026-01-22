#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
 * AudioSettingsComponent - Wrapper around JUCE's AudioDeviceSelectorComponent
 *
 * Provides a simple panel for selecting audio output device.
 * Used in a DialogWindow launched from MainComponent.
 */
class AudioSettingsComponent : public juce::Component
{
public:
    //==============================================================================
    explicit AudioSettingsComponent(juce::AudioDeviceManager& deviceManager);
    ~AudioSettingsComponent() override = default;

    //==============================================================================
    void resized() override;

    //==============================================================================
    // Preferred size for comfortable viewing
    static constexpr int preferredWidth = 400;
    static constexpr int preferredHeight = 300;

private:
    //==============================================================================
    // JUCE's built-in device selector component
    juce::AudioDeviceSelectorComponent deviceSelector;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioSettingsComponent)
};
