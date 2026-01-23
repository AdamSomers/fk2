#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
 * BPMDisplay - Shows BPM adjusted for playback rate
 *
 * Displays:
 * - Base BPM (from manual entry for now, Phase 4 adds detection)
 * - Adjusted BPM = baseBPM * playbackRate (one decimal place)
 *
 * Call setBaseBPM() when track changes, setPlaybackRate() from pitch fader.
 */
class BPMDisplay : public juce::Component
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
    void setBaseBPM(double bpm);

    /**
     * Update playback rate from pitch fader
     * @param rate Current playback rate (1.0 = normal speed)
     */
    void setPlaybackRate(double rate);

    /**
     * Get the adjusted BPM (base * rate)
     * @return Adjusted BPM value
     */
    double getAdjustedBPM() const;

    /**
     * Set low confidence indicator (Phase 4 BPM detection)
     * When true, displays visual feedback that BPM may need verification
     * @param isLow True if detection confidence < 0.7
     */
    void setLowConfidence(bool isLow);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    //==============================================================================
    void updateLabel();

    //==============================================================================
    double baseBPM = 120.0;      // Original track BPM
    double playbackRate = 1.0;   // Current pitch/speed adjustment

    bool isEditing = false;      // For future manual entry support
    bool lowConfidence = false;  // True when BPM detection confidence < 0.7

    juce::Label bpmLabel;        // Displays the BPM value

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BPMDisplay)
};
