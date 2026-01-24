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
void SyncButton::resized()
{
    auto area = getLocalBounds();

    // Layout: SYNC button takes 65% width, 5% gap, M button takes remainder
    int syncWidth = static_cast<int>(area.getWidth() * 0.65f);
    int gapWidth = static_cast<int>(area.getWidth() * 0.05f);

    syncToggle.setBounds(area.removeFromLeft(syncWidth));
    area.removeFromLeft(gapWidth);
    masterButton.setBounds(area);
}
