#pragma once

#include <JuceHeader.h>
#include "audio/AudioEngine.h"
#include "ui/DeckComponent.h"
#include "ui/AudioSettingsComponent.h"

//==============================================================================
/**
 * MainComponent - Top-level component for the Fk2 application
 *
 * Inherits from AudioAppComponent to handle audio device setup and callbacks.
 * Owns the AudioEngine which manages the actual audio processing.
 */
class MainComponent : public juce::AudioAppComponent
{
public:
    //==============================================================================
    MainComponent();
    ~MainComponent() override;

    //==============================================================================
    // AudioAppComponent interface
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    //==============================================================================
    void showSettings();
    void loadPreferredDevice();
    void savePreferredDevice();

    //==============================================================================
    // Audio engine owns the deck(s) and coordinates playback
    AudioEngine audioEngine;

    // Deck UI component
    DeckComponent deckComponent;

    // Settings button
    juce::TextButton settingsButton { "Settings" };

    // Application properties for persistent settings
    juce::ApplicationProperties appProperties;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
