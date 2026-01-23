#pragma once

#include <JuceHeader.h>
#include <functional>
#include "VolumeFader.h"
#include "LevelMeter.h"
#include "../audio/MixerParameters.h"

// Forward declaration
class AudioEngine;

//==============================================================================
/**
 * MixerComponent - Center mixer section with crossfader, volume faders, and master meter
 *
 * Contains two vertical volume faders (one per deck), mute buttons, a
 * horizontal crossfader, and master level meter. All controls wire directly
 * to MixerParameters for lock-free audio thread communication.
 *
 * Layout:
 *   +----------------+
 *   |   VOL A  VOL B |
 *   |    |  |  |  |  |
 *   |    |  |  |  |  |
 *   |   [A]    [B]   |  <- mute buttons
 *   | [===+===]      |  <- crossfader
 *   |    MASTER      |
 *   | [level meter]  |  <- Phase 3 addition
 *   +----------------+
 */
class MixerComponent : public juce::Component,
                       public juce::Slider::Listener,
                       public juce::Timer
{
public:
    //==============================================================================
    MixerComponent(MixerParameters* mixParams, AudioEngine* engine);
    ~MixerComponent() override = default;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Slider::Listener interface (for crossfader)
    void sliderValueChanged(juce::Slider* slider) override;

    //==============================================================================
    // Timer interface (for meter updates)
    void timerCallback() override;

private:
    //==============================================================================
    void updateMuteButtonState(juce::TextButton& button, bool isMuted);

    //==============================================================================
    MixerParameters* mixParams;  // Not owned
    AudioEngine* audioEngine;    // Not owned - for accessing meter levels

    VolumeFader volumeFaderA;
    VolumeFader volumeFaderB;
    juce::Slider crossfaderSlider;
    juce::TextButton muteButtonA { "A" };
    juce::TextButton muteButtonB { "B" };

    // Phase 3: Master level meter
    LevelMeter masterMeter;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerComponent)
};
