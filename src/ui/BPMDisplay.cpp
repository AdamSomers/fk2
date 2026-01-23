#include "BPMDisplay.h"

//==============================================================================
BPMDisplay::BPMDisplay()
{
    // Configure BPM label - double-click to edit
    bpmLabel.setJustificationType(juce::Justification::centred);
    bpmLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    bpmLabel.setFont(juce::FontOptions(18.0f));
    bpmLabel.setEditable(false, true);  // Not single-click, yes double-click to edit
    bpmLabel.addListener(this);
    addAndMakeVisible(bpmLabel);

    // Configure +/- fine-tune buttons
    plusButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    plusButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    plusButton.onClick = [this]() { adjustBpm(kFineTuneStep); };
    addAndMakeVisible(plusButton);

    minusButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    minusButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    minusButton.onClick = [this]() { adjustBpm(-kFineTuneStep); };
    addAndMakeVisible(minusButton);

    // Set initial display
    updateLabel();
}

//==============================================================================
void BPMDisplay::setBaseBPM(double bpm)
{
    baseBPM = bpm;
    previousValidBPM = bpm;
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
void BPMDisplay::adjustBpm(double delta)
{
    double newBpm = baseBPM + delta;

    // Clamp to valid range
    newBpm = juce::jlimit(kMinBpm, kMaxBpm, newBpm);

    if (std::abs(newBpm - baseBPM) > 0.001)  // Only update if changed
    {
        baseBPM = newBpm;
        previousValidBPM = newBpm;
        lowConfidence = false;  // Clear low confidence when user adjusts
        updateLabel();

        if (onBpmManuallyChanged)
            onBpmManuallyChanged(baseBPM);
    }
}

//==============================================================================
void BPMDisplay::labelTextChanged(juce::Label* labelThatHasChanged)
{
    if (labelThatHasChanged == &bpmLabel)
    {
        // Parse the entered value
        double newBpm = bpmLabel.getText().getDoubleValue();

        // Validate range
        if (newBpm >= kMinBpm && newBpm <= kMaxBpm)
        {
            baseBPM = newBpm;
            previousValidBPM = newBpm;
            lowConfidence = false;  // Clear low confidence when user edits

            if (onBpmManuallyChanged)
                onBpmManuallyChanged(baseBPM);
        }
        else
        {
            // Revert to previous valid BPM if out of range
            baseBPM = previousValidBPM;
        }

        updateLabel();
    }
}

//==============================================================================
void BPMDisplay::updateLabel()
{
    // Don't update text while user is editing - it cancels the edit
    if (bpmLabel.isBeingEdited())
        return;

    double adjusted = getAdjustedBPM();
    // Format with one decimal place per user preference
    juce::String text = juce::String(adjusted, 1);
    // Add "?" suffix for low confidence indication
    if (lowConfidence)
        text += "?";
    bpmLabel.setText(text, juce::dontSendNotification);

    // Change text color to indicate confidence
    if (lowConfidence)
        bpmLabel.setColour(juce::Label::textColourId, juce::Colour(0xffffaa00)); // Orange for uncertain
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
    auto labelArea = bounds.removeFromTop(14.0f);
    g.setColour(juce::Colour(0xff888888));
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("BPM", labelArea, juce::Justification::centred);
}

//==============================================================================
void BPMDisplay::resized()
{
    auto bounds = getLocalBounds();

    // Small label area at top for "BPM" text (drawn in paint)
    bounds.removeFromTop(14);

    // Layout: [-] [bpmLabel] [+] with buttons at bottom
    constexpr int buttonWidth = 20;
    constexpr int buttonHeight = 16;

    // Get the content area
    auto contentArea = bounds.reduced(2, 0);

    // Position buttons at bottom of content area
    auto buttonRow = contentArea.removeFromBottom(buttonHeight);

    // Minus button on left
    minusButton.setBounds(buttonRow.removeFromLeft(buttonWidth));
    // Plus button on right
    plusButton.setBounds(buttonRow.removeFromRight(buttonWidth));

    // bpmLabel takes remaining center area (with some padding from buttons)
    contentArea.removeFromBottom(2);
    bpmLabel.setBounds(contentArea);
}
