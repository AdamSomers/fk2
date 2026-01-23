#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * BPMDisplay - Shows BPM adjusted for playback rate with editing support
 *
 * Displays:
 * - Base BPM (from detection or manual entry)
 * - Adjusted BPM = baseBPM * playbackRate (one decimal place)
 * - Low confidence indicator ("?" in orange)
 *
 * Editing:
 * - Double-click BPM value to edit manually
 * - +/- buttons for fine-tuning by 0.1 BPM
 * - Valid range: 55-190 BPM
 *
 * Call setBaseBPM() when track changes, setPlaybackRate() from pitch fader.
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
    // Callback for manual BPM changes (set by DeckComponent)
    std::function<void(double)> onBpmManuallyChanged;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Label::Listener interface
    void labelTextChanged(juce::Label* labelThatHasChanged) override;

private:
    //==============================================================================
    void updateLabel();
    void adjustBpm(double delta);

    //==============================================================================
    // BPM validation constants
    static constexpr double kMinBpm = 55.0;
    static constexpr double kMaxBpm = 190.0;
    static constexpr double kFineTuneStep = 0.1;

    //==============================================================================
    double baseBPM = 120.0;      // Original track BPM
    double playbackRate = 1.0;   // Current pitch/speed adjustment
    double previousValidBPM = 120.0;  // For reverting invalid edits

    bool isEditing = false;      // For future manual entry support
    bool lowConfidence = false;  // True when BPM detection confidence < 0.7

    juce::Label bpmLabel;        // Displays the BPM value (double-click to edit)
    juce::TextButton plusButton { "+" };
    juce::TextButton minusButton { "-" };

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BPMDisplay)
};
