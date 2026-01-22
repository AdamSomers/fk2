#pragma once

#include <JuceHeader.h>
#include "TransportControls.h"
#include "PitchFader.h"
#include "../audio/DeckAudioSource.h"

//==============================================================================
/**
 * Deck identity for visual differentiation
 */
enum class DeckId { A, B };

//==============================================================================
/**
 * DeckComponent - Main deck UI with file loading and playback controls
 *
 * Combines TransportControls, PitchFader, and file loading via drag-drop
 * or file picker. Implements keyboard shortcut (Space bar = play/pause).
 * Displays deck identity (A/B) for visual clarity in dual-deck layout.
 */
class DeckComponent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      public juce::Timer
{
public:
    //==============================================================================
    DeckComponent(DeckAudioSource* deckSource, DeckId id);
    ~DeckComponent() override = default;

    //==============================================================================
    // Load a track file
    void loadTrack(const juce::File& file);

    //==============================================================================
    // Keyboard handling (Space bar = play/pause)
    bool keyPressed(const juce::KeyPress& key) override;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // FileDragAndDropTarget interface
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    //==============================================================================
    // Timer callback for UI updates
    void timerCallback() override;

private:
    //==============================================================================
    void updatePlayingState();
    void showFileChooser();
    bool isAcceptedAudioFormat(const juce::String& filename);

    //==============================================================================
    DeckAudioSource* deckAudioSource;  // Not owned
    DeckId deckId;

    TransportControls transportControls;
    PitchFader pitchFader;
    juce::TextButton loadButton { "Load" };
    juce::Label trackNameLabel;

    // File chooser must persist during async operation
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Visual feedback for drag-drop
    bool isDragOver = false;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeckComponent)
};
