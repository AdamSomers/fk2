#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * ScrollingWaveform - Shows zoomed portion with fixed center playhead (CDJ style)
 *
 * Displays a zoomed waveform that scrolls past a fixed center playhead:
 * - Fixed center playhead (white vertical line)
 * - Mouse wheel zoom (2-30 seconds range)
 * - Hover tooltip showing time at cursor
 * - Click-to-seek functionality
 */
class ScrollingWaveform : public juce::Component
{
public:
    //==============================================================================
    explicit ScrollingWaveform(juce::AudioThumbnail& thumbnailRef);
    ~ScrollingWaveform() override = default;

    //==============================================================================
    // Position and length updates
    void setPosition(double seconds);
    void setTrackLength(double seconds);

    // Zoom control (visible duration in seconds, clamped 2-30)
    void setZoomLevel(double seconds);
    double getZoomLevel() const { return zoomLevel; }

    // Color per deck
    void setWaveformColour(juce::Colour c);

    // Get visible range for overview region box
    double getVisibleStart() const;
    double getVisibleEnd() const;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent& event,
                        const juce::MouseWheelDetails& wheel) override;

    //==============================================================================
    // Seek callback - called when user clicks to seek
    std::function<void(double)> onSeek;

private:
    //==============================================================================
    juce::String formatTime(double seconds) const;

    //==============================================================================
    juce::AudioThumbnail& thumbnail;

    double currentPosition = 0.0;    // Playhead position in seconds
    double trackLength = 0.0;        // Total track length in seconds
    double zoomLevel = 10.0;         // Seconds visible in view (adjustable 2-30)
    double hoverTime = -1.0;         // Time at cursor position (-1 if not hovering)

    juce::Colour waveformColour { juce::Colour(0xff00bfff) };  // Default: cyan

    // Zoom limits
    static constexpr double minZoom = 2.0;
    static constexpr double maxZoom = 30.0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScrollingWaveform)
};
