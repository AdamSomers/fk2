#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * OverviewWaveform - Shows entire track with playhead marker and region box
 *
 * Displays the full waveform with:
 * - Playhead position as vertical white line
 * - Region box showing visible area in scrolling view
 * - Click-to-seek functionality
 * - Hover tooltip showing time at cursor position
 */
class OverviewWaveform : public juce::Component
{
public:
    //==============================================================================
    explicit OverviewWaveform(juce::AudioThumbnail& thumbnailRef);
    ~OverviewWaveform() override = default;

    //==============================================================================
    // Position updates
    void setPosition(double seconds);
    void setTrackLength(double seconds);
    void setVisibleRange(double start, double end);
    void setWaveformColour(juce::Colour c);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

    //==============================================================================
    // Seek callback - called when user clicks to seek
    std::function<void(double)> onSeek;

    // Phase 6: Cue point for rendering marker
    void setCuePoint(double seconds);

private:
    //==============================================================================
    juce::String formatTime(double seconds) const;

    //==============================================================================
    juce::AudioThumbnail& thumbnail;

    double currentPosition = 0.0;   // Playhead position in seconds
    double trackLength = 0.0;       // Total track length in seconds
    double visibleStart = 0.0;      // Start of visible region in scrolling view
    double visibleEnd = 10.0;       // End of visible region in scrolling view
    double hoverTime = -1.0;        // Time at cursor position (-1 if not hovering)

    juce::Colour waveformColour { juce::Colour(0xff00bfff) };  // Default: cyan

    // Phase 6: Cue point for marker rendering
    double cuePoint = -1.0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverviewWaveform)
};
