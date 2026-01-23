#include "OverviewWaveform.h"

//==============================================================================
OverviewWaveform::OverviewWaveform(juce::AudioThumbnail& thumbnailRef)
    : thumbnail(thumbnailRef)
{
}

//==============================================================================
void OverviewWaveform::setPosition(double seconds)
{
    currentPosition = seconds;
    repaint();
}

void OverviewWaveform::setTrackLength(double seconds)
{
    trackLength = seconds;
    repaint();
}

void OverviewWaveform::setVisibleRange(double start, double end)
{
    visibleStart = start;
    visibleEnd = end;
    repaint();
}

void OverviewWaveform::setWaveformColour(juce::Colour c)
{
    waveformColour = c;
    repaint();
}

//==============================================================================
void OverviewWaveform::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Dark background
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Draw waveform if thumbnail has data
    if (thumbnail.getTotalLength() > 0.0 && trackLength > 0.0)
    {
        // Draw full waveform
        g.setColour(waveformColour);
        thumbnail.drawChannel(g, bounds, 0.0, trackLength, 0, 1.0f);

        // Draw region box (semi-transparent rectangle showing scrolling view's visible area)
        if (visibleEnd > visibleStart)
        {
            float regionX = static_cast<float>((visibleStart / trackLength) * bounds.getWidth());
            float regionWidth = static_cast<float>(((visibleEnd - visibleStart) / trackLength) * bounds.getWidth());

            // Clamp to valid bounds
            regionX = juce::jmax(0.0f, regionX);
            regionWidth = juce::jmin(regionWidth, static_cast<float>(bounds.getWidth()) - regionX);

            g.setColour(juce::Colours::white.withAlpha(0.15f));
            g.fillRect(regionX, 0.0f, regionWidth, static_cast<float>(bounds.getHeight()));

            // Region border
            g.setColour(juce::Colours::white.withAlpha(0.4f));
            g.drawRect(regionX, 0.0f, regionWidth, static_cast<float>(bounds.getHeight()), 1.0f);
        }

        // Draw playhead as vertical white line
        float playheadX = static_cast<float>((currentPosition / trackLength) * bounds.getWidth());
        g.setColour(juce::Colours::white);
        g.drawVerticalLine(static_cast<int>(playheadX),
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

//==============================================================================
void OverviewWaveform::mouseDown(const juce::MouseEvent& e)
{
    if (trackLength > 0.0 && onSeek)
    {
        // Calculate position from x coordinate
        double seekPosition = (static_cast<double>(e.x) / static_cast<double>(getWidth())) * trackLength;

        // Clamp to valid range
        seekPosition = juce::jlimit(0.0, trackLength, seekPosition);

        onSeek(seekPosition);
    }
}
