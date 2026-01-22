#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * VolumeFader - Vertical volume slider with dB display
 *
 * Provides 0.0 to 1.0 linear gain range (cut-only, no boost above unity).
 * Unity (0dB) is at the top, double-click resets to unity.
 * Displays current level in dB format.
 */
class VolumeFader : public juce::Component,
                    public juce::Slider::Listener
{
public:
    //==============================================================================
    VolumeFader();
    ~VolumeFader() override = default;

    //==============================================================================
    // Callback when value changes (0.0 to 1.0 linear gain)
    std::function<void(float)> onValueChanged;

    //==============================================================================
    // Set volume value (0.0 to 1.0)
    void setValue(float value);

    // Get current volume value (0.0 to 1.0)
    float getValue() const;

    //==============================================================================
    // Component interface
    void resized() override;

    // Slider::Listener interface
    void sliderValueChanged(juce::Slider* slider) override;

private:
    //==============================================================================
    void updateDBDisplay();

    //==============================================================================
    juce::Slider volumeSlider;
    juce::Label dBLabel;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VolumeFader)
};
