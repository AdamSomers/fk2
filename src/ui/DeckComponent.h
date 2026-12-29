#pragma once

#include <JuceHeader.h>
#include "TransportControls.h"
#include "PitchFader.h"
#include "WaveformView.h"
#include "TimeDisplay.h"
#include "BPMDisplay.h"
#include "SyncButton.h"
#include "../audio/DeckAudioSource.h"
#include "../audio/BpmDetector.h"
#include "../audio/TrackMetadata.h"
#include "../audio/BeatGrid.h"
#include "../audio/SyncManager.h"

// Forward declaration
class AudioEngine;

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
 *
 * Phase 3 additions: WaveformView, LevelMeter, TimeDisplay, BPMDisplay
 */
class DeckComponent : public juce::Component,
                      public juce::FileDragAndDropTarget,
                      public juce::DragAndDropTarget,
                      public juce::Timer,
                      private fk2::BeatGrid::Listener
{
public:
    //==============================================================================
    // Fixed deck height (10 margin + 30 top + 5 gap + 145 waveform + 5 gap + 86 info + 5 gap + 40 transport + 10 margin)
    static constexpr int kDeckHeight = 336;

    //==============================================================================
    DeckComponent(DeckAudioSource* deckSource, AudioEngine* engine, DeckId id);
    ~DeckComponent() override = default;

    //==============================================================================
    // Initialize waveform after AudioFormatManager is available
    void initializeWaveform(juce::AudioFormatManager& formatManager);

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
    // FileDragAndDropTarget interface (external files from OS)
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    //==============================================================================
    // DragAndDropTarget interface (internal drags from track list)
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails& details) override;
    void itemDragExit(const SourceDetails& details) override;
    void itemDropped(const SourceDetails& details) override;

    //==============================================================================
    // Timer callback for UI updates
    void timerCallback() override;

    //==============================================================================
    // Reset beat grid - re-runs BPM detection and clears sidecar
    void resetBeatGrid();

    //==============================================================================
    // Session state accessors
    const juce::File& getCurrentFile() const { return currentFile; }
    double getCuePoint() const { return cuePoint; }
    void setCuePoint(double seconds);
    void setPlaybackRate(double rate);  // moves the pitch fader too; turns sync off

    //==============================================================================
    // Callback for retrieving track files from track list (set by MainComponent)
    std::function<juce::File(int)> onGetTrackFile;

    // Called when a track has loaded, and when its BPM or grid changes
    std::function<void(const juce::File&)> onTrackLoaded;
    std::function<void(const juce::File&)> onTrackAnalysisChanged;

private:
    //==============================================================================
    void updatePlayingState();
    void showFileChooser();
    bool isAcceptedAudioFormat(const juce::String& filename);
    fk2::TrackMetadata analyzeTrack(const juce::File& file, double existingCuePoint);  // detect BPM and save sidecar
    void applyBeatGrid(const fk2::TrackMetadata& metadata);
    void beatGridChanged(const fk2::BeatGrid& grid) override;  // keeps the audio thread's copy current
    void saveCurrentBeatGrid();  // Save beat grid to sidecar file
    fk2::DeckIndex getDeckIndex() const;  // Convert DeckId to DeckIndex for sync
    void handlePlay();  // Play with quantized launch support

    //==============================================================================
    DeckAudioSource* deckAudioSource;  // Not owned
    AudioEngine* audioEngine;          // Not owned - for accessing meter levels
    DeckId deckId;

    TransportControls transportControls;
    PitchFader pitchFader;
    juce::TextButton loadButton { "Load" };
    juce::Label trackNameLabel;

    // Phase 3 visualization components
    std::unique_ptr<WaveformView> waveformView;  // Created after formatManager available
    // Note: LevelMeter moved to MixerComponent for consolidated mixer layout
    TimeDisplay timeDisplay;
    BPMDisplay bpmDisplay;

    // File chooser must persist during async operation
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Visual feedback for drag-drop
    bool isDragOver = false;

    // Waveform color based on deck identity
    juce::Colour waveformColour;

    // Phase 4: BPM detection and beat grid
    std::unique_ptr<fk2::BeatGrid> beatGrid;
    juce::File currentFile;  // Track loaded file for re-analyze
    juce::TextButton resetBpmButton { "Reset" };

    // Phase 5: Sync controls
    SyncButton syncButton;

    // Cue point state
    juce::TextButton cueButton { "CUE" };
    double cuePoint = -1.0;  // Current cue position (-1.0 = use first beat)
    void handleCueButton();
    void saveCuePointToSidecar();

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeckComponent)
};
