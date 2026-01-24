#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * BPMDisplay - Shows dual tempo display: Track Tempo and Playback Tempo
 *
 * Displays:
 * - Track Tempo: Original BPM (from detection or manual entry) in lightgrey
 * - Playback Tempo: Track Tempo * playback rate in accent blue
 * - Low confidence indicator ("?" in orange) for Track Tempo only
 *
 * Editing:
 * - Double-click Track Tempo to edit the base BPM
 * - Double-click Playback Tempo to set desired tempo (adjusts rate slider)
 * - +/- buttons adjust Track Tempo by 0.1 BPM
 * - Valid range: 55-190 BPM for Track Tempo
 *
 * Call setTrackTempo() when track changes, setPlaybackRate() from pitch fader.
 */
class BPMDisplay : public juce::Component,
                   public juce::Label::Listener
{
public:
    //==============================================================================
    BPMDisplay();
    ~BPMDisplay() override = default;

    //==============================================================================
    /**
     * Set the original track BPM (manual entry or detected)
     * @param bpm Base BPM value
     */
    void setTrackTempo(double bpm);

    /**
     * Update playback rate from pitch fader
     * @param rate Current playback rate (1.0 = normal speed)
     */
    void setPlaybackRate(double rate);

    /**
     * Get the track tempo (base BPM)
     * @return Track tempo value
     */
    double getTrackTempo() const;

    /**
     * Get the playback tempo (track tempo * rate)
     * @return Playback tempo value
     */
    double getPlaybackTempo() const;

    /**
     * Set low confidence indicator (Phase 4 BPM detection)
     * When true, displays visual feedback on Track Tempo that BPM may need verification
     * @param isLow True if detection confidence < 0.7
     */
    void setLowConfidence(bool isLow);

    //==============================================================================
    // Callback for manual Track Tempo changes (set by DeckComponent)
    std::function<void(double)> onTrackTempoChanged;

    // Callback for manual Playback Tempo changes (set by DeckComponent)
    // Receives the new desired playback tempo - DeckComponent converts to rate
    std::function<void(double)> onPlaybackTempoChanged;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Label::Listener interface
    void labelTextChanged(juce::Label* labelThatHasChanged) override;

private:
    //==============================================================================
    void updateLabels();
    void adjustBpm(double delta);

    //==============================================================================
    // BPM validation constants
    static constexpr double kMinBpm = 55.0;
    static constexpr double kMaxBpm = 190.0;
    static constexpr double kFineTuneStep = 0.1;

    //==============================================================================
    double trackTempo_ = 120.0;      // Original track BPM
    double playbackRate_ = 1.0;      // Current pitch/speed adjustment
    double previousValidBPM_ = 120.0;  // For reverting invalid edits

    bool lowConfidence_ = false;     // True when BPM detection confidence < 0.7
    bool isUpdating_ = false;        // Guard flag to prevent callback loops

    // Dual display labels
    juce::Label trackHeaderLabel;    // "Track" header
    juce::Label trackBpmLabel;       // Track BPM value (editable)
    juce::Label playbackHeaderLabel; // "Playback" header
    juce::Label playbackBpmLabel;    // Playback BPM value (editable, accent color)

    juce::TextButton plusButton { "+" };
    juce::TextButton minusButton { "-" };

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BPMDisplay)
};
