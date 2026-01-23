#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
 * TimeDisplay - Elapsed and remaining time display
 *
 * Shows track position in MM:SS.mmm format:
 * - ELAPSED: Actual file position (rate-independent)
 * - REMAINING: Time until end (rate-adjusted for visual countdown)
 *
 * Call setTime() from UI thread with current/total seconds and playback rate.
 */
class TimeDisplay : public juce::Component
{
public:
    //==============================================================================
    TimeDisplay();
    ~TimeDisplay() override = default;

    //==============================================================================
    /**
     * Update time display
     * @param currentSeconds Current position in seconds
     * @param totalSeconds Total track length in seconds
     * @param playbackRate Current playback rate (for remaining time countdown)
     */
    void setTime(double currentSeconds, double totalSeconds, double playbackRate);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    /**
     * Format time as MM:SS.mmm string
     * @param seconds Time in seconds (can be negative)
     * @return Formatted string like "02:34.567" or "-01:23.456"
     */
    static juce::String formatTime(double seconds);

private:
    //==============================================================================
    double elapsedSeconds = 0.0;
    double remainingSeconds = 0.0;

    // Font for stable-width time display
    juce::Font timeFont { juce::FontOptions(14.0f).withStyle(juce::Font::plain) };

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TimeDisplay)
};
