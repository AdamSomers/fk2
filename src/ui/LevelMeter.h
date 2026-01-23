#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
 * LevelMeter - Stereo level meter with peak hold and clip indicator
 *
 * Displays two vertical bars (L/R channels) with:
 * - Solid gradient bars (green -> yellow -> red)
 * - Peak hold indicators (white lines) that hold for ~3 seconds
 * - Clip indicator flash when levels hit 1.0
 *
 * Call setLevels() from UI thread with consumed peak/RMS values from MeterLevels.
 * Timer-driven decay and peak hold logic for smooth animation.
 */
class LevelMeter : public juce::Component,
                   public juce::Timer
{
public:
    //==============================================================================
    LevelMeter();
    ~LevelMeter() override = default;

    //==============================================================================
    /**
     * Update meter levels (call from UI thread with consumed values)
     * @param peakL Left channel peak (0.0 to 1.0+)
     * @param rmsL Left channel RMS (0.0 to 1.0+)
     * @param peakR Right channel peak (0.0 to 1.0+)
     * @param rmsR Right channel RMS (0.0 to 1.0+)
     */
    void setLevels(float peakL, float rmsL, float peakR, float rmsR);

    /**
     * Set clip indicator state
     * @param clipped true to trigger clip flash
     */
    void setClipped(bool clipped);

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Timer interface
    void timerCallback() override;

private:
    //==============================================================================
    // Current display levels (for decay animation)
    float currentLevelL = 0.0f;
    float currentLevelR = 0.0f;

    // Peak hold values
    float peakHoldL = 0.0f;
    float peakHoldR = 0.0f;

    // Frames until peak drops (at 30Hz timer)
    int peakHoldCounterL = 0;
    int peakHoldCounterR = 0;

    // Clip indicator state
    bool clipped = false;
    int clipFlashCounter = 0;

    //==============================================================================
    // Decay and timing constants
    static constexpr float decayFactor = 0.92f;      // Level decay rate per frame
    static constexpr float peakDecayFactor = 0.97f;  // Slower peak decay after hold
    static constexpr int peakHoldFrames = 90;        // ~3 seconds at 30Hz
    static constexpr int clipFlashFrames = 15;       // ~0.5 second flash

    //==============================================================================
    // Helper to draw a single channel meter
    void drawChannel(juce::Graphics& g, juce::Rectangle<float> bounds,
                     float level, float peakHold);

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LevelMeter)
};
