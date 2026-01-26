#pragma once

#include <JuceHeader.h>

namespace fk2 {

/**
 * Session - Complete app state for save/load functionality
 *
 * Stores:
 * - Deck states (loaded file, position, cue, sync settings)
 * - Track list (file paths)
 * - Audio device preferences
 *
 * Session files use .fk2session extension with JSON format.
 */
class Session {
public:
    /**
     * Per-deck state stored in session
     */
    struct DeckState {
        juce::File trackFile;       // Loaded audio file
        double position = 0.0;      // Playback position in seconds
        double cuePoint = -1.0;     // Cue point (-1.0 = use default)
        bool syncEnabled = false;   // Sync toggle state
        double playbackRate = 1.0;  // Current pitch/rate
    };

    /**
     * Track entry in track list
     */
    struct TrackEntry {
        juce::File file;
        bool isMissing = false;  // Set on load if file doesn't exist
    };

    // Session state
    DeckState deckA;
    DeckState deckB;
    juce::Array<TrackEntry> trackList;
    juce::String audioDeviceName;
    int masterDeck = -1;  // -1=none, 0=A, 1=B
    bool syncModeDownbeat = false;  // false=beat sync, true=downbeat sync

    // Session file reference
    juce::File sessionFile;  // The .fk2session file (empty if unsaved)
    bool isDirty = false;    // True if unsaved changes exist

    // Format version
    static constexpr int kFormatVersion = 1;

    /**
     * Serialize session to JSON var
     */
    juce::var toJson() const;

    /**
     * Deserialize session from JSON var
     * Returns session with isMissing flags set for files that don't exist
     */
    static Session fromJson(const juce::var& json);

    /**
     * Save session to file (atomic write)
     */
    bool saveToFile(const juce::File& file) const;

    /**
     * Load session from file
     * Returns empty session if file doesn't exist or is corrupt
     */
    static Session loadFromFile(const juce::File& file);

    /**
     * Check if session has any missing files
     */
    bool hasMissingFiles() const;

    /**
     * Get list of missing file paths for user notification
     */
    juce::StringArray getMissingFilePaths() const;

    /**
     * Clear session to default state
     */
    void clear();
};

} // namespace fk2
