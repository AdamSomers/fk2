#include "MainComponent.h"
#include "ui/ErrorDialog.h"

//==============================================================================
MainComponent::MainComponent()
    : deckComponentA(&audioEngine.getDeckA(), &audioEngine, DeckId::A),
      deckComponentB(&audioEngine.getDeckB(), &audioEngine, DeckId::B),
      mixerComponent(&audioEngine.getMixerParams(), &audioEngine)
{
    // Initialize application properties for persistent settings
    juce::PropertiesFile::Options options;
    options.applicationName = "Fk2";
    options.folderName = "Fk2";
    options.filenameSuffix = ".settings";
    appProperties.setStorageParameters(options);

    // Add dual-deck components as children
    addAndMakeVisible(deckComponentA);
    addAndMakeVisible(deckComponentB);
    addAndMakeVisible(mixerComponent);

    // Configure settings button
    settingsButton.onClick = [this]() { showSettings(); };
    settingsButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    settingsButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    addAndMakeVisible(settingsButton);

    // Set up audio with default stereo output (0 inputs, 2 outputs)
    // This initializes AudioDeviceManager with default device settings
    setAudioChannels(0, 2);

    // Attempt to load preferred device after audio is set up
    loadPreferredDevice();

    // Initialize waveform views now that audio is set up
    // WaveformView needs AudioFormatManager which is owned by DeckAudioSource
    deckComponentA.initializeWaveform(audioEngine.getDeckA().getFormatManager());
    deckComponentB.initializeWaveform(audioEngine.getDeckB().getFormatManager());

    // Taller window to accommodate waveforms
    setSize(1200, 380);
}

MainComponent::~MainComponent()
{
    // Save the current audio device preference
    savePreferredDevice();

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
    auto area = getLocalBounds();

    // Settings button in top-right corner
    auto topRow = area.removeFromTop(40);
    topRow.removeFromRight(10);  // Right margin
    settingsButton.setBounds(topRow.removeFromRight(80).reduced(0, 5));

    // Dual-deck layout: 40% Deck A | 20% Mixer | 40% Deck B
    auto deckAreaWidth = area.getWidth();
    int deckWidth = static_cast<int>(deckAreaWidth * 0.4f);
    int mixerWidth = deckAreaWidth - (2 * deckWidth);

    deckComponentA.setBounds(area.removeFromLeft(deckWidth));
    mixerComponent.setBounds(area.removeFromLeft(mixerWidth));
    deckComponentB.setBounds(area);
}

//==============================================================================
void MainComponent::showSettings()
{
    auto* settingsComp = new AudioSettingsComponent(deviceManager);

    juce::DialogWindow::LaunchOptions options;
    options.dialogTitle = "Audio Settings";
    options.dialogBackgroundColour = juce::Colour(0xff2a2a2a);
    options.content.setOwned(settingsComp);
    options.content->setSize(AudioSettingsComponent::preferredWidth,
                             AudioSettingsComponent::preferredHeight);
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;

    options.launchAsync();

    // Save the device selection when dialog closes
    // Note: launchAsync doesn't provide callback, so we save on next app launch
    // or add a listener. For now, save on app shutdown is sufficient.
}

void MainComponent::loadPreferredDevice()
{
    auto* settings = appProperties.getUserSettings();
    if (settings == nullptr)
        return;

    juce::String preferredDevice = settings->getValue("audioDevice", "");
    if (preferredDevice.isEmpty())
        return;

    // Check if preferred device is available
    auto currentSetup = deviceManager.getAudioDeviceSetup();
    auto* currentType = deviceManager.getCurrentDeviceTypeObject();

    if (currentType != nullptr)
    {
        juce::StringArray deviceNames = currentType->getDeviceNames();

        if (deviceNames.contains(preferredDevice))
        {
            // Preferred device is available, try to use it
            currentSetup.outputDeviceName = preferredDevice;
            juce::String error = deviceManager.setAudioDeviceSetup(currentSetup, true);

            if (error.isNotEmpty())
            {
                // Failed to set preferred device, show fallback notification
                ErrorDialog::showDeviceFallbackNotification(preferredDevice, this);
            }
        }
        else
        {
            // Preferred device not available, show fallback notification
            ErrorDialog::showDeviceFallbackNotification(preferredDevice, this);
        }
    }
}

void MainComponent::savePreferredDevice()
{
    auto* settings = appProperties.getUserSettings();
    if (settings == nullptr)
        return;

    auto currentSetup = deviceManager.getAudioDeviceSetup();
    settings->setValue("audioDevice", currentSetup.outputDeviceName);
    settings->saveIfNeeded();
}
