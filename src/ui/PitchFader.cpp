#include "PitchFader.h"

//==============================================================================
PitchFader::PitchFader()
{
    // Configure pitch slider
    // Range: -50% to +50%, value 0.0, interval 0.1 (normal mode)
    pitchSlider.setSliderStyle(juce::Slider::LinearVertical);
    pitchSlider.setRange(-50.0, 50.0, 0.1);
    pitchSlider.setValue(0.0, juce::dontSendNotification);
    pitchSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    pitchSlider.addListener(this);

    // Enable double-click to reset to 0% (neutral pitch)
    pitchSlider.setDoubleClickReturnValue(true, 0.0);

    // Dark slider styling
    pitchSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff1a1a1a));
    pitchSlider.setColour(juce::Slider::trackColourId, juce::Colour(0xff4a4a4a));
    pitchSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xff6a6a6a));
    addAndMakeVisible(pitchSlider);

    // Enable modifier key tracking
    setWantsKeyboardFocus(true);
}

//==============================================================================
double PitchFader::getCurrentRatio() const
{
    double percentage = pitchSlider.getValue();
    return 1.0 + (percentage / 100.0);
}

void PitchFader::setPercentage(double percentage, bool notify)
{
    // Clamp to valid range
    percentage = juce::jlimit(-50.0, 50.0, percentage);
    pitchSlider.setValue(percentage, notify ? juce::sendNotificationAsync : juce::dontSendNotification);
}

//==============================================================================
void PitchFader::resized()
{
    auto area = getLocalBounds();

    // Slider takes full space
    pitchSlider.setBounds(area.reduced(5, 5));
}

//==============================================================================
void PitchFader::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &pitchSlider)
    {
        // Notify listener with ratio (not percentage)
        if (onRatioChanged)
        {
            onRatioChanged(getCurrentRatio());
        }
    }
}

//==============================================================================
void PitchFader::modifierKeysChanged(const juce::ModifierKeys& modifiers)
{
    // When Shift is held, enable fine control (0.01% steps)
    // When Shift is released, return to normal control (0.1% steps)
    if (modifiers.isShiftDown())
    {
        pitchSlider.setRange(-50.0, 50.0, 0.01);
    }
    else
    {
        pitchSlider.setRange(-50.0, 50.0, 0.1);
    }
}
