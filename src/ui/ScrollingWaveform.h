#pragma once

#include <JuceHeader.h>
#include "../audio/BeatGrid.h"

//==============================================================================
/**
 * ScrollingWaveform - Shows zoomed portion with fixed center playhead (CDJ style)
 *
 * Displays a zoomed waveform that scrolls past a fixed center playhead:
 * - Fixed center playhead (white vertical line)
 * - Mouse wheel zoom (2-30 seconds range)
 *
 * Note: Click-to-seek and hover tooltip are on OverviewWaveform instead,
 * since the overview shows the full track and is the appropriate place for seeking.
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

    // Phase 4: Set beat grid for rendering (not owned, set by DeckComponent)
    void setBeatGrid(fk2::BeatGrid* grid);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void mouseWheelMove(const juce::MouseEvent& event,
                        const juce::MouseWheelDetails& wheel) override;

private:
    //==============================================================================
    void drawBeatGrid(juce::Graphics& g);

    //==============================================================================
    juce::AudioThumbnail& thumbnail;

    double currentPosition = 0.0;    // Playhead position in seconds
    double trackLength = 0.0;        // Total track length in seconds
    double zoomLevel = 10.0;         // Seconds visible in view (adjustable 2-30)

    juce::Colour waveformColour { juce::Colour(0xff00bfff) };  // Default: cyan

    // Phase 4: Beat grid for rendering (not owned)
    fk2::BeatGrid* beatGrid = nullptr;

    // Zoom limits
    static constexpr double minZoom = 2.0;
    static constexpr double maxZoom = 30.0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScrollingWaveform)
};
