#include "MainComponent.h"

//==============================================================================
MainComponent::MainComponent()
    : deckComponent(&audioEngine.getDeck())
{
    // Add deck component as child
    addAndMakeVisible(deckComponent);

    // Set up audio with default stereo output (0 inputs, 2 outputs)
    // This initializes AudioDeviceManager with default device settings
    setAudioChannels(0, 2);

    setSize(800, 600);
}

MainComponent::~MainComponent()
{
    // CRITICAL: shutdownAudio() MUST be called BEFORE the audioEngine is destroyed
    // This ensures the audio callback stops before we tear down the engine
    shutdownAudio();
}

//==============================================================================
void MainComponent::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    // Delegate to audio engine
    audioEngine.prepareToPlay(samplesPerBlockExpected, sampleRate);
}

void MainComponent::releaseResources()
{
    // Delegate to audio engine
    audioEngine.releaseResources();
}

void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // Delegate to audio engine
    audioEngine.getNextAudioBlock(bufferToFill);
}

//==============================================================================
void MainComponent::paint(juce::Graphics& g)
{
    // Dark background
    g.fillAll(juce::Colour(0xff1a1a1a));
}

void MainComponent::resized()
{
    // Deck component fills the window
    deckComponent.setBounds(getLocalBounds());
}
