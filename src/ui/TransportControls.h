#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * TransportControls - Single play/pause toggle button for a deck
 *
 * Consolidated transport control: single button toggles between play and pause.
 * Button is lit (green) when playing, unlit (dark) when paused.
 * Fixed height of 40px - does not scale with component dimensions.
 */
class TransportControls : public juce::Component
{
public:
    //==============================================================================
    TransportControls();
    ~TransportControls() override = default;

    //==============================================================================
    // Callback for play/pause toggle
    std::function<void()> onPlayPause;

    //==============================================================================
    // Update button state to show playing status (lit = playing)
    void setPlaying(bool isPlaying);

    //==============================================================================
    // Fixed button height
    static constexpr int kButtonHeight = 40;

    //==============================================================================
    // Component interface
    void resized() override;

private:
    //==============================================================================
    juce::TextButton playPauseButton { "PLAY" };
    bool currentlyPlaying = false;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransportControls)
};
