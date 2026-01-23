#include "DeckComponent.h"
#include "ErrorDialog.h"
#include "../audio/AudioEngine.h"

//==============================================================================
DeckComponent::DeckComponent(DeckAudioSource* deckSource, AudioEngine* engine, DeckId id)
    : deckAudioSource(deckSource),
      audioEngine(engine),
      deckId(id),
      waveformColour(id == DeckId::A ? juce::Colour(0xff00bfff) : juce::Colour(0xffff8c00))
{
    jassert(deckAudioSource != nullptr);
    juce::ignoreUnused(audioEngine);  // Reserved for future use (meter levels moved to MixerComponent)

    // Wire transport controls to deck audio source (single play/pause toggle)
    transportControls.onPlayPause = [this]()
    {
        if (deckAudioSource->isPlaying())
            deckAudioSource->pause();
        else
            deckAudioSource->play();
        updatePlayingState();
    };

    addAndMakeVisible(transportControls);

    // Wire pitch fader to deck audio source
    pitchFader.onRatioChanged = [this](double ratio)
    {
        deckAudioSource->setPlaybackRate(ratio);
    };

    addAndMakeVisible(pitchFader);

    // Configure load button
    loadButton.onClick = [this]() { showFileChooser(); };
    loadButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    loadButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    addAndMakeVisible(loadButton);

    // Configure track name label
    trackNameLabel.setJustificationType(juce::Justification::centredLeft);
    trackNameLabel.setColour(juce::Label::textColourId, juce::Colours::lightgrey);
    trackNameLabel.setText("No track loaded", juce::dontSendNotification);
    trackNameLabel.setFont(juce::FontOptions(14.0f));
    addAndMakeVisible(trackNameLabel);

    // Add visualization components (waveformView created later via initializeWaveform)
    // Note: levelMeter moved to MixerComponent
    addAndMakeVisible(timeDisplay);
    addAndMakeVisible(bpmDisplay);

    // Enable keyboard focus for space bar shortcut
    setWantsKeyboardFocus(true);

    // Start timer for UI updates at ~30Hz for smooth visual updates
    startTimer(33);
}

//==============================================================================
void DeckComponent::initializeWaveform(juce::AudioFormatManager& formatManager)
{
    // Create waveform view with formatManager reference
    waveformView = std::make_unique<WaveformView>(formatManager);
    waveformView->setWaveformColour(waveformColour);

    // Wire seek callback to deck audio source
    waveformView->onSeek = [this](double position)
    {
        deckAudioSource->setPosition(position);
    };

    addAndMakeVisible(waveformView.get());
    resized();  // Re-layout to include waveform
}

//==============================================================================
void DeckComponent::loadTrack(const juce::File& file)
{
    juce::String ext = file.getFileExtension().toLowerCase();

    // Check for lossy formats (explicit rejection per AUD-02)
    if (ext == ".mp3" || ext == ".aac" || ext == ".m4a" || ext == ".ogg" || ext == ".wma")
    {
        ErrorDialog::showLossyFormatError(file, this);
        return;
    }

    // Check for supported formats
    if (ext != ".wav" && ext != ".aiff" && ext != ".aif" && ext != ".flac")
    {
        ErrorDialog::showGenericFormatError(file, this);
        return;
    }

    // Attempt to load
    if (deckAudioSource->loadFile(file))
    {
        // Update track name label
        trackNameLabel.setText(file.getFileName(), juce::dontSendNotification);

        // Update pitch fader with base BPM (hardcode 120 for now - beat detection is Phase 4)
        double baseBPM = 120.0;
        pitchFader.setBaseBPM(baseBPM);
        bpmDisplay.setBaseBPM(baseBPM);

        // Update waveform view with loaded file
        if (waveformView != nullptr)
        {
            waveformView->setFile(file);
            waveformView->setTrackLength(deckAudioSource->getLength());
        }

        // Update time display with track length
        timeDisplay.setTime(0.0, deckAudioSource->getLength(), 1.0);

        // Update play state
        updatePlayingState();
    }
    else
    {
        // File is supported format but failed to load (corrupt or unreadable)
        ErrorDialog::showGenericFormatError(file, this);
    }
}

//==============================================================================
bool DeckComponent::keyPressed(const juce::KeyPress& key)
{
    // Space bar toggles play/pause
    if (key == juce::KeyPress::spaceKey)
    {
        if (deckAudioSource->isPlaying())
        {
            deckAudioSource->pause();
        }
        else
        {
            deckAudioSource->play();
        }
        updatePlayingState();
        return true;
    }

    return false;
}

//==============================================================================
void DeckComponent::paint(juce::Graphics& g)
{
    // Dark background
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Highlight border during drag-over
    if (isDragOver)
    {
        g.setColour(juce::Colour(0xff4a7a4a));  // Green highlight
        g.drawRect(getLocalBounds(), 3);
    }

    // Deck identity label in top-left corner
    juce::String deckLabel = (deckId == DeckId::A) ? "DECK A" : "DECK B";
    g.setColour(juce::Colour(0xff6a6a6a));  // Subtle grey
    g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    g.drawText(deckLabel, 10, 5, 60, 20, juce::Justification::centredLeft);
}

void DeckComponent::resized()
{
    auto area = getLocalBounds().reduced(10);

    // Layout constants
    constexpr int topRowHeight = 30;
    constexpr int overviewHeight = 60;
    constexpr int scrollingHeight = 80;
    constexpr int timeRowHeight = 35;
    constexpr int transportHeight = TransportControls::kButtonHeight;
    constexpr int pitchWidth = 50;
    constexpr int bpmWidth = 70;
    constexpr int gap = 5;

    // Top row: Load button and track name (leave space for deck label)
    auto topRow = area.removeFromTop(topRowHeight);
    topRow.removeFromLeft(60);  // Space for "DECK A/B" label
    loadButton.setBounds(topRow.removeFromLeft(60));
    topRow.removeFromLeft(gap);
    trackNameLabel.setBounds(topRow);

    area.removeFromTop(gap);

    // Overview waveform: full width, fixed height
    auto overviewArea = area.removeFromTop(overviewHeight);

    area.removeFromTop(gap);

    // Scrolling waveform row: waveform on left, pitch slider on right
    auto scrollingRow = area.removeFromTop(scrollingHeight);
    auto pitchArea = scrollingRow.removeFromRight(pitchWidth);
    scrollingRow.removeFromRight(gap);
    auto scrollingArea = scrollingRow;

    area.removeFromTop(gap);

    // Time display row
    auto timeRow = area.removeFromTop(timeRowHeight);
    timeDisplay.setBounds(timeRow);

    area.removeFromTop(gap);

    // Transport row: play/pause button with BPM on right
    auto transportRow = area.removeFromTop(transportHeight);
    auto bpmArea = transportRow.removeFromRight(bpmWidth);
    bpmDisplay.setBounds(bpmArea);
    transportRow.removeFromRight(gap);
    transportControls.setBounds(transportRow);

    // Position pitch fader (absolute position since it's outside waveform view)
    pitchFader.setBounds(pitchArea);

    // WaveformView: position to cover both overview and scrolling areas
    // But we need to leave room for pitch slider in the scrolling row
    if (waveformView != nullptr)
    {
        // WaveformView expects overview at top, scrolling below
        // We need the scrolling part to stop before the pitch slider
        // Total height = overview + gap + scrolling
        int waveformTotalHeight = overviewHeight + gap + scrollingHeight;

        // Width needs to account for pitch slider space in scrolling row
        // Overview spans full width, but scrolling is narrower
        // We'll set WaveformView to full width and adjust internally
        waveformView->setBounds(overviewArea.getX(), overviewArea.getY(),
                                scrollingArea.getWidth(),  // Narrow to leave room for pitch
                                waveformTotalHeight);
    }
}

//==============================================================================
bool DeckComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    // Accept any audio file drag so we can show educational error for lossy formats
    for (const auto& file : files)
    {
        auto lower = juce::String(file).toLowerCase();
        // Accept lossless formats AND lossy formats (to show educational error)
        if (lower.endsWith(".wav") || lower.endsWith(".aiff") || lower.endsWith(".aif") ||
            lower.endsWith(".flac") || lower.endsWith(".mp3") || lower.endsWith(".aac") ||
            lower.endsWith(".m4a") || lower.endsWith(".ogg") || lower.endsWith(".wma"))
            return true;
    }
    return false;
}

void DeckComponent::fileDragEnter(const juce::StringArray& /*files*/, int /*x*/, int /*y*/)
{
    isDragOver = true;
    repaint();
}

void DeckComponent::fileDragExit(const juce::StringArray& /*files*/)
{
    isDragOver = false;
    repaint();
}

void DeckComponent::filesDropped(const juce::StringArray& files, int /*x*/, int /*y*/)
{
    isDragOver = false;
    repaint();

    // Try to load the first file - loadTrack handles format validation and errors
    if (files.size() > 0)
    {
        loadTrack(juce::File(files[0]));
    }
}

//==============================================================================
void DeckComponent::timerCallback()
{
    // Update play button state to match actual playback state
    updatePlayingState();

    // Get current playback state
    double position = deckAudioSource->getPosition();
    double length = deckAudioSource->getLength();
    double rate = deckAudioSource->getPlaybackRate();

    // Update waveform position
    if (waveformView != nullptr)
    {
        waveformView->setPosition(position);
    }

    // Update time display
    timeDisplay.setTime(position, length, rate);

    // Update BPM display with current playback rate
    bpmDisplay.setPlaybackRate(rate);

    // Note: Level meter updates moved to MixerComponent
}

void DeckComponent::updatePlayingState()
{
    transportControls.setPlaying(deckAudioSource->isPlaying());
}

void DeckComponent::showFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Select Audio File",
        juce::File::getSpecialLocation(juce::File::userMusicDirectory),
        "*.wav;*.aiff;*.aif;*.flac"
    );

    auto flags = juce::FileBrowserComponent::openMode
               | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync(flags, [this](const juce::FileChooser& fc)
    {
        auto result = fc.getResult();
        if (result.existsAsFile())
        {
            loadTrack(result);
        }
    });
}

bool DeckComponent::isAcceptedAudioFormat(const juce::String& filename)
{
    auto lower = filename.toLowerCase();
    return lower.endsWith(".wav")
        || lower.endsWith(".aiff")
        || lower.endsWith(".aif")
        || lower.endsWith(".flac");
}
