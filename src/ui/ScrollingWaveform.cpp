#include "ScrollingWaveform.h"

//==============================================================================
ScrollingWaveform::ScrollingWaveform(juce::AudioThumbnail& thumbnailRef)
    : thumbnail(thumbnailRef)
{
}

//==============================================================================
void ScrollingWaveform::setPosition(double seconds)
{
    currentPosition = seconds;
    repaint();
}

void ScrollingWaveform::setTrackLength(double seconds)
{
    trackLength = seconds;
    repaint();
}

void ScrollingWaveform::setZoomLevel(double seconds)
{
    zoomLevel = juce::jlimit(minZoom, maxZoom, seconds);
    repaint();
}

void ScrollingWaveform::setWaveformColour(juce::Colour c)
{
    waveformColour = c;
    repaint();
}

double ScrollingWaveform::getVisibleStart() const
{
    double halfVisible = zoomLevel / 2.0;
    double start = currentPosition - halfVisible;

    // Clamp to valid range
    if (start < 0.0)
        start = 0.0;
    if (trackLength > 0.0 && start > trackLength - zoomLevel)
        start = juce::jmax(0.0, trackLength - zoomLevel);

    return start;
}

double ScrollingWaveform::getVisibleEnd() const
{
    double end = getVisibleStart() + zoomLevel;

    // Clamp to track length
    if (trackLength > 0.0 && end > trackLength)
        end = trackLength;

    return end;
}

//==============================================================================
void ScrollingWaveform::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Dark background
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Draw waveform if thumbnail has data
    if (thumbnail.getTotalLength() > 0.0 && trackLength > 0.0)
    {
        // Calculate visible range (centered on current position)
        double visibleStart = getVisibleStart();
        double visibleEnd = getVisibleEnd();

        // Draw waveform
        g.setColour(waveformColour);
        thumbnail.drawChannel(g, bounds,
                              visibleStart, visibleEnd,
                              0, 1.0f);

        // Draw fixed center playhead (white vertical line)
        // Calculate playhead X position based on where currentPosition falls in visible range
        double playheadRatio = 0.5;  // Default to center
        if (visibleEnd > visibleStart)
        {
            playheadRatio = (currentPosition - visibleStart) / (visibleEnd - visibleStart);
            playheadRatio = juce::jlimit(0.0, 1.0, playheadRatio);
        }
        int playheadX = static_cast<int>(playheadRatio * bounds.getWidth());

        g.setColour(juce::Colours::white);
        g.drawVerticalLine(playheadX,
                           static_cast<float>(bounds.getY()),
                           static_cast<float>(bounds.getBottom()));
    }
    else
    {
        // No waveform loaded - show placeholder text
        g.setColour(juce::Colour(0xff4a4a4a));
        g.setFont(juce::FontOptions(12.0f));
        g.drawText("No track loaded", bounds, juce::Justification::centred);
    }
}

void ScrollingWaveform::mouseWheelMove(const juce::MouseEvent& /*event*/,
                                        const juce::MouseWheelDetails& wheel)
{
    // Adjust zoom level: deltaY > 0 = zoom in (decrease visible seconds)
    //                    deltaY < 0 = zoom out (increase visible seconds)
    double zoomFactor = 1.0 - (wheel.deltaY * 0.3);  // Smooth zoom
    double newZoom = zoomLevel * zoomFactor;

    setZoomLevel(newZoom);
}
