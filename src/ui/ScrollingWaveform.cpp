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

void ScrollingWaveform::setBeatGrid(fk2::BeatGrid* grid)
{
    beatGrid = grid;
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
void ScrollingWaveform::drawBeatGrid(juce::Graphics& g)
{
    if (beatGrid == nullptr || beatGrid->getBpm() <= 0.0)
        return;

    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();
    double visibleDuration = visibleEnd - visibleStart;

    if (visibleDuration <= 0.0)
        return;

    // Get all beat times in visible range
    auto beatTimes = beatGrid->getBeatsInRange(visibleStart, visibleEnd);

    for (double beatTime : beatTimes)
    {
        // Calculate x position
        double xRatio = (beatTime - visibleStart) / visibleDuration;
        int x = static_cast<int>(xRatio * bounds.getWidth());

        // Get beat index and check if downbeat
        int beatIndex = beatGrid->getBeatIndexAtTime(beatTime);
        bool isDownbeat = beatGrid->isDownbeat(beatIndex);

        // Draw vertical line: downbeat thicker/brighter, regular beat thinner/subtle
        if (isDownbeat)
        {
            // Downbeat: 3px thick, bright white with high alpha
            g.setColour(juce::Colours::white.withAlpha(0.9f));
            g.fillRect(x - 1, bounds.getY(), 3, bounds.getHeight());
        }
        else
        {
            // Regular beat: 1px thick, subtle white with lower alpha
            g.setColour(juce::Colours::white.withAlpha(0.5f));
            g.drawVerticalLine(x,
                               static_cast<float>(bounds.getY()),
                               static_cast<float>(bounds.getBottom()));
        }
    }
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

        // Draw beat grid AFTER waveform but BEFORE playhead
        drawBeatGrid(g);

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
