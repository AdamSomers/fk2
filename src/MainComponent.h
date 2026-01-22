#pragma once

#include <JuceHeader.h>
#include "audio/AudioEngine.h"
#include "ui/DeckComponent.h"
#include "ui/MixerComponent.h"
#include "ui/AudioSettingsComponent.h"

//==============================================================================
/**
 * MainComponent - Top-level component for the Fk2 application
 *
 * Inherits from AudioAppComponent to handle audio device setup and callbacks.
 * Owns the AudioEngine which manages the actual audio processing.
 *
 * Layout: Dual decks with center mixer
 *   +--------------------------------------------------+
 *   | [Settings]                                        |
 *   +----------------+------------+--------------------+
 *   |                |   MIXER    |                    |
 *   |    DECK A      |  Vol Vol   |     DECK B         |
 *   |                |  [A] [B]   |                    |
 *   |   [controls]   | [====+===] |   [controls]       |
 *   +----------------+------------+--------------------+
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

    // Dual-deck UI components
    DeckComponent deckComponentA;
    DeckComponent deckComponentB;

    // Center mixer section
    MixerComponent mixerComponent;

    // Settings button
    juce::TextButton settingsButton { "Settings" };

    // Application properties for persistent settings
    juce::ApplicationProperties appProperties;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
