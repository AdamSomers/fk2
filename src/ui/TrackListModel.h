#pragma once

#include <JuceHeader.h>
#include <functional>
#include "../audio/BackgroundAnalyzer.h"

/**
 * TrackListModel - Data model for track list TableListBox
 *
 * Manages track entries with filename, BPM, and duration.
 * Supports add, remove, reorder, and double-click to load.
 */
class TrackListModel : public juce::TableListBoxModel
{
public:
    struct TrackInfo {
        juce::File file;
        juce::String filename;
        double bpm = 0.0;
        double duration = 0.0;
        bool isAnalyzing = false;  // BPM detection is queued or running
        bool isMissing = false;  // True if file doesn't exist
        int loadedOnDeck = -1;   // -1=none, 0=A, 1=B
    };

    TrackListModel();

    // TableListBoxModel interface
    int getNumRows() override;
    void paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
    void paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
    void cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent& e) override;
    void cellClicked(int rowNumber, int columnId, const juce::MouseEvent& e) override;
    void deleteKeyPressed(int lastRowSelected) override;
    void backgroundClicked(const juce::MouseEvent&) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>& selectedRows) override;

    // Track management
    void addTrack(const juce::File& file);
    void addTracksFromDirectory(const juce::File& directory);
    void removeTrack(int index);
    void moveTrack(int fromIndex, int toIndex);
    void clear();

    // Get track info
    const TrackInfo* getTrack(int index) const;
    const juce::Array<TrackInfo>& getTracks() const { return tracks; }

    // Mark track as loaded on deck
    void setTrackLoadedOnDeck(const juce::File& file, int deckIndex);
    void clearDeckLoaded(int deckIndex);

    // Show finished background analysis now (normally the message loop does this)
    void deliverAnalysisResults() { analyzer.deliverResults(); }

    // Re-read a track's BPM from its sidecar file
    void refreshTrackMetadata(const juce::File& file);

    // Set table reference for updates
    void setTable(juce::TableListBox* t) { table = t; }

    // Callbacks
    std::function<void(int, const juce::File&)> onTrackDoubleClicked;
    std::function<void(int)> onTrackRemoved;
    std::function<void()> onTracksChanged;
    std::function<void(int, juce::Point<int>)> onRightClick;

private:
    void analysisFinished(const juce::File& file, const fk2::BpmResult& result);
    static juce::String formatDuration(double seconds);
    static bool isLosslessAudioFile(const juce::File& file);

    juce::Array<TrackInfo> tracks;
    juce::TableListBox* table = nullptr;
    fk2::BackgroundAnalyzer analyzer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackListModel)
};
