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
    // Phase 3: Add master level meter
    addAndMakeVisible(masterMeter);

    // Start timer at ~30Hz for smooth meter updates
    startTimer(33);
}

//==============================================================================
void MixerComponent::paint(juce::Graphics& g)
{
    // Dark background matching overall UI theme
    g.fillAll(juce::Colour(0xff2a2a2a));

    // Calculate layout to find crossfader area
    auto area = getLocalBounds().reduced(5);

    // Skip master meter area at bottom
    area.removeFromBottom(60);
    area.removeFromBottom(5);  // Gap

    // Get crossfader area (bottom 30px of remaining)
    auto crossfaderArea = area.removeFromBottom(30);

    // Center line visual indicator
    g.setColour(juce::Colour(0xff5a5a5a));
    int centerX = crossfaderArea.getCentreX();
    g.drawVerticalLine(centerX, static_cast<float>(crossfaderArea.getY() + 2),
                       static_cast<float>(crossfaderArea.getBottom() - 2));

    // Draw "MASTER" label above meter
    auto fullArea = getLocalBounds().reduced(5);
    auto masterLabelArea = fullArea.removeFromBottom(60);
    g.setColour(juce::Colour(0xff6a6a6a));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("MASTER", masterLabelArea.removeFromTop(14), juce::Justification::centred);
}

//==============================================================================
void MixerComponent::resized()
{
    auto area = getLocalBounds().reduced(5);

    // Master meter at bottom (spans full width, but with padding)
    auto masterArea = area.removeFromBottom(45);  // Height for meter
    masterMeter.setBounds(masterArea.reduced(15, 0));  // Horizontal padding

    // Gap and space for "MASTER" label (drawn in paint)
    area.removeFromBottom(15);

    // Crossfader
    int crossfaderHeight = 30;
    auto crossfaderArea = area.removeFromBottom(crossfaderHeight);
    crossfaderSlider.setBounds(crossfaderArea);

    // Small gap
    area.removeFromBottom(5);

    // Mute buttons row
    auto muteButtonArea = area.removeFromBottom(30);
    int halfWidth = muteButtonArea.getWidth() / 2;

    auto muteAArea = muteButtonArea.removeFromLeft(halfWidth).reduced(10, 0);
    auto muteBArea = muteButtonArea.reduced(10, 0);
    muteButtonA.setBounds(muteAArea);
    muteButtonB.setBounds(muteBArea);

    // Small gap
    area.removeFromBottom(5);

    // Volume faders take remaining space (side by side)
    int faderWidth = area.getWidth() / 2;
    volumeFaderA.setBounds(area.removeFromLeft(faderWidth));
    volumeFaderB.setBounds(area);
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
    // Get master levels from AudioEngine
    auto& levels = audioEngine->getMeterLevels();

    // Consume peaks and get RMS values for master output
    float peakL = levels.master[0].consumePeak();
    float rmsL = levels.master[0].getRms();
    float peakR = levels.master[1].consumePeak();
    float rmsR = levels.master[1].getRms();

    // Update master meter
    masterMeter.setLevels(peakL, rmsL, peakR, rmsR);

    // Check and consume clip flag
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
