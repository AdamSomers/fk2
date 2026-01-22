#include "TransportControls.h"

//==============================================================================
TransportControls::TransportControls()
{
    // Configure play button
    playButton.setClickingTogglesState(false);
    playButton.onClick = [this]()
    {
        if (onPlay)
            onPlay();
    };
    addAndMakeVisible(playButton);

    // Configure pause button
    pauseButton.onClick = [this]()
    {
        if (onPause)
            onPause();
    };
    addAndMakeVisible(pauseButton);

    // Configure stop button
    // Stop pauses in place (does NOT jump to cue - per CONTEXT.md)
    stopButton.onClick = [this]()
    {
        if (onStop)
            onStop();
    };
    addAndMakeVisible(stopButton);

    // Dark button styling (Bitwig-inspired per PROJECT.md)
    auto buttonColor = juce::Colour(0xff2a2a2a);
    auto textColor = juce::Colours::lightgrey;

    for (auto* button : { &playButton, &pauseButton, &stopButton })
    {
        button->setColour(juce::TextButton::buttonColourId, buttonColor);
        button->setColour(juce::TextButton::textColourOffId, textColor);
    }
}

//==============================================================================
void TransportControls::setPlaying(bool isPlaying)
{
    // Highlight play button when playing
    if (isPlaying)
    {
        playButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff4a7a4a)); // Green tint
        playButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        playButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
        playButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}

//==============================================================================
void TransportControls::resized()
{
    // Arrange buttons horizontally with equal spacing
    auto area = getLocalBounds();
    const int buttonWidth = area.getWidth() / 3;
    const int gap = 4;

    playButton.setBounds(area.removeFromLeft(buttonWidth).reduced(gap / 2, 0));
    pauseButton.setBounds(area.removeFromLeft(buttonWidth).reduced(gap / 2, 0));
    stopButton.setBounds(area.reduced(gap / 2, 0));
}
