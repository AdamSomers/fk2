#include "VolumeFader.h"
#include <cmath>

//==============================================================================
VolumeFader::VolumeFader()
{
    // Configure volume slider
    // Range: 0.0 to 1.0 (linear gain), default 0.501 (-6dB for headroom)
    volumeSlider.setSliderStyle(juce::Slider::LinearVertical);
    volumeSlider.setRange(0.0, 1.0, 0.01);
    volumeSlider.setValue(0.501, juce::dontSendNotification);
    volumeSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    volumeSlider.addListener(this);

    // Skew factor 0.5 gives more resolution at lower volumes
    volumeSlider.setSkewFactorFromMidPoint(0.25);

    // Double-click resets to -6dB (0.501 linear gain)
    volumeSlider.setDoubleClickReturnValue(true, 0.501);

    // Dark slider styling (matching existing UI)
    volumeSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff1a1a1a));
    volumeSlider.setColour(juce::Slider::trackColourId, juce::Colour(0xff4a4a4a));
    volumeSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xff6a6a6a));
    addAndMakeVisible(volumeSlider);

    // Configure dB display label
    dBLabel.setJustificationType(juce::Justification::centred);
    dBLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    dBLabel.setFont(juce::FontOptions(11.0f));
    addAndMakeVisible(dBLabel);

    // Initialize display
    updateDBDisplay();
}

//==============================================================================
void VolumeFader::setValue(float value)
{
    volumeSlider.setValue(static_cast<double>(value), juce::dontSendNotification);
    updateDBDisplay();
}

float VolumeFader::getValue() const
{
    return static_cast<float>(volumeSlider.getValue());
}

//==============================================================================
void VolumeFader::resized()
{
    auto area = getLocalBounds();

    // dB label at bottom
    dBLabel.setBounds(area.removeFromBottom(20));

    // Slider takes remaining space
    volumeSlider.setBounds(area.reduced(5, 5));
}

//==============================================================================
void VolumeFader::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &volumeSlider)
    {
        updateDBDisplay();

        // Notify listener with linear gain value
        if (onValueChanged)
        {
            onValueChanged(getValue());
        }
    }
}

//==============================================================================
void VolumeFader::updateDBDisplay()
{
    float value = getValue();

    juce::String text;
    if (value <= 0.0001f)
    {
        // Effectively silent - display as -inf
        text = "-inf";
    }
    else
    {
        // Convert linear gain to dB: dB = 20 * log10(value)
        float dB = 20.0f * std::log10(value);

        // Clamp to -60dB floor for display
        if (dB < -60.0f)
        {
            text = "-inf";
        }
        else
        {
            // Format with one decimal place and sign for positive (0dB)
            if (dB >= -0.05f && dB <= 0.05f)
            {
                text = "0.0 dB";
            }
            else
            {
                text = juce::String(dB, 1) + " dB";
            }
        }
    }

    dBLabel.setText(text, juce::dontSendNotification);
}
