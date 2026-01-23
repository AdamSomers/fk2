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

    //--------------------------------------------------------------------------
    // Configure mute button A
    muteButtonA.setClickingTogglesState(true);
    muteButtonA.onClick = [this]()
    {
        bool isMuted = muteButtonA.getToggleState();
        if (this->mixParams != nullptr)
        {
            this->mixParams->setMuteA(isMuted);
        }
        updateMuteButtonState(muteButtonA, isMuted);
    };
    updateMuteButtonState(muteButtonA, false);
    addAndMakeVisible(muteButtonA);

    //--------------------------------------------------------------------------
    // Configure mute button B
    muteButtonB.setClickingTogglesState(true);
    muteButtonB.onClick = [this]()
    {
        bool isMuted = muteButtonB.getToggleState();
        if (this->mixParams != nullptr)
        {
            this->mixParams->setMuteB(isMuted);
        }
        updateMuteButtonState(muteButtonB, isMuted);
    };
    updateMuteButtonState(muteButtonB, false);
    addAndMakeVisible(muteButtonB);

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

    // Calculate layout to find crossfader area for center line
    auto area = getLocalBounds().reduced(5);

    // Skip meter row at top
    area.removeFromTop(100);  // Meter row height
    area.removeFromTop(5);    // Gap

    // Skip mute buttons row
    area.removeFromTop(30);
    area.removeFromTop(5);  // Gap

    // Get crossfader area
    auto crossfaderArea = area.removeFromTop(30);

    // Center line visual indicator
    g.setColour(juce::Colour(0xff5a5a5a));
    int centerX = crossfaderArea.getCentreX();
    g.drawVerticalLine(centerX, static_cast<float>(crossfaderArea.getY() + 2),
                       static_cast<float>(crossfaderArea.getBottom() - 2));
}

//==============================================================================
void MixerComponent::resized()
{
    auto area = getLocalBounds().reduced(5);

    // New layout: horizontal meter row at top
    // [A Meter] [A Vol] [Master Meter] [B Vol] [B Meter]
    // Then mute buttons row
    // Then crossfader

    // Layout constants
    constexpr int meterRowHeight = 100;
    constexpr int meterWidth = 30;
    constexpr int muteRowHeight = 30;
    constexpr int crossfaderHeight = 30;
    constexpr int gap = 5;

    // Top row: meters and volume faders horizontally
    auto meterRow = area.removeFromTop(meterRowHeight);

    // Calculate widths: 5 elements with equal spacing
    // [A Meter] [A Vol] [Master] [B Vol] [B Meter]
    int totalWidth = meterRow.getWidth();
    int volFaderWidth = (totalWidth - 3 * meterWidth - 4 * gap) / 2;

    // Deck A meter (left edge)
    deckAMeter.setBounds(meterRow.removeFromLeft(meterWidth));
    meterRow.removeFromLeft(gap);

    // Volume A
    volumeFaderA.setBounds(meterRow.removeFromLeft(volFaderWidth));
    meterRow.removeFromLeft(gap);

    // Master meter (center)
    masterMeter.setBounds(meterRow.removeFromLeft(meterWidth));
    meterRow.removeFromLeft(gap);

    // Volume B
    volumeFaderB.setBounds(meterRow.removeFromLeft(volFaderWidth));
    meterRow.removeFromLeft(gap);

    // Deck B meter (right edge)
    deckBMeter.setBounds(meterRow);  // Take remaining

    area.removeFromTop(gap);

    // Mute buttons row
    auto muteButtonArea = area.removeFromTop(muteRowHeight);
    int halfWidth = muteButtonArea.getWidth() / 2;

    auto muteAArea = muteButtonArea.removeFromLeft(halfWidth).reduced(10, 0);
    auto muteBArea = muteButtonArea.reduced(10, 0);
    muteButtonA.setBounds(muteAArea);
    muteButtonB.setBounds(muteBArea);

    area.removeFromTop(gap);

    // Crossfader at bottom of remaining area
    auto crossfaderArea = area.removeFromTop(crossfaderHeight);
    crossfaderSlider.setBounds(crossfaderArea);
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

//==============================================================================
void MixerComponent::updateMuteButtonState(juce::TextButton& button, bool isMuted)
{
    if (isMuted)
    {
        // Muted state: red tint
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff8a4a4a));
        button.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    }
    else
    {
        // Normal state: dark gray
        button.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff3a3a3a));
        button.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    }
}
