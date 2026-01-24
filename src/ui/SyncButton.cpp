#include "SyncButton.h"

//==============================================================================
SyncButton::SyncButton()
{
    // Configure sync toggle button (using TextButton to avoid checkbox truncation)
    syncToggle.onClick = [this]()
    {
        syncEnabled_ = !syncEnabled_;
        updateSyncButtonAppearance();
        if (onSyncToggled)
            onSyncToggled(syncEnabled_);
    };
    addAndMakeVisible(syncToggle);

    // Configure master button
    masterButton.onClick = [this]()
    {
        if (onMasterClicked)
            onMasterClicked();
    };
    addAndMakeVisible(masterButton);

    // Downbeat toggle (label "Bar" for compact display)
    downbeatToggle.setButtonText("Bar");
    downbeatToggle.setToggleState(false, juce::dontSendNotification);  // Default: beat sync (not downbeat)
    downbeatToggle.onClick = [this]()
    {
        if (onSyncModeChanged)
            onSyncModeChanged(downbeatToggle.getToggleState());
    };
    downbeatToggle.setColour(juce::ToggleButton::textColourId, juce::Colours::lightgrey);
    downbeatToggle.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff00bfff));
    addAndMakeVisible(downbeatToggle);

    // Initial styling (dark theme, Bitwig-inspired)
    syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);

    masterButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    masterButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);

    updateSyncButtonAppearance();
    updateMasterButtonAppearance();
}

//==============================================================================
void SyncButton::setSyncEnabled(bool enabled)
{
    syncEnabled_ = enabled;
    updateSyncButtonAppearance();
}

void SyncButton::setIsMaster(bool isMaster)
{
    isMaster_ = isMaster;
    updateMasterButtonAppearance();
}

//==============================================================================
void SyncButton::updateSyncButtonAppearance()
{
    // Blue tint when sync is enabled
    if (syncEnabled_)
    {
        syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff00bfff));
        syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
        syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}

void SyncButton::updateMasterButtonAppearance()
{
    // Orange when this deck is master
    if (isMaster_)
    {
        masterButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffff8800));
        masterButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        masterButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
        masterButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}

//==============================================================================
void SyncButton::setSyncToDownbeat(bool toDownbeat)
{
    downbeatToggle.setToggleState(toDownbeat, juce::dontSendNotification);
}

bool SyncButton::isSyncToDownbeat() const
{
    return downbeatToggle.getToggleState();
}

//==============================================================================
void SyncButton::resized()
{
    auto area = getLocalBounds();

    // Layout: SYNC (45%) | gap (2px) | Master (30%) | gap (2px) | Bar toggle (remaining)
    int syncWidth = static_cast<int>(area.getWidth() * 0.45f);
    int masterWidth = static_cast<int>(area.getWidth() * 0.30f);
    constexpr int gap = 2;

    syncToggle.setBounds(area.removeFromLeft(syncWidth));
    area.removeFromLeft(gap);
    masterButton.setBounds(area.removeFromLeft(masterWidth));
    area.removeFromLeft(gap);
    downbeatToggle.setBounds(area);  // Takes remaining ~23%
}
