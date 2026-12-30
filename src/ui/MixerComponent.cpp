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
    const auto& morph = audioEngine->getMorph();
    juce::String group;
    for (int i = 0; i < morph.getNumEffects(); ++i)
    {
        const auto& info = morph.getInfo(i);
        if (group != info.group)
        {
            group = info.group;
            morphMenu.addSectionHeading(group);
        }
        morphMenu.addItem(info.name, i + 1);
    }
    morphMenu.setWantsKeyboardFocus(false);  // leave space bar and shortcuts with the decks
    morphMenu.setMouseClickGrabsKeyboardFocus(false);
    morphMenu.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1a1a1a));
    morphMenu.setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff4a4a4a));
    morphMenu.setColour(juce::ComboBox::textColourId, juce::Colours::lightgrey);
    morphMenu.onChange = [this]
    {
        mixParams->setMorphEffect(morphMenu.getSelectedId() - 1);
        showMorphEffect();
    };
    addAndMakeVisible(morphMenu);

    for (int k = 0; k < 2; ++k)
    {
        auto& knob = morphKnobs[k];
        knob.setSliderStyle(juce::Slider::LinearBar);
        knob.setRange(0.0, 1.0, 0.01);
        knob.setTextBoxIsEditable(false);
        knob.setWantsKeyboardFocus(false);
        knob.setMouseClickGrabsKeyboardFocus(false);
        knob.setColour(juce::Slider::backgroundColourId, juce::Colour(0xff1a1a1a));
        knob.setColour(juce::Slider::trackColourId, juce::Colour(0xff4a6a8a));
        knob.setColour(juce::Slider::textBoxTextColourId, juce::Colours::lightgrey);
        knob.setColour(juce::Slider::textBoxOutlineColourId, juce::Colour(0xff4a4a4a));
        knob.textFromValueFunction = [this, k](double value)
        {
            const auto& info = audioEngine->getMorph().getInfo(mixParams->getMorphEffect());
            return juce::String(info.knobs[k].name) + " " + juce::String(juce::roundToInt(value * 100.0));
        };
        knob.onValueChange = [this, k]
        {
            mixParams->setMorphKnob(mixParams->getMorphEffect(), k, static_cast<float>(morphKnobs[k].getValue()));
        };
        addAndMakeVisible(knob);
    }
    morphMenu.setSelectedId(mixParams->getMorphEffect() + 1, juce::dontSendNotification);
    showMorphEffect();

    //--------------------------------------------------------------------------
    // Phase 3: Add level meters (all three: deck A, master, deck B)
    addAndMakeVisible(deckAMeter);
    addAndMakeVisible(masterMeter);
    addAndMakeVisible(deckBMeter);

    // Start timer at ~30Hz for smooth meter updates
    startTimer(33);
}

//==============================================================================
void MixerComponent::showMorphEffect()
{
    const int effect = mixParams->getMorphEffect();
    const auto& info = audioEngine->getMorph().getInfo(effect);
    morphMenu.setTooltip(info.description);
    for (int k = 0; k < 2; ++k)
    {
        auto& knob = morphKnobs[k];
        knob.setVisible(info.knobs[k].name[0] != 0);
        knob.setDoubleClickReturnValue(true, info.knobs[k].start);
        knob.setValue(mixParams->getMorphKnob(effect, k), juce::dontSendNotification);
        knob.updateText();
    }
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
    auto knobArea = area.removeFromBottom(20);
    morphKnobs[0].setBounds(knobArea.removeFromLeft((knobArea.getWidth() - gap) / 2));
    morphKnobs[1].setBounds(knobArea.withTrimmedLeft(gap));
    area.removeFromBottom(gap);
    morphMenu.setBounds(area.removeFromBottom(22));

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

