#pragma once

#include <JuceHeader.h>
#include "audio/AudioEngine.h"
#include "audio/Session.h"
#include "ui/DeckComponent.h"
#include "ui/MixerComponent.h"
#include "ui/AudioSettingsComponent.h"
#include "ui/TrackListComponent.h"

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

    //==============================================================================
    // Settings dialog (public for menu bar access)
    void showSettings();

private:
    //==============================================================================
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

    // Track list panel with cosmetic divider
    TrackListComponent trackListComponent;
    juce::Component resizerBar;  // Cosmetic divider between decks and track list

    // Session state
    fk2::Session currentSession;
    std::unique_ptr<juce::FileChooser> sessionChooser;
    bool isApplyingSession = false;  // Flag to prevent auto-save during session load

    // Session management methods
    void newSession();
    void saveSession();
    void saveSessionAs();
    void loadSession();
    void saveCurrentSession();
    void captureSessionState();
    void applySessionState();
    void loadTrackToAvailableDeck(const juce::File& file);
    void markSessionDirty();
    bool keyPressed(const juce::KeyPress& key) override;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
