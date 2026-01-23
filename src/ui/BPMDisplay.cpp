#include "BPMDisplay.h"

//==============================================================================
BPMDisplay::BPMDisplay()
{
    // Configure BPM label
    bpmLabel.setJustificationType(juce::Justification::centred);
    bpmLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    bpmLabel.setFont(juce::FontOptions(18.0f));
    addAndMakeVisible(bpmLabel);

    // Set initial display
    updateLabel();
}

//==============================================================================
void BPMDisplay::setBaseBPM(double bpm)
{
    baseBPM = bpm;
    updateLabel();
}

//==============================================================================
void BPMDisplay::setPlaybackRate(double rate)
{
    playbackRate = rate;
    updateLabel();
}

//==============================================================================
double BPMDisplay::getAdjustedBPM() const
{
    return baseBPM * playbackRate;
}

//==============================================================================
void BPMDisplay::setLowConfidence(bool isLow)
{
    lowConfidence = isLow;
    updateLabel();
}

//==============================================================================
void BPMDisplay::updateLabel()
{
    double adjusted = getAdjustedBPM();
    // Format with one decimal place per user preference
    juce::String text = juce::String(adjusted, 1);
    // Add "?" suffix for low confidence indication
    if (lowConfidence)
        text += "?";
    bpmLabel.setText(text, juce::dontSendNotification);

    // Change text color to indicate confidence
    if (lowConfidence)
        bpmLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff9933)); // Orange for uncertain
    else
        bpmLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
}

//==============================================================================
void BPMDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark background matching deck style
    g.setColour(juce::Colour(0xff1a1a1a));
    g.fillRect(bounds);

    // "BPM" label at top in smaller font
    auto labelArea = bounds.removeFromTop(16.0f);
    g.setColour(juce::Colour(0xff888888));
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("BPM", labelArea, juce::Justification::centred);
}

//==============================================================================
void BPMDisplay::resized()
{
    auto bounds = getLocalBounds();

    // Small label area at top for "BPM" text (drawn in paint)
    bounds.removeFromTop(16);

    // bpmLabel takes remaining space
    bpmLabel.setBounds(bounds);
}
