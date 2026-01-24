#include "TransportControls.h"

//==============================================================================
TransportControls::TransportControls()
{
    // Configure play/pause toggle button
    playPauseButton.setClickingTogglesState(false);
    playPauseButton.setTriggeredOnMouseDown(true);  // Fire on button down for tighter timing
    playPauseButton.onClick = [this]()
    {
        if (onPlayPause)
            onPlayPause();
    };
    addAndMakeVisible(playPauseButton);

    // Dark button styling (Bitwig-inspired per PROJECT.md)
    playPauseButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    playPauseButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
}

//==============================================================================
void TransportControls::setPlaying(bool isPlaying)
{
    currentlyPlaying = isPlaying;

    // Update button appearance: lit (green) when playing, unlit when paused
    if (isPlaying)
    {
        playPauseButton.setButtonText("PAUSE");
        playPauseButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a7a4a)); // Green tint
        playPauseButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        playPauseButton.setButtonText("PLAY");
        playPauseButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
        playPauseButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}

//==============================================================================
void TransportControls::resized()
{
    // Fixed height button, centered horizontally
    auto area = getLocalBounds();

    // Use fixed height of kButtonHeight, vertically centered
    int buttonY = (area.getHeight() - kButtonHeight) / 2;
    if (buttonY < 0) buttonY = 0;

    int actualHeight = juce::jmin(kButtonHeight, area.getHeight());

    playPauseButton.setBounds(area.getX(), buttonY, area.getWidth(), actualHeight);
}
