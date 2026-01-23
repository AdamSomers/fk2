#include "TimeDisplay.h"

//==============================================================================
TimeDisplay::TimeDisplay()
{
    // Use monospace-style font for stable width during playback
    timeFont = juce::Font(juce::FontOptions(14.0f));
}

//==============================================================================
juce::String TimeDisplay::formatTime(double seconds)
{
    // Handle negative values
    bool negative = seconds < 0.0;
    double absSeconds = std::abs(seconds);

    // Calculate components
    int totalMs = static_cast<int>(absSeconds * 1000.0);
    int mins = totalMs / 60000;
    int secs = (totalMs % 60000) / 1000;
    int ms = totalMs % 1000;

    // Format as MM:SS.mmm with optional negative sign
    juce::String prefix = negative ? "-" : "";
    return juce::String::formatted("%s%02d:%02d.%03d", prefix.toRawUTF8(), mins, secs, ms);
}

//==============================================================================
void TimeDisplay::setTime(double currentSeconds, double totalSeconds, double playbackRate)
{
    // Elapsed: actual file position (rate-independent)
    elapsedSeconds = currentSeconds;

    // Remaining: time until end, adjusted for playback rate
    // At 2x speed, remaining time counts down twice as fast visually
    double rawRemaining = totalSeconds - currentSeconds;
    remainingSeconds = (playbackRate > 0.0) ? (rawRemaining / playbackRate) : rawRemaining;

    repaint();
}

//==============================================================================
void TimeDisplay::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark background
    g.setColour(juce::Colour(0xff1a1a1a));
    g.fillRect(bounds);

    // Horizontal layout: ELAPSED label | time | gap | REMAIN label | time
    float halfWidth = bounds.getWidth() / 2.0f;
    float labelWidth = 55.0f;
    float padding = 5.0f;

    // Elapsed time (left half)
    auto elapsedArea = bounds.removeFromLeft(halfWidth);

    g.setColour(juce::Colour(0xff888888));
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("ELAPSED", elapsedArea.removeFromLeft(labelWidth).reduced(padding, 0.0f),
               juce::Justification::centredRight);

    g.setColour(juce::Colours::lightgrey);
    g.setFont(timeFont);
    g.drawText(formatTime(elapsedSeconds), elapsedArea.reduced(padding, 0.0f),
               juce::Justification::centredLeft);

    // Remaining time (right half)
    auto remainingArea = bounds;

    g.setColour(juce::Colour(0xff888888));
    g.setFont(juce::FontOptions(10.0f));
    g.drawText("REMAIN", remainingArea.removeFromLeft(labelWidth).reduced(padding, 0.0f),
               juce::Justification::centredRight);

    g.setColour(juce::Colours::lightgrey);
    g.setFont(timeFont);
    // Show remaining with negative prefix to indicate countdown
    g.drawText(formatTime(-remainingSeconds), remainingArea.reduced(padding, 0.0f),
               juce::Justification::centredLeft);
}

//==============================================================================
void TimeDisplay::resized()
{
    // No child components to layout
}
