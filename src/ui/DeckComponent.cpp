#include "DeckComponent.h"
#include "ErrorDialog.h"

//==============================================================================
DeckComponent::DeckComponent(DeckAudioSource* deckSource, DeckId id)
    : deckAudioSource(deckSource),
      deckId(id)
{
    jassert(deckAudioSource != nullptr);

    // Wire transport controls to deck audio source
    transportControls.onPlay = [this]()
    {
        deckAudioSource->play();
        updatePlayingState();
    };

    transportControls.onPause = [this]()
    {
        deckAudioSource->pause();
        updatePlayingState();
    };

    transportControls.onStop = [this]()
    {
        // Stop pauses in place (does NOT jump to cue)
        deckAudioSource->stop();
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

    // Enable keyboard focus for space bar shortcut
    setWantsKeyboardFocus(true);

    // Start timer for UI updates (play button state)
    startTimer(100);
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
        pitchFader.setBaseBPM(120.0);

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

    // Top row: Load button and track name
    auto topRow = area.removeFromTop(30);
    loadButton.setBounds(topRow.removeFromLeft(60));
    topRow.removeFromLeft(10);  // Gap
    trackNameLabel.setBounds(topRow);

    area.removeFromTop(10);  // Gap

    // Main area: Transport controls and pitch fader
    auto mainArea = area;

    // Pitch fader on the right
    pitchFader.setBounds(mainArea.removeFromRight(80));

    mainArea.removeFromRight(10);  // Gap

    // Transport controls in remaining space (top portion)
    transportControls.setBounds(mainArea.removeFromTop(40));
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
