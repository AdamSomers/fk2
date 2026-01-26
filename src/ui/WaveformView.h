#pragma once

#include <JuceHeader.h>
#include "OverviewWaveform.h"
#include "ScrollingWaveform.h"
#include "../audio/BeatGrid.h"
#include <functional>

//==============================================================================
/**
 * WaveformView - Container for dual waveform views
 *
 * Owns the AudioThumbnail and coordinates both OverviewWaveform and
 * ScrollingWaveform components. Handles file loading and position updates.
 *
 * Layout: Overview on top (fixed 60px), scrolling below (remaining space)
 */
class WaveformView : public juce::Component,
                     public juce::ChangeListener,
                     public juce::Timer
{
public:
    //==============================================================================
    explicit WaveformView(juce::AudioFormatManager& fm);
    ~WaveformView() override;

    //==============================================================================
    // Set audio source for thumbnail
    void setSource(double sampleRate, juce::int64 lengthInSamples);

    // Set from file (preferred method)
    void setFile(const juce::File& file);

    // Clear waveform display
    void clear();

    //==============================================================================
    // Update playhead position
    void setPosition(double seconds);

    // Set track length
    void setTrackLength(double seconds);

    // Set deck color for both views
    void setWaveformColour(juce::Colour c);

    // Phase 4: Set beat grid for scrolling waveform rendering
    void setBeatGrid(fk2::BeatGrid* grid);

    // Phase 4: Set callback when beat grid is modified (for auto-save)
    void setOnGridChanged(std::function<void()> callback);

    // Phase 4: Set callback when BPM is adjusted via Shift+Cmd drag
    void setOnBpmAdjust(std::function<void(double)> callback);

    // Phase 6: Set cue point for display (future: render cue marker on waveforms)
    void setCuePoint(double position);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // ChangeListener interface (thumbnail ready callback)
    void changeListenerCallback(juce::ChangeBroadcaster* source) override;

    //==============================================================================
    // Timer interface (update overview region box)
    void timerCallback() override;

    //==============================================================================
    // Seek callback - forwarded from sub-views
    std::function<void(double)> onSeek;

private:
    //==============================================================================
    juce::AudioFormatManager& formatManager;
    juce::AudioThumbnailCache thumbnailCache { 5 };
    juce::AudioThumbnail thumbnail { 512, formatManager, thumbnailCache };

    OverviewWaveform overviewWaveform { thumbnail };
    ScrollingWaveform scrollingWaveform { thumbnail };

    double currentPosition = 0.0;
    double trackLength = 0.0;
    double cuePoint = -1.0;  // Phase 6: stored for future cue marker rendering

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformView)
};
