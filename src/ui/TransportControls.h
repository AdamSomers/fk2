#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * TransportControls - Play/Pause/Stop buttons for a deck
 *
 * Provides transport control buttons with callbacks for playback control.
 * Play button highlights when active.
 */
class TransportControls : public juce::Component
{
public:
    //==============================================================================
    TransportControls();
    ~TransportControls() override = default;

    //==============================================================================
    // Callbacks for transport actions
    std::function<void()> onPlay;
    std::function<void()> onPause;
    std::function<void()> onStop;

    //==============================================================================
    // Update play button state to show playing status
    void setPlaying(bool isPlaying);

    //==============================================================================
    // Component interface
    void resized() override;

private:
    //==============================================================================
    juce::TextButton playButton { "Play" };
    juce::TextButton pauseButton { "Pause" };
    juce::TextButton stopButton { "Stop" };

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransportControls)
};
