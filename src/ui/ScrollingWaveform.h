#pragma once

#include <JuceHeader.h>
#include "../audio/BeatGrid.h"
#include <functional>

//==============================================================================
/**
 * ScrollingWaveform - Shows zoomed portion with fixed center playhead (CDJ style)
 *
 * Displays a zoomed waveform that scrolls past a fixed center playhead:
 * - Fixed center playhead (white vertical line)
 * - Mouse wheel zoom (0.5-30 seconds range)
 *
 * Beat grid editing:
 * - Drag beat markers to shift grid offset
 * - Right-click beat marker to set as downbeat (beat 1)
 *
 * Note: Click-to-seek and hover tooltip are on OverviewWaveform instead,
 * since the overview shows the full track and is the appropriate place for seeking.
 */
class ScrollingWaveform : public juce::Component,
                          private juce::Timer
{
public:
    //==============================================================================
    explicit ScrollingWaveform(juce::AudioThumbnail& thumbnailRef);
    ~ScrollingWaveform() override = default;

    //==============================================================================
    // Position and length updates
    void setPosition(double seconds);
    void setTrackLength(double seconds);

    // Zoom control (visible duration in seconds, clamped 0.5-30)
    void setZoomLevel(double seconds);
    double getZoomLevel() const { return zoomLevel; }

    // Color per deck
    void setWaveformColour(juce::Colour c);

    // Get visible range for overview region box
    double getVisibleStart() const;
    double getVisibleEnd() const;

    // Phase 4: Set beat grid for rendering and editing (not owned, set by DeckComponent)
    void setBeatGrid(fk2::BeatGrid* grid);

    // Phase 6: Cue point for rendering marker
    void setCuePoint(double seconds);
    double getCuePoint() const { return cuePoint; }

    // Callback when grid is modified (for auto-save)
    std::function<void()> onGridChanged;

    // Callback for seek (position in seconds)
    std::function<void(double)> onSeek;

    // Callback for BPM adjustment (delta in BPM)
    std::function<void(double)> onBpmAdjust;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void mouseWheelMove(const juce::MouseEvent& event,
                        const juce::MouseWheelDetails& wheel) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

private:
    //==============================================================================
    void drawBeatGrid(juce::Graphics& g);
    void drawCueMarker(juce::Graphics& g);
    int findBeatAtPosition(int x) const;
    void showBeatContextMenu(const juce::MouseEvent& event);

    //==============================================================================
    juce::AudioThumbnail& thumbnail;

    double currentPosition = 0.0;    // Playhead position in seconds
    double trackLength = 0.0;        // Total track length in seconds
    double zoomLevel = 10.0;         // Seconds visible in view (adjustable 0.5-30)

    juce::Colour waveformColour { juce::Colour(0xff00bfff) };  // Default: cyan

    // Phase 4: Beat grid for rendering and editing (not owned)
    fk2::BeatGrid* beatGrid = nullptr;

    // Phase 6: Cue point for marker rendering
    double cuePoint = -1.0;

    // Drag state for beat marker shifting
    bool isDraggingBeat = false;
    int draggedBeatIndex = -1;
    int dragStartX = 0;
    double dragStartTime = 0.0;  // firstBeatTime at drag start

    // Seek state for click+drag seeking
    bool isSeeking = false;
    double seekStartPosition = 0.0;  // Playback position when drag started

    // BPM adjustment state (Shift+Cmd drag)
    bool isAdjustingBpm = false;
    int dragStartY = 0;
    double bpmAtDragStart = 0.0;

    // Ballistics/momentum scrolling
    double velocity = 0.0;           // Current velocity in seconds per frame
    double lastDragX = 0.0;          // Last drag position for velocity calculation
    juce::int64 lastDragTime = 0;    // Time of last drag event
    static constexpr double kDamping = 0.92;        // Velocity multiplier per frame (0.9-0.98 typical)
    static constexpr double kVelocityThreshold = 0.0001;  // Stop when velocity drops below this
    static constexpr int kBallisticsFrameRate = 60;       // Timer frequency in Hz

    // Timer callback for ballistics animation
    void timerCallback() override;

    // Zoom limits
    static constexpr double minZoom = 0.1;
    static constexpr double maxZoom = 30.0;

    // Hit zone for beat markers (pixels)
    static constexpr int kBeatHitZone = 5;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ScrollingWaveform)
};
