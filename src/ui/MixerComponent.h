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
 * MixerComponent - Center mixer section with crossfader, volume faders, and level meters
 *
 * Contains two vertical volume faders (one per deck), a horizontal crossfader,
 * and level meters for both decks and master.
 * All controls wire directly to MixerParameters for lock-free audio thread communication.
 *
 * Layout:
 *   +---------------------------------------+
 *   | [A Meter] [Vol A] [Master] [Vol B] [B Meter] |  <- scales from top
 *   |            (vertical space)                  |
 *   |        [ morph effect     v ]                |
 *   |        [ knob 1 ][ knob 2 ]                  |
 *   |           [    Crossfader     ]              |  <- anchored at bottom
 *   +---------------------------------------+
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
    MixerParameters* mixParams;  // Not owned
    AudioEngine* audioEngine;    // Not owned - for accessing meter levels

    VolumeFader volumeFaderA;
    VolumeFader volumeFaderB;
    juce::Slider crossfaderSlider;
    juce::ComboBox morphMenu;    // item ids are effect indices + 1
    juce::Slider morphKnobs[2];
    void showMorphEffect();
    juce::TooltipWindow tooltips { this };

    // Phase 3: Level meters (deck A, master, deck B in horizontal layout)
    LevelMeter deckAMeter;
    LevelMeter masterMeter;
    LevelMeter deckBMeter;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixerComponent)
};
