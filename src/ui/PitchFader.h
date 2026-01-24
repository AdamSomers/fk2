#pragma once

#include <JuceHeader.h>
#include <functional>

//==============================================================================
/**
 * PitchFader - Vertical pitch slider with BPM display
 *
 * Provides +/- 50% pitch range with double-click reset and BPM display.
 * Hold Shift for fine pitch control (0.01% steps).
 */
class PitchFader : public juce::Component,
                   public juce::Slider::Listener
{
public:
    //==============================================================================
    PitchFader();
    ~PitchFader() override = default;

    //==============================================================================
    // Callback when ratio changes (1.0 = normal, 0.5 = half speed, 1.5 = 1.5x)
    std::function<void(double)> onRatioChanged;

    //==============================================================================
    // Set base BPM for display calculation
    void setBaseBPM(double bpm);

    // Get current playback ratio (1.0 + percentage/100)
    double getCurrentRatio() const;

    // Set pitch slider percentage programmatically (-50 to +50)
    // notify=true triggers onRatioChanged callback, notify=false updates silently
    void setPercentage(double percentage, bool notify = true);

    //==============================================================================
    // Component interface
    void resized() override;

    // Slider::Listener interface
    void sliderValueChanged(juce::Slider* slider) override;

    // Modifier key handling for fine control
    void modifierKeysChanged(const juce::ModifierKeys& modifiers) override;

private:
    //==============================================================================
    void updateBPMDisplay();

    //==============================================================================
    juce::Slider pitchSlider;
    juce::Label bpmLabel;

    double baseBPM = 120.0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchFader)
};
