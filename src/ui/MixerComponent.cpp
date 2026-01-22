#include "MixerComponent.h"

//==============================================================================
MixerComponent::MixerComponent(MixerParameters* params)
    : mixParams(params)
{
    //--------------------------------------------------------------------------
    // Configure volume fader A (Deck A)
    volumeFaderA.onValueChanged = [this](float value)
    {
        if (this->mixParams != nullptr)
        {
            this->mixParams->setVolumeA(value);
        }
    };
    addAndMakeVisible(volumeFaderA);

    //--------------------------------------------------------------------------
    // Configure volume fader B (Deck B)
    volumeFaderB.onValueChanged = [this](float value)
    {
        if (this->mixParams != nullptr)
        {
            this->mixParams->setVolumeB(value);
        }
    };
    addAndMakeVisible(volumeFaderB);

    //--------------------------------------------------------------------------
    // Configure crossfader
    // Range: -1.0 to +1.0, center at 0.0
    // Linear curve: -1.0 = full A, 0.0 = both, +1.0 = full B
    crossfaderSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    crossfaderSlider.setRange(-1.0, 1.0, 0.01);
    crossfaderSlider.setValue(0.0, juce::dontSendNotification);
    crossfaderSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    crossfaderSlider.addListener(this);

    // Double-click resets to center
    crossfaderSlider.setDoubleClickReturnValue(true, 0.0);

    // Dark styling matching existing UI
    crossfaderSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff1a1a1a));
    crossfaderSlider.setColour(juce::Slider::trackColourId, juce::Colour(0xff4a4a4a));
    crossfaderSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xff6a6a6a));
    addAndMakeVisible(crossfaderSlider);

    //--------------------------------------------------------------------------
    // Configure mute button A
    muteButtonA.setClickingTogglesState(true);
    muteButtonA.onClick = [this]()
    {
        bool isMuted = muteButtonA.getToggleState();
        if (this->mixParams != nullptr)
        {
            this->mixParams->setMuteA(isMuted);
        }
        updateMuteButtonState(muteButtonA, isMuted);
    };
    updateMuteButtonState(muteButtonA, false);
    addAndMakeVisible(muteButtonA);

    //--------------------------------------------------------------------------
    // Configure mute button B
    muteButtonB.setClickingTogglesState(true);
    muteButtonB.onClick = [this]()
    {
        bool isMuted = muteButtonB.getToggleState();
        if (this->mixParams != nullptr)
        {
            this->mixParams->setMuteB(isMuted);
        }
        updateMuteButtonState(muteButtonB, isMuted);
    };
    updateMuteButtonState(muteButtonB, false);
    addAndMakeVisible(muteButtonB);
}

//==============================================================================
void MixerComponent::paint(juce::Graphics& g)
{
    // Dark background matching overall UI theme
    g.fillAll(juce::Colour(0xff2a2a2a));

    // Draw center marker line on crossfader track area
    auto area = getLocalBounds();
    auto crossfaderArea = area.removeFromBottom(30);

    // Center line visual indicator
    g.setColour(juce::Colour(0xff5a5a5a));
    int centerX = crossfaderArea.getCentreX();
    g.drawVerticalLine(centerX, static_cast<float>(crossfaderArea.getY() + 2),
                       static_cast<float>(crossfaderArea.getBottom() - 2));
}

//==============================================================================
void MixerComponent::resized()
{
    auto area = getLocalBounds().reduced(5);

    // Crossfader at bottom
    int crossfaderHeight = 30;
    auto crossfaderArea = area.removeFromBottom(crossfaderHeight);
    crossfaderSlider.setBounds(crossfaderArea);

    // Small gap
    area.removeFromBottom(5);

    // Mute buttons row
    auto muteButtonArea = area.removeFromBottom(30);
    int halfWidth = muteButtonArea.getWidth() / 2;

    auto muteAArea = muteButtonArea.removeFromLeft(halfWidth).reduced(10, 0);
    auto muteBArea = muteButtonArea.reduced(10, 0);
    muteButtonA.setBounds(muteAArea);
    muteButtonB.setBounds(muteBArea);

    // Small gap
    area.removeFromBottom(5);

    // Volume faders take remaining space (side by side)
    int faderWidth = area.getWidth() / 2;
    volumeFaderA.setBounds(area.removeFromLeft(faderWidth));
    volumeFaderB.setBounds(area);
}

//==============================================================================
void MixerComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &crossfaderSlider && mixParams != nullptr)
    {
        mixParams->setCrossfader(static_cast<float>(crossfaderSlider.getValue()));
    }
}

//==============================================================================
void MixerComponent::updateMuteButtonState(juce::TextButton& button, bool isMuted)
{
    if (isMuted)
    {
        // Muted state: red tint
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff8a4a4a));
        button.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        // Normal state: dark gray
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3a3a3a));
        button.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}
