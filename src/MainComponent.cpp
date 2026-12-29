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

    // Add track list panel with cosmetic divider
    addAndMakeVisible(trackListComponent);
    addAndMakeVisible(resizerBar);

    // Wire track list double-click to load on deck
    trackListComponent.getModel().onTrackDoubleClicked = [this](int /*row*/, const juce::File& file) {
        loadTrackToAvailableDeck(file);
    };

    // Wire track list changes to mark session dirty
    trackListComponent.getModel().onTracksChanged = [this]() {
        markSessionDirty();
    };

    // Wire deck drag-drop to get track file from track list
    deckComponentA.onGetTrackFile = [this](int rowIndex) -> juce::File {
        if (auto* track = trackListComponent.getModel().getTrack(rowIndex))
            return track->file;
        return {};
    };
    deckComponentB.onGetTrackFile = [this](int rowIndex) -> juce::File {
        if (auto* track = trackListComponent.getModel().getTrack(rowIndex))
            return track->file;
        return {};
    };

    // Keep the track list's deck badges and BPMs current however a track was loaded
    auto wireTrackEvents = [this](DeckComponent& deck, int deckIndex) {
        deck.onTrackLoaded = [this, deckIndex](const juce::File& file) {
            trackListComponent.getModel().setTrackLoadedOnDeck(file, deckIndex);
            trackListComponent.getModel().refreshTrackMetadata(file);
        };
        deck.onTrackAnalysisChanged = [this](const juce::File& file) {
            trackListComponent.getModel().refreshTrackMetadata(file);
        };
    };
    wireTrackEvents(deckComponentA, 0);
    wireTrackEvents(deckComponentB, 1);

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

    // Taller window to accommodate waveforms and track list
    setSize(1200, 520);

    // Enable keyboard focus for shortcuts (Cmd+S, Cmd+O, Cmd+N)
    setWantsKeyboardFocus(true);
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

    // Settings button in top-right corner (smaller 20px header)
    auto topRow = area.removeFromTop(20);
    topRow.removeFromRight(10);  // Right margin
    settingsButton.setBounds(topRow.removeFromRight(60).reduced(0, 2));

    // Fixed-height decks+mixer area (aligns mixer bottom with deck bottom)
    constexpr int resizerHeight = 5;
    auto decksArea = area.removeFromTop(DeckComponent::kDeckHeight);

    // Resizer bar (cosmetic divider)
    auto resizerArea = area.removeFromTop(resizerHeight);
    resizerBar.setBounds(resizerArea);

    // Track list gets ALL remaining space (flex-grow behavior)
    trackListComponent.setBounds(area);

    // Dual-deck layout within decksArea: 40% Deck A | 20% Mixer | 40% Deck B
    auto deckAreaWidth = decksArea.getWidth();
    int deckWidth = static_cast<int>(deckAreaWidth * 0.4f);
    int mixerWidth = deckAreaWidth - (2 * deckWidth);

    deckComponentA.setBounds(decksArea.removeFromLeft(deckWidth));
    mixerComponent.setBounds(decksArea.removeFromLeft(mixerWidth));
    deckComponentB.setBounds(decksArea);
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

//==============================================================================
// Session Management

void MainComponent::loadTrackToAvailableDeck(const juce::File& file)
{
    // Load to first non-playing deck, prefer A
    if (!audioEngine.getDeckA().isPlaying()) {
        deckComponentA.loadTrack(file);
    } else if (!audioEngine.getDeckB().isPlaying()) {
        deckComponentB.loadTrack(file);
    }
    // If both playing, do nothing (per spec)
}

void MainComponent::markSessionDirty()
{
    // Don't auto-save while loading a session (would corrupt the file)
    if (isApplyingSession)
        return;

    currentSession.isDirty = true;
    // Auto-save if session file exists
    if (currentSession.sessionFile.existsAsFile()) {
        saveCurrentSession();
    }
}

bool MainComponent::keyPressed(const juce::KeyPress& key)
{
    if (key.getModifiers().isCommandDown()) {
        if (key.getKeyCode() == 'N' || key.getKeyCode() == 'n') {
            newSession();
            return true;
        }
        if (key.getKeyCode() == 'S' || key.getKeyCode() == 's') {
            if (key.getModifiers().isShiftDown())
                saveSessionAs();
            else
                saveSession();
            return true;
        }
        if (key.getKeyCode() == 'O' || key.getKeyCode() == 'o') {
            loadSession();
            return true;
        }
        if (key.getKeyCode() == ',') {
            showSettings();
            return true;
        }
    }
    return false;
}

void MainComponent::newSession()
{
    // TODO: Check for unsaved changes and prompt
    currentSession.clear();
    trackListComponent.getModel().clear();
    // Don't unload decks - just clear session reference
}

void MainComponent::saveSession()
{
    if (currentSession.sessionFile.existsAsFile()) {
        saveCurrentSession();
    } else {
        saveSessionAs();
    }
}

void MainComponent::saveSessionAs()
{
    sessionChooser = std::make_unique<juce::FileChooser>(
        "Save Session",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
            .getChildFile("Untitled.fk2session"),
        "*.fk2session",
        true
    );

    auto flags = juce::FileBrowserComponent::saveMode
               | juce::FileBrowserComponent::canSelectFiles
               | juce::FileBrowserComponent::warnAboutOverwriting;

    sessionChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
        auto result = fc.getResult();
        if (result != juce::File()) {
            // Ensure .fk2session extension
            auto file = result;
            if (!file.hasFileExtension(".fk2session")) {
                file = file.withFileExtension(".fk2session");
            }
            currentSession.sessionFile = file;
            saveCurrentSession();
        }
    });
}

void MainComponent::loadSession()
{
    sessionChooser = std::make_unique<juce::FileChooser>(
        "Load Session",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.fk2session",
        true
    );

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectFiles;

    sessionChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
        auto result = fc.getResult();
        if (result.existsAsFile()) {
            currentSession = fk2::Session::loadFromFile(result);
            applySessionState();

            // Notify user of missing files
            if (currentSession.hasMissingFiles()) {
                auto missing = currentSession.getMissingFilePaths();
                juce::AlertWindow::showMessageBoxAsync(
                    juce::MessageBoxIconType::WarningIcon,
                    "Missing Files",
                    "Some files could not be found:\n\n" + missing.joinIntoString("\n"));
            }
        }
    });
}

void MainComponent::captureSessionState()
{
    // Capture deck A state
    currentSession.deckA.trackFile = deckComponentA.getCurrentFile();
    currentSession.deckA.position = audioEngine.getDeckA().getPosition();
    currentSession.deckA.cuePoint = deckComponentA.getCuePoint();
    currentSession.deckA.syncEnabled = audioEngine.getSyncManager().isSyncEnabled(fk2::DeckIndex::A);
    currentSession.deckA.playbackRate = audioEngine.getDeckA().getPlaybackRate();

    // Capture deck B state
    currentSession.deckB.trackFile = deckComponentB.getCurrentFile();
    currentSession.deckB.position = audioEngine.getDeckB().getPosition();
    currentSession.deckB.cuePoint = deckComponentB.getCuePoint();
    currentSession.deckB.syncEnabled = audioEngine.getSyncManager().isSyncEnabled(fk2::DeckIndex::B);
    currentSession.deckB.playbackRate = audioEngine.getDeckB().getPlaybackRate();

    // Capture track list
    currentSession.trackList.clear();
    for (const auto& track : trackListComponent.getModel().getTracks()) {
        currentSession.trackList.add({track.file, track.isMissing});
    }

    // Capture sync settings
    currentSession.masterDeck = static_cast<int>(audioEngine.getSyncManager().getMasterDeck());
    currentSession.syncModeDownbeat = audioEngine.getSyncManager().isSyncToDownbeat();
}

void MainComponent::applySessionState()
{
    // Prevent auto-save during session load (would corrupt the session file)
    isApplyingSession = true;

    // Apply track list
    trackListComponent.getModel().clear();
    // Missing files stay in the list, greyed out. Dropping them here would let the next
    // auto-save erase them for good, for example when a drive isn't plugged in yet.
    for (const auto& track : currentSession.trackList)
        trackListComponent.getModel().addTrack(track.file);

    // Apply deck A state
    if (currentSession.deckA.trackFile.existsAsFile()) {
        deckComponentA.loadTrack(currentSession.deckA.trackFile);
        audioEngine.getDeckA().setPosition(currentSession.deckA.position);
        deckComponentA.setCuePoint(currentSession.deckA.cuePoint);
        deckComponentA.setPlaybackRate(currentSession.deckA.playbackRate);
    }

    // Apply deck B state
    if (currentSession.deckB.trackFile.existsAsFile()) {
        deckComponentB.loadTrack(currentSession.deckB.trackFile);
        audioEngine.getDeckB().setPosition(currentSession.deckB.position);
        deckComponentB.setCuePoint(currentSession.deckB.cuePoint);
        deckComponentB.setPlaybackRate(currentSession.deckB.playbackRate);
    }

    // Apply sync settings (must be done AFTER tracks are loaded so beat grids exist)
    auto& syncMgr = audioEngine.getSyncManager();

    // Set master deck first (if any)
    if (currentSession.masterDeck == 0) {
        syncMgr.setMasterDeck(fk2::DeckIndex::A);
    } else if (currentSession.masterDeck == 1) {
        syncMgr.setMasterDeck(fk2::DeckIndex::B);
    }

    // Set sync enabled states
    syncMgr.setSyncEnabled(fk2::DeckIndex::A, currentSession.deckA.syncEnabled);
    syncMgr.setSyncEnabled(fk2::DeckIndex::B, currentSession.deckB.syncEnabled);

    // Set sync mode (beat vs downbeat)
    syncMgr.setSyncToDownbeat(currentSession.syncModeDownbeat);

    // Re-enable auto-save now that session is fully loaded
    isApplyingSession = false;
}

void MainComponent::saveCurrentSession()
{
    captureSessionState();
    currentSession.saveToFile(currentSession.sessionFile);
    currentSession.isDirty = false;
}
