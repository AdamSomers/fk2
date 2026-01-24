#include "BPMDisplay.h"

//==============================================================================
BPMDisplay::BPMDisplay()
{
    // Configure Track header label
    trackHeaderLabel.setText("Track", juce::dontSendNotification);
    trackHeaderLabel.setJustificationType(juce::Justification::centred);
    trackHeaderLabel.setColour(juce::Label::textColourId, juce::Colour(0xff888888));
    trackHeaderLabel.setFont(juce::FontOptions(10.0f));
    addAndMakeVisible(trackHeaderLabel);

    // Configure Track BPM label - double-click to edit
    trackBpmLabel.setJustificationType(juce::Justification::centred);
    trackBpmLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    trackBpmLabel.setFont(juce::FontOptions(14.0f));
    trackBpmLabel.setEditable(false, true);  // Not single-click, yes double-click to edit
    trackBpmLabel.addListener(this);
    addAndMakeVisible(trackBpmLabel);

    // Configure Playback header label
    playbackHeaderLabel.setText("Playback", juce::dontSendNotification);
    playbackHeaderLabel.setJustificationType(juce::Justification::centred);
    playbackHeaderLabel.setColour(juce::Label::textColourId, juce::Colour(0xff888888));
    playbackHeaderLabel.setFont(juce::FontOptions(10.0f));
    addAndMakeVisible(playbackHeaderLabel);

    // Configure Playback BPM label - double-click to edit, accent blue color
    playbackBpmLabel.setJustificationType(juce::Justification::centred);
    playbackBpmLabel.setColour(juce::Label::textColourId, juce::Colour(0xff00bfff));  // Accent blue
    playbackBpmLabel.setFont(juce::FontOptions(14.0f));
    playbackBpmLabel.setEditable(false, true);  // Not single-click, yes double-click to edit
    playbackBpmLabel.addListener(this);
    addAndMakeVisible(playbackBpmLabel);

    // Configure +/- fine-tune buttons (adjust Track Tempo)
    plusButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    plusButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    plusButton.onClick = [this]() { adjustBpm(kFineTuneStep); };
    addAndMakeVisible(plusButton);

    minusButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    minusButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    minusButton.onClick = [this]() { adjustBpm(-kFineTuneStep); };
    addAndMakeVisible(minusButton);

    // Set initial display
    updateLabels();
}

//==============================================================================
void BPMDisplay::setTrackTempo(double bpm)
{
    if (isUpdating_) return;

    trackTempo_ = bpm;
    previousValidBPM_ = bpm;
    updateLabels();
}

//==============================================================================
void BPMDisplay::setPlaybackRate(double rate)
{
    if (isUpdating_) return;

    playbackRate_ = rate;
    updateLabels();
}

//==============================================================================
double BPMDisplay::getTrackTempo() const
{
    return trackTempo_;
}

//==============================================================================
double BPMDisplay::getPlaybackTempo() const
{
    return trackTempo_ * playbackRate_;
}

//==============================================================================
void BPMDisplay::setLowConfidence(bool isLow)
{
    lowConfidence_ = isLow;
    updateLabels();
}

//==============================================================================
void BPMDisplay::adjustBpm(double delta)
{
    double newBpm = trackTempo_ + delta;

    // Clamp to valid range
    newBpm = juce::jlimit(kMinBpm, kMaxBpm, newBpm);

    if (std::abs(newBpm - trackTempo_) > 0.001)  // Only update if changed
    {
        trackTempo_ = newBpm;
        previousValidBPM_ = newBpm;
        lowConfidence_ = false;  // Clear low confidence when user adjusts
        updateLabels();

        if (onTrackTempoChanged)
            onTrackTempoChanged(trackTempo_);
    }
}

//==============================================================================
void BPMDisplay::labelTextChanged(juce::Label* labelThatHasChanged)
{
    if (isUpdating_) return;

    isUpdating_ = true;

    if (labelThatHasChanged == &trackBpmLabel)
    {
        // User edited Track Tempo
        double newBpm = trackBpmLabel.getText().getDoubleValue();

        // Validate range
        if (newBpm >= kMinBpm && newBpm <= kMaxBpm)
        {
            trackTempo_ = newBpm;
            previousValidBPM_ = newBpm;
            lowConfidence_ = false;  // Clear low confidence when user edits

            if (onTrackTempoChanged)
                onTrackTempoChanged(trackTempo_);
        }
        else
        {
            // Revert to previous valid BPM if out of range
            trackTempo_ = previousValidBPM_;
        }

        updateLabels();
    }
    else if (labelThatHasChanged == &playbackBpmLabel)
    {
        // User edited Playback Tempo - need to adjust rate
        double newPlaybackTempo = playbackBpmLabel.getText().getDoubleValue();

        // Validate: playback tempo should be reasonable
        // With rate limits 0.5-1.5, playback range is roughly trackTempo*0.5 to trackTempo*1.5
        double minPlayback = trackTempo_ * 0.5;
        double maxPlayback = trackTempo_ * 1.5;

        if (newPlaybackTempo >= minPlayback && newPlaybackTempo <= maxPlayback && trackTempo_ > 0.0)
        {
            // Calculate the new rate needed
            double requiredRate = newPlaybackTempo / trackTempo_;

            // Clamp rate to valid range (0.5 to 1.5 = +/- 50%)
            requiredRate = juce::jlimit(0.5, 1.5, requiredRate);

            // Notify DeckComponent to update rate slider
            if (onPlaybackTempoChanged)
                onPlaybackTempoChanged(newPlaybackTempo);
        }

        // Always refresh display (rate will be updated via setPlaybackRate callback)
        updateLabels();
    }

    isUpdating_ = false;
}

//==============================================================================
void BPMDisplay::updateLabels()
{
    // Guard against recursive updates and don't update while editing
    if (isUpdating_) return;
    if (trackBpmLabel.isBeingEdited() || playbackBpmLabel.isBeingEdited()) return;

    isUpdating_ = true;

    // Update Track Tempo label
    juce::String trackText = juce::String(trackTempo_, 2);
    if (lowConfidence_)
        trackText += "?";
    trackBpmLabel.setText(trackText, juce::dontSendNotification);

    // Change track text color to indicate confidence
    if (lowConfidence_)
        trackBpmLabel.setColour(juce::Label::textColourId, juce::Colour(0xffffaa00)); // Orange for uncertain
    else
        trackBpmLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);

    // Update Playback Tempo label (always in accent blue)
    double playbackTempo = getPlaybackTempo();
    playbackBpmLabel.setText(juce::String(playbackTempo, 2), juce::dontSendNotification);
    playbackBpmLabel.setColour(juce::Label::textColourId, juce::Colour(0xff00bfff));  // Accent blue

    isUpdating_ = false;
}

//==============================================================================
void BPMDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark background matching deck style
    g.setColour(juce::Colour(0xff1a1a1a));
    g.fillRect(bounds);
}

//==============================================================================
void BPMDisplay::resized()
{
    auto bounds = getLocalBounds();

    // Layout constants for compact dual display
    constexpr int headerHeight = 12;
    constexpr int valueHeight = 18;
    constexpr int gap = 2;
    constexpr int buttonHeight = 16;
    constexpr int buttonWidth = 20;

    // Reduce padding for tighter layout
    auto contentArea = bounds.reduced(2, 2);

    // Track header
    trackHeaderLabel.setBounds(contentArea.removeFromTop(headerHeight));

    // Track BPM value
    trackBpmLabel.setBounds(contentArea.removeFromTop(valueHeight));

    contentArea.removeFromTop(gap);

    // Playback header
    playbackHeaderLabel.setBounds(contentArea.removeFromTop(headerHeight));

    // Playback BPM value
    playbackBpmLabel.setBounds(contentArea.removeFromTop(valueHeight));

    contentArea.removeFromTop(gap);

    // Button row at bottom
    auto buttonRow = contentArea.removeFromTop(buttonHeight);

    // Center the buttons with some spacing
    int totalButtonWidth = buttonWidth * 2 + 10;  // Two buttons plus spacing
    int startX = (buttonRow.getWidth() - totalButtonWidth) / 2;

    minusButton.setBounds(buttonRow.getX() + startX, buttonRow.getY(), buttonWidth, buttonHeight);
    plusButton.setBounds(buttonRow.getX() + startX + buttonWidth + 10, buttonRow.getY(), buttonWidth, buttonHeight);
}
