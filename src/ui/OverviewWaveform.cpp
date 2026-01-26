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

void OverviewWaveform::setCuePoint(double seconds)
{
    cuePoint = seconds;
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

        // Draw cue marker (after waveform, before region box and playhead)
        if (cuePoint >= 0.0 && trackLength > 0.0) {
            double xRatio = cuePoint / trackLength;
            int x = static_cast<int>(xRatio * bounds.getWidth());

            // Red vertical line (2px wide)
            g.setColour(juce::Colours::red);
            g.fillRect(x - 1, bounds.getY(), 2, bounds.getHeight());

            // Small "CUE" label at top
            g.setFont(juce::FontOptions(8.0f, juce::Font::bold));
            g.setColour(juce::Colours::red);
            g.drawText("CUE", x - 10, bounds.getY() + 1, 20, 10, juce::Justification::centred);
        }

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

        // Draw hover line and time tooltip if hovering
        if (hoverTime >= 0.0)
        {
            // Calculate hover X position
            float hoverX = static_cast<float>((hoverTime / trackLength) * bounds.getWidth());

            // Draw hover line (semi-transparent)
            g.setColour(juce::Colours::white.withAlpha(0.5f));
            g.drawVerticalLine(static_cast<int>(hoverX),
                               static_cast<float>(bounds.getY()),
                               static_cast<float>(bounds.getBottom()));

            // Draw time tooltip
            juce::String timeStr = formatTime(hoverTime);
            int tooltipWidth = 70;
            int tooltipHeight = 18;

            // Position tooltip above hover line, clamped to bounds
            int tooltipX = static_cast<int>(hoverX) - tooltipWidth / 2;
            tooltipX = juce::jlimit(0, bounds.getWidth() - tooltipWidth, tooltipX);

            juce::Rectangle<int> tooltipRect(tooltipX, 5, tooltipWidth, tooltipHeight);

            // Tooltip background
            g.setColour(juce::Colour(0xdd000000));
            g.fillRoundedRectangle(tooltipRect.toFloat(), 3.0f);

            // Tooltip text
            g.setColour(juce::Colours::white);
            g.setFont(juce::FontOptions(11.0f));
            g.drawText(timeStr, tooltipRect, juce::Justification::centred);
        }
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

void OverviewWaveform::mouseMove(const juce::MouseEvent& e)
{
    if (trackLength > 0.0)
    {
        // Calculate time at cursor position
        double ratio = static_cast<double>(e.x) / static_cast<double>(getWidth());
        hoverTime = ratio * trackLength;

        // Clamp to valid range
        hoverTime = juce::jlimit(0.0, trackLength, hoverTime);

        repaint();
    }
}

void OverviewWaveform::mouseExit(const juce::MouseEvent& /*e*/)
{
    hoverTime = -1.0;
    repaint();
}

//==============================================================================
juce::String OverviewWaveform::formatTime(double seconds) const
{
    int totalMs = static_cast<int>(seconds * 1000.0);
    int mins = totalMs / 60000;
    int secs = (totalMs % 60000) / 1000;
    int ms = (totalMs % 1000) / 10;  // Show centiseconds

    return juce::String::formatted("%02d:%02d.%02d", mins, secs, ms);
}
