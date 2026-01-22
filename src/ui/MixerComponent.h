#pragma once

#include <JuceHeader.h>
#include <functional>
#include "VolumeFader.h"
#include "../audio/MixerParameters.h"

//==============================================================================
/**
 * MixerComponent - Center mixer section with crossfader and volume faders
 *
 * Contains two vertical volume faders (one per deck), mute buttons, and
 * a horizontal crossfader. All controls wire directly to MixerParameters
 * for lock-free audio thread communication.
 *
 * Layout:
 *   +----------------+
 *   |   VOL A  VOL B |
 *   |    |  |  |  |  |
 *   |    |  |  |  |  |
 *   |   [A]    [B]   |  <- mute buttons
 *   | [===+===]      |  <- crossfader
 *   +----------------+
 */
class MixerComponent : public juce::Component,
                       public juce::Slider::Listener
{
public:
    //==============================================================================
    explicit MixerComponent(MixerParameters* mixParams);
    ~MixerComponent() override = default;

    //==============================================================================
    // Component interface
    void paint(juce::Graphics& g) override;
    void resized() override;

    //==============================================================================
    // Slider::Listener interface (for crossfader)
    void sliderValueChanged(juce::Slider* slider) override;

private:
    //==============================================================================
    void updateMuteButtonState(juce::TextButton& button, bool isMuted);

    //==============================================================================
    MixerParameters* mixParams;  // Not owned

    VolumeFader volumeFaderA;
    VolumeFader volumeFaderB;
    juce::Slider crossfaderSlider;
    juce::TextButton muteButtonA { "A" };
    juce::TextButton muteButtonB { "B" };

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerComponent)
};
