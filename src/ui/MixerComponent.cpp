#include "MixerComponent.h"
#include "../audio/AudioEngine.h"
#include "../audio/MeterLevels.h"

//==============================================================================
MixerComponent::MixerComponent(MixerParameters* params, AudioEngine* engine)
    : mixParams(params),
      audioEngine(engine)
{
    jassert(audioEngine != nullptr);
    //--------------------------------------------------------------------------
    // Configure volume fader A (Deck A)
    volumeFaderA.onValueChanged = [this](float value)
    {
        if (this->mixParams != nullptr)
        {
            this->mixParams->setVolumeA(value);
        }
    };
    addAndMakeVisible(volumeFaderA);

    //--------------------------------------------------------------------------
    // Configure volume fader B (Deck B)
    volumeFaderB.onValueChanged = [this](float value)
    {
        if (this->mixParams != nullptr)
        {
            this->mixParams->setVolumeB(value);
        }
    };
    addAndMakeVisible(volumeFaderB);

    //--------------------------------------------------------------------------
    // Configure crossfader
    // Range: -1.0 to +1.0, center at 0.0
    // Linear curve: -1.0 = full A, 0.0 = both, +1.0 = full B
    crossfaderSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    crossfaderSlider.setRange(-1.0, 1.0, 0.01);
    crossfaderSlider.setValue(0.0, juce::dontSendNotification);
    crossfaderSlider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    crossfaderSlider.addListener(this);

    // Double-click resets to center
    crossfaderSlider.setDoubleClickReturnValue(true, 0.0);

    // Dark styling matching existing UI
    crossfaderSlider.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff1a1a1a));
    crossfaderSlider.setColour(juce::Slider::trackColourId, juce::Colour(0xff4a4a4a));
    crossfaderSlider.setColour(juce::Slider::thumbColourId, juce::Colour(0xff6a6a6a));
    addAndMakeVisible(crossfaderSlider);

    // What the crossfader does between its ends
    const char* names[] = { "Fade", "Shape", "Glide" };
    const char* tips[] = { "Only the levels change",
                           "Each deck takes on the other's tone and movement",
                           "Sustained tones slide towards the other deck's" };
    for (int i = 0; i < 3; ++i)
    {
        auto& button = morphButtons[i];
        button.setButtonText(names[i]);
        button.setTooltip(tips[i]);
        button.setClickingTogglesState(true);
        button.setRadioGroupId(1);
        button.setConnectedEdges((i > 0 ? juce::Button::ConnectedOnLeft : 0) | (i < 2 ? juce::Button::ConnectedOnRight : 0));
        button.setToggleState(i == 0, juce::dontSendNotification);
        button.setWantsKeyboardFocus(false);  // leave space bar and shortcuts with the decks
        button.setMouseClickGrabsKeyboardFocus(false);
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1a1a1a));
        button.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff4a6a8a));
        button.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        button.onClick = [this, i]
        {
            if (morphButtons[i].getToggleState() && mixParams != nullptr)
                mixParams->setMorphMode(static_cast<MorphMode>(i));
        };
        addAndMakeVisible(button);
    }

    //--------------------------------------------------------------------------
    // Phase 3: Add level meters (all three: deck A, master, deck B)
    addAndMakeVisible(deckAMeter);
    addAndMakeVisible(masterMeter);
    addAndMakeVisible(deckBMeter);

    // Start timer at ~30Hz for smooth meter updates
    startTimer(33);
}

//==============================================================================
void MixerComponent::paint(juce::Graphics& g)
{
    // Dark background matching overall UI theme
    g.fillAll(juce::Colour(0xff2a2a2a));

    // Draw center line indicator on crossfader at bottom
    auto area = getLocalBounds().reduced(5);
    constexpr int crossfaderHeight = 30;
    auto crossfaderArea = area.removeFromBottom(crossfaderHeight);

    g.setColour(juce::Colour(0xff5a5a5a));
    int centerX = crossfaderArea.getCentreX();
    g.drawVerticalLine(centerX, static_cast<float>(crossfaderArea.getY() + 2),
                       static_cast<float>(crossfaderArea.getBottom() - 2));
}

//==============================================================================
void MixerComponent::resized()
{
    auto area = getLocalBounds().reduced(5);

    // Layout: meters and volume faders fill from top down
    // Crossfader anchored at bottom
    //
    // +---------------------------------------+
    // | [A Meter] [Vol A] [Master] [Vol B] [B Meter] |  <- scales from top
    // |            (vertical space)                  |
    // +---------------------------------------+
    // |           [    Crossfader     ]              |  <- anchored at bottom
    // +---------------------------------------+

    // Layout constants
    constexpr int meterWidth = 30;
    constexpr int crossfaderHeight = 30;
    constexpr int gap = 5;

    // Crossfader anchored at bottom
    auto crossfaderArea = area.removeFromBottom(crossfaderHeight);
    crossfaderSlider.setBounds(crossfaderArea);

    area.removeFromBottom(gap);
    auto morphArea = area.removeFromBottom(20);
    const int morphWidth = morphArea.getWidth() / 3;
    for (auto& button : morphButtons)
        button.setBounds(morphArea.removeFromLeft(morphWidth));

    area.removeFromBottom(gap);

    // Remaining area is for meters and volume faders (scales from top)
    auto metersArea = area;

    // Calculate widths: 5 elements with equal spacing
    // [A Meter] [A Vol] [Master] [B Vol] [B Meter]
    int totalWidth = metersArea.getWidth();
    int volFaderWidth = (totalWidth - 3 * meterWidth - 4 * gap) / 2;

    // Deck A meter (left edge)
    deckAMeter.setBounds(metersArea.removeFromLeft(meterWidth));
    metersArea.removeFromLeft(gap);

    // Volume A
    volumeFaderA.setBounds(metersArea.removeFromLeft(volFaderWidth));
    metersArea.removeFromLeft(gap);

    // Master meter (center)
    masterMeter.setBounds(metersArea.removeFromLeft(meterWidth));
    metersArea.removeFromLeft(gap);

    // Volume B
    volumeFaderB.setBounds(metersArea.removeFromLeft(volFaderWidth));
    metersArea.removeFromLeft(gap);

    // Deck B meter (right edge)
    deckBMeter.setBounds(metersArea);  // Take remaining
}

//==============================================================================
void MixerComponent::sliderValueChanged(juce::Slider* slider)
{
    if (slider == &crossfaderSlider && mixParams != nullptr)
    {
        mixParams->setCrossfader(static_cast<float>(crossfaderSlider.getValue()));
    }
}

//==============================================================================
void MixerComponent::timerCallback()
{
    // Get all levels from AudioEngine
    auto& levels = audioEngine->getMeterLevels();

    // Deck A meter
    float deckAPeakL = levels.deckA[0].consumePeak();
    float deckARmsL = levels.deckA[0].getRms();
    float deckAPeakR = levels.deckA[1].consumePeak();
    float deckARmsR = levels.deckA[1].getRms();
    deckAMeter.setLevels(deckAPeakL, deckARmsL, deckAPeakR, deckARmsR);

    // Master meter
    float masterPeakL = levels.master[0].consumePeak();
    float masterRmsL = levels.master[0].getRms();
    float masterPeakR = levels.master[1].consumePeak();
    float masterRmsR = levels.master[1].getRms();
    masterMeter.setLevels(masterPeakL, masterRmsL, masterPeakR, masterRmsR);

    // Deck B meter
    float deckBPeakL = levels.deckB[0].consumePeak();
    float deckBRmsL = levels.deckB[0].getRms();
    float deckBPeakR = levels.deckB[1].consumePeak();
    float deckBRmsR = levels.deckB[1].getRms();
    deckBMeter.setLevels(deckBPeakL, deckBRmsL, deckBPeakR, deckBRmsR);

    // Check and consume clip flag for master
    bool clipped = levels.masterClipped.exchange(false, std::memory_order_relaxed);
    if (clipped)
    {
        masterMeter.setClipped(true);
    }
}

