#include "LevelMeter.h"

//==============================================================================
LevelMeter::LevelMeter()
{
    // Start timer for decay animation and peak hold logic (~30Hz)
    startTimer(33);
}

//==============================================================================
void LevelMeter::setLevels(float peakL, float /*rmsL*/, float peakR, float /*rmsR*/)
{
    // Left channel: instant attack
    if (peakL > currentLevelL)
        currentLevelL = peakL;

    // Update peak hold if new peak is higher
    if (peakL > peakHoldL)
    {
        peakHoldL = peakL;
        peakHoldCounterL = peakHoldFrames;
    }

    // Right channel: instant attack
    if (peakR > currentLevelR)
        currentLevelR = peakR;

    // Update peak hold if new peak is higher
    if (peakR > peakHoldR)
    {
        peakHoldR = peakR;
        peakHoldCounterR = peakHoldFrames;
    }

    repaint();
}

//==============================================================================
void LevelMeter::setClipped(bool newClipped)
{
    if (newClipped)
    {
        clipped = true;
        clipFlashCounter = clipFlashFrames;
    }
}

//==============================================================================
void LevelMeter::timerCallback()
{
    // Apply decay to current levels
    currentLevelL *= decayFactor;
    currentLevelR *= decayFactor;

    // Left channel peak hold logic
    if (peakHoldCounterL > 0)
    {
        peakHoldCounterL--;
    }
    else
    {
        peakHoldL *= peakDecayFactor;
    }

    // Right channel peak hold logic
    if (peakHoldCounterR > 0)
    {
        peakHoldCounterR--;
    }
    else
    {
        peakHoldR *= peakDecayFactor;
    }

    // Clip flash countdown
    if (clipFlashCounter > 0)
    {
        clipFlashCounter--;
        if (clipFlashCounter == 0)
            clipped = false;
    }

    repaint();
}

//==============================================================================
void LevelMeter::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark background
    g.setColour(juce::Colour(0xff1a1a1a));
    g.fillRect(bounds);

    // Calculate channel widths with gap
    float gap = 2.0f;
    float channelWidth = (bounds.getWidth() - gap) / 2.0f;

    // Clip indicator area at top
    float clipHeight = 8.0f;
    auto clipArea = bounds.removeFromTop(clipHeight);

    // Draw clip indicator (flashes red when clipped)
    if (clipped && clipFlashCounter > 0)
    {
        g.setColour(juce::Colours::red);
        g.fillRect(clipArea);
    }
    else
    {
        g.setColour(juce::Colour(0xff333333));
        g.fillRect(clipArea);
    }

    // Small gap below clip indicator
    bounds.removeFromTop(2.0f);

    // Draw left channel meter
    auto leftBounds = juce::Rectangle<float>(
        bounds.getX(),
        bounds.getY(),
        channelWidth,
        bounds.getHeight()
    );
    drawChannel(g, leftBounds, currentLevelL, peakHoldL);

    // Draw right channel meter
    auto rightBounds = juce::Rectangle<float>(
        bounds.getX() + channelWidth + gap,
        bounds.getY(),
        channelWidth,
        bounds.getHeight()
    );
    drawChannel(g, rightBounds, currentLevelR, peakHoldR);
}

//==============================================================================
void LevelMeter::drawChannel(juce::Graphics& g,
                             juce::Rectangle<float> bounds,
                             float level,
                             float peakHold)
{
    // Convert level to dB (-60dB to 0dB range)
    float levelDb = juce::Decibels::gainToDecibels(level, -60.0f);
    float peakDb = juce::Decibels::gainToDecibels(peakHold, -60.0f);

    // Normalize to 0-1 range for drawing
    float levelNorm = juce::jmap(levelDb, -60.0f, 0.0f, 0.0f, 1.0f);
    float peakNorm = juce::jmap(peakDb, -60.0f, 0.0f, 0.0f, 1.0f);

    // Clamp to valid range
    levelNorm = juce::jlimit(0.0f, 1.0f, levelNorm);
    peakNorm = juce::jlimit(0.0f, 1.0f, peakNorm);

    // Draw meter bar background
    g.setColour(juce::Colour(0xff0a0a0a));
    g.fillRect(bounds);

    // Calculate bar height
    float barHeight = bounds.getHeight() * levelNorm;

    // Draw gradient bar from bottom
    if (barHeight > 0.0f)
    {
        juce::Rectangle<float> barRect(
            bounds.getX(),
            bounds.getBottom() - barHeight,
            bounds.getWidth(),
            barHeight
        );

        // Create gradient: green at bottom -> yellow at -12dB -> red at top
        // -12dB normalized = (60-12)/60 = 0.8 position from bottom
        juce::ColourGradient gradient(
            juce::Colours::green,
            bounds.getX(), bounds.getBottom(),
            juce::Colours::red,
            bounds.getX(), bounds.getY(),
            false
        );
        gradient.addColour(0.8, juce::Colours::yellow);  // -12dB zone
        gradient.addColour(0.95, juce::Colour(0xffff6600));  // -3dB zone (orange-red)

        g.setGradientFill(gradient);
        g.fillRect(barRect);
    }

    // Draw peak hold indicator (white horizontal line)
    if (peakNorm > 0.01f)
    {
        float peakY = bounds.getBottom() - (bounds.getHeight() * peakNorm);
        g.setColour(juce::Colours::white);
        g.drawHorizontalLine(static_cast<int>(peakY), bounds.getX(), bounds.getRight());
    }
}

//==============================================================================
void LevelMeter::resized()
{
    // No child components to layout
}
