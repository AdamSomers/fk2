#include "SyncButton.h"

//==============================================================================
SyncButton::SyncButton()
{
    // Configure sync toggle button
    syncToggle.setClickingTogglesState(true);
    syncToggle.onClick = [this]()
    {
        updateSyncButtonAppearance();
        if (onSyncToggled)
            onSyncToggled(syncToggle.getToggleState());
    };
    addAndMakeVisible(syncToggle);

    // Configure master button
    masterButton.onClick = [this]()
    {
        if (onMasterClicked)
            onMasterClicked();
    };
    addAndMakeVisible(masterButton);

    // Initial styling (dark theme, Bitwig-inspired)
    syncToggle.setColour(juce::ToggleButton::textColourId, juce::Colours::lightgrey);
    syncToggle.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff00bfff));  // Blue when on

    masterButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    masterButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);

    updateSyncButtonAppearance();
    updateMasterButtonAppearance();
}

//==============================================================================
void SyncButton::setSyncEnabled(bool enabled)
{
    syncToggle.setToggleState(enabled, juce::dontSendNotification);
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
    if (syncToggle.getToggleState())
    {
        syncToggle.setColour(juce::ToggleButton::textColourId, juce::Colour(0xff00bfff));
    }
    else
    {
        syncToggle.setColour(juce::ToggleButton::textColourId, juce::Colours::lightgrey);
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
void SyncButton::resized()
{
    auto area = getLocalBounds();

    // Layout: SYNC button takes 60% width, M button takes 35%, 5% gap
    int syncWidth = static_cast<int>(area.getWidth() * 0.60f);
    int gapWidth = static_cast<int>(area.getWidth() * 0.05f);
    int masterWidth = area.getWidth() - syncWidth - gapWidth;

    syncToggle.setBounds(area.removeFromLeft(syncWidth));
    area.removeFromLeft(gapWidth);
    masterButton.setBounds(area);
}
