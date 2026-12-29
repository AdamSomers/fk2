#include "DeckComponent.h"
#include "ErrorDialog.h"
#include "../audio/AudioEngine.h"
#include <cmath>

//==============================================================================
DeckComponent::DeckComponent(DeckAudioSource* deckSource, AudioEngine* engine, DeckId id)
    : deckAudioSource(deckSource),
      audioEngine(engine),
      deckId(id),
      waveformColour(id == DeckId::A ? juce::Colour(0xff00bfff) : juce::Colour(0xffff8c00))
{
    jassert(deckAudioSource != nullptr);
    jassert(audioEngine != nullptr);

    // Wire transport controls to deck audio source (with quantized launch support)
    transportControls.onPlayPause = [this]()
    {
        if (deckAudioSource->isPlaying())
        {
            deckAudioSource->pause();
            audioEngine->cancelQuantizedLaunch(getDeckIndex());  // Cancel pending launch if pausing
        }
        else
        {
            handlePlay();  // Use quantized launch when synced
        }
        updatePlayingState();
    };

    addAndMakeVisible(transportControls);

    // Wire sync button callbacks to SyncManager
    syncButton.onSyncToggled = [this](bool enabled)
    {
        // With no master chosen yet, follow the other deck if it is already playing
        auto& syncMgr = audioEngine->getSyncManager();
        if (enabled && syncMgr.getMasterDeck() == fk2::DeckIndex::None)
        {
            const bool isA = getDeckIndex() == fk2::DeckIndex::A;
            if ((isA ? audioEngine->getDeckB() : audioEngine->getDeckA()).isPlaying())
                audioEngine->setMasterDeck(isA ? fk2::DeckIndex::B : fk2::DeckIndex::A);
        }

        audioEngine->setSyncEnabled(getDeckIndex(), enabled);

        // The deck keeps the tempo it was synced to, so show that on the fader
        if (!enabled)
            pitchFader.setPercentage((deckAudioSource->getPlaybackRate() - 1.0) * 100.0, false);
    };

    syncButton.onMasterClicked = [this]()
    {
        audioEngine->setMasterDeck(getDeckIndex());
        pitchFader.setPercentage((deckAudioSource->getPlaybackRate() - 1.0) * 100.0, false);
    };

    // Sync mode toggle (beat vs downbeat/bar)
    syncButton.onSyncModeChanged = [this](bool toDownbeat)
    {
        if (audioEngine != nullptr) {
            audioEngine->getSyncManager().setSyncToDownbeat(toDownbeat);
        }
    };

    addAndMakeVisible(syncButton);

    // Wire pitch fader to deck audio source
    pitchFader.onRatioChanged = [this](double ratio)
    {
        deckAudioSource->setPlaybackRate(ratio);

        // Moving the rate slider disables sync on this deck (user taking manual control)
        auto& syncMgr = audioEngine->getSyncManager();
        if (syncMgr.isSyncEnabled(getDeckIndex()))
        {
            syncMgr.setSyncEnabled(getDeckIndex(), false);
            syncButton.setSyncEnabled(false);
        }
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

    // Configure reset button
    resetBpmButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
    resetBpmButton.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
    resetBpmButton.onClick = [this]() { resetBeatGrid(); };
    addAndMakeVisible(resetBpmButton);

    // Configure CUE button (dark red background)
    cueButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff8b0000));
    cueButton.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
    cueButton.onClick = [this]() { handleCueButton(); };
    addAndMakeVisible(cueButton);

    // Wire BPMDisplay callback for manual Track Tempo changes
    bpmDisplay.onTrackTempoChanged = [this](double newBpm)
    {
        if (beatGrid != nullptr)
        {
            beatGrid->setBpm(newBpm);
            saveCurrentBeatGrid();
        }
    };

    // Wire BPMDisplay callback for manual Playback Tempo changes
    bpmDisplay.onPlaybackTempoChanged = [this](double newPlaybackTempo)
    {
        // Calculate required rate from desired playback tempo
        double trackTempo = bpmDisplay.getTrackTempo();
        if (trackTempo > 0.0)
        {
            double requiredRate = newPlaybackTempo / trackTempo;

            // Clamp to valid pitch range (0.5 to 1.5 = +/- 50%)
            requiredRate = juce::jlimit(0.5, 1.5, requiredRate);

            // Convert to percentage for PitchFader (-50 to +50)
            double percentage = (requiredRate - 1.0) * 100.0;

            // Update pitch fader (this will trigger onRatioChanged -> deckAudioSource)
            pitchFader.setPercentage(percentage);
        }
    };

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
        // Reset master sample position if this deck is master (seek changes master position)
        if (audioEngine->getSyncManager().getMasterDeck() == getDeckIndex())
        {
            audioEngine->resetMasterSamplePosition();
        }
        else
        {
            // A synced deck stays on the beat wherever it is moved to
            audioEngine->requestBeatAlign(getDeckIndex());
        }
    };

    // Wire grid changed callback for auto-save
    waveformView->setOnGridChanged([this]()
    {
        saveCurrentBeatGrid();
    });

    // Wire BPM adjust callback for Shift+Cmd drag
    waveformView->setOnBpmAdjust([this](double newBpm)
    {
        if (beatGrid != nullptr)
        {
            bpmDisplay.setTrackTempo(newBpm);
            bpmDisplay.setLowConfidence(false);  // User adjusted = confident
            saveCurrentBeatGrid();
        }
    });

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
        // Store current file for potential re-analyze
        currentFile = file;

        // Update track name label
        trackNameLabel.setText(file.getFileName(), juce::dontSendNotification);

        // A launch that was waiting on either deck's old position no longer makes sense
        audioEngine->cancelQuantizedLaunch(getDeckIndex());
        if (audioEngine->getSyncManager().getMasterDeck() == getDeckIndex())
        {
            audioEngine->cancelQuantizedLaunch(fk2::DeckIndex::A);
            audioEngine->cancelQuantizedLaunch(fk2::DeckIndex::B);
        }

        // Load or detect BPM
        auto metadata = fk2::TrackMetadata::loadFromFile(fk2::TrackMetadata::getSidecarPath(file));
        if (!metadata.hasValidBpm() || metadata.needsReanalysis())
            metadata = analyzeTrack(file, metadata.cuePoint);
        applyBeatGrid(metadata);

        // Load cue point from sidecar (or default to first beat)
        cuePoint = metadata.cuePoint;
        if (cuePoint < 0.0 && beatGrid && beatGrid->getBpm() > 0.0) {
            cuePoint = beatGrid->getFirstBeatTime();
        }

        // Update waveform view with loaded file
        if (waveformView != nullptr)
        {
            waveformView->setFile(file);
            waveformView->setTrackLength(deckAudioSource->getLength());
            waveformView->setCuePoint(cuePoint);
        }

        // Update time display with track length
        timeDisplay.setTime(0.0, deckAudioSource->getLength(), 1.0);

        // Reset master sample position if this deck is master (track load resets position)
        if (audioEngine->getSyncManager().getMasterDeck() == getDeckIndex())
        {
            audioEngine->resetMasterSamplePosition();
        }

        // Update play state
        updatePlayingState();

        if (onTrackLoaded)
            onTrackLoaded(file);
    }
    else
    {
        // File is supported format but failed to load (corrupt or unreadable)
        // loadFile() left the deck untouched, so the current track carries on
        ErrorDialog::showGenericFormatError(file, this);
    }
}

//==============================================================================
void DeckComponent::resetBeatGrid()
{
    if (!currentFile.existsAsFile())
        return;

    // Throw away the BPM and grid, but keep the cue point
    auto metadata = fk2::TrackMetadata::loadFromFile(fk2::TrackMetadata::getSidecarPath(currentFile));
    applyBeatGrid(analyzeTrack(currentFile, metadata.cuePoint));

    if (onTrackAnalysisChanged)
        onTrackAnalysisChanged(currentFile);
}

fk2::TrackMetadata DeckComponent::analyzeTrack(const juce::File& file, double existingCuePoint)
{
    fk2::TrackMetadata metadata;
    metadata.cuePoint = existingCuePoint;

    std::unique_ptr<juce::AudioFormatReader> reader(
        deckAudioSource->getFormatManager().createReaderFor(file));

    if (reader != nullptr)
    {
        const auto result = fk2::BpmDetector().analyze(reader.get());
        metadata.bpm = result.bpm;
        metadata.bpmConfidence = result.confidence;
        metadata.firstBeatTime = result.firstBeatTime;
        metadata.saveToFile(fk2::TrackMetadata::getSidecarPath(file));
    }

    return metadata;
}

void DeckComponent::applyBeatGrid(const fk2::TrackMetadata& metadata)
{
    auto newGrid = std::make_unique<fk2::BeatGrid>(
        metadata.bpm, metadata.firstBeatTime, metadata.downbeatPosition);
    newGrid->addListener(this);

    // Point the waveform at the new grid before the old one is freed
    if (waveformView != nullptr)
        waveformView->setBeatGrid(newGrid.get());
    beatGrid = std::move(newGrid);
    beatGridChanged(*beatGrid);

    bpmDisplay.setTrackTempo(metadata.hasValidBpm() ? metadata.bpm : 120.0);
    bpmDisplay.setLowConfidence(metadata.bpmConfidence < 0.7);
}

void DeckComponent::beatGridChanged(const fk2::BeatGrid& grid)
{
    audioEngine->getSyncManager().setBeatGrid(getDeckIndex(), &grid);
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
            audioEngine->cancelQuantizedLaunch(getDeckIndex());  // Cancel pending launch if pausing
        }
        else
        {
            handlePlay();  // Use quantized launch when synced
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
    constexpr int infoRowHeight = 86;  // Taller row for dual BPM display (Track + Playback)
    constexpr int transportHeight = TransportControls::kButtonHeight;
    constexpr int pitchWidth = 50;
    constexpr int bpmWidth = 80;  // Wider for dual tempo labels
    constexpr int gap = 5;

    // Top row: Load button and track name (leave space for deck label)
    auto topRow = area.removeFromTop(topRowHeight);
    topRow.removeFromLeft(60);  // Space for "DECK A/B" label
    loadButton.setBounds(topRow.removeFromLeft(60));
    topRow.removeFromLeft(gap);
    trackNameLabel.setBounds(topRow);

    area.removeFromTop(gap);

    // Waveform area: pitch slider spans BOTH waveforms (overview + scrolling)
    // Layout: [Overview + Scrolling Waveforms] [Pitch Slider]
    int waveformTotalHeight = overviewHeight + gap + scrollingHeight;
    auto waveformRow = area.removeFromTop(waveformTotalHeight);

    // Pitch slider on the right, spanning full waveform height
    auto pitchArea = waveformRow.removeFromRight(pitchWidth);
    waveformRow.removeFromRight(gap);

    // Waveform view takes the remaining space
    auto waveformArea = waveformRow;

    area.removeFromTop(gap);

    // Info row: Time display on left, BPM display on right (taller for visibility)
    auto infoRow = area.removeFromTop(infoRowHeight);
    bpmDisplay.setBounds(infoRow.removeFromRight(bpmWidth));
    infoRow.removeFromRight(gap);
    timeDisplay.setBounds(infoRow);

    area.removeFromTop(gap);

    // Transport row: sync button, play/pause button, CUE button, and reset button
    auto transportRow = area.removeFromTop(transportHeight);
    constexpr int resetWidth = 50;
    constexpr int cueWidth = 45;
    constexpr int syncWidth = 250;  // Increased for SYNC + Master + Bar toggle
    constexpr int playMaxWidth = 100;
    resetBpmButton.setBounds(transportRow.removeFromRight(resetWidth));
    transportRow.removeFromRight(gap);
    cueButton.setBounds(transportRow.removeFromRight(cueWidth));
    transportRow.removeFromRight(gap);
    syncButton.setBounds(transportRow.removeFromLeft(syncWidth));
    transportRow.removeFromLeft(gap);
    // Constrain play/pause button width
    int playWidth = juce::jmin(transportRow.getWidth(), playMaxWidth);
    int playX = transportRow.getX() + (transportRow.getWidth() - playWidth) / 2;
    transportControls.setBounds(playX, transportRow.getY(), playWidth, transportRow.getHeight());

    // Position pitch fader spanning both waveforms
    pitchFader.setBounds(pitchArea);

    // WaveformView covers overview and scrolling areas
    if (waveformView != nullptr)
    {
        waveformView->setBounds(waveformArea);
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
// DragAndDropTarget interface (internal drags from track list)

bool DeckComponent::isInterestedInDragSource(const SourceDetails& details)
{
    // Accept drags from track list (format: "TrackListRow:N")
    // BUT reject if deck is currently playing (don't interrupt playback)
    if (!details.description.toString().startsWith("TrackListRow:"))
        return false;

    // Don't allow loading while playing
    if (deckAudioSource != nullptr && deckAudioSource->isPlaying())
        return false;

    return true;
}

void DeckComponent::itemDragEnter(const SourceDetails& /*details*/)
{
    // Only show highlight if not playing (double-check in case state changed)
    if (deckAudioSource != nullptr && deckAudioSource->isPlaying())
        return;

    isDragOver = true;
    repaint();
}

void DeckComponent::itemDragExit(const SourceDetails& /*details*/)
{
    isDragOver = false;
    repaint();
}

void DeckComponent::itemDropped(const SourceDetails& details)
{
    isDragOver = false;
    repaint();

    // Parse row index from "TrackListRow:N"
    auto desc = details.description.toString();
    if (desc.startsWith("TrackListRow:") && onGetTrackFile)
    {
        int rowIndex = desc.substring(13).getIntValue();
        juce::File trackFile = onGetTrackFile(rowIndex);

        if (trackFile.existsAsFile())
        {
            loadTrack(trackFile);
        }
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
    double rate = deckAudioSource->getEffectivePlaybackRate();  // Use effective rate (synced or manual)

    // Quantized launch is now handled sample-accurately in AudioEngine::getNextAudioBlock()
    // Just update play state if audio thread completed a pending launch
    if (audioEngine->hasQuantizedLaunchPending(getDeckIndex()) == false && deckAudioSource->isPlaying())
    {
        updatePlayingState();
    }

    // Update waveform position
    if (waveformView != nullptr)
    {
        waveformView->setPosition(position);
    }

    // Update time display
    timeDisplay.setTime(position, length, rate);

    // Update BPM display with current playback rate
    bpmDisplay.setPlaybackRate(rate);

    // Update sync button state from SyncManager
    auto& syncMgr = audioEngine->getSyncManager();
    syncButton.setSyncEnabled(syncMgr.isSyncEnabled(getDeckIndex()));
    syncButton.setIsMaster(syncMgr.getMasterDeck() == getDeckIndex());
    syncButton.setSyncToDownbeat(syncMgr.isSyncToDownbeat());

    // When sync is active, update pitch fader to show effective rate (silently, no callback)
    if (syncMgr.isSyncEnabled(getDeckIndex()))
    {
        double percentage = (rate - 1.0) * 100.0;  // Convert ratio to percentage
        pitchFader.setPercentage(percentage, false);  // Update without triggering callback
    }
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

//==============================================================================
void DeckComponent::saveCurrentBeatGrid()
{
    if (!currentFile.existsAsFile() || beatGrid == nullptr)
        return;

    auto sidecarPath = fk2::TrackMetadata::getSidecarPath(currentFile);

    // Load existing metadata to preserve other fields
    auto metadata = fk2::TrackMetadata::loadFromFile(sidecarPath);

    // Update beat grid fields
    metadata.bpm = beatGrid->getBpm();
    metadata.firstBeatTime = beatGrid->getFirstBeatTime();
    metadata.downbeatPosition = beatGrid->getDownbeatPosition();
    metadata.bpmUserEdited = true;

    // Save to sidecar
    metadata.saveToFile(sidecarPath);

    if (onTrackAnalysisChanged)
        onTrackAnalysisChanged(currentFile);
}

//==============================================================================
void DeckComponent::handleCueButton()
{
    if (deckAudioSource == nullptr) return;

    bool isPlaying = deckAudioSource->isPlaying();

    if (isPlaying) {
        // Playing: jump to cue and pause
        // Use setCuePosition which sets a pending flush flag.
        // On next audio callback, the resampler will be flushed on the audio thread
        // AFTER the transport has seeked, ensuring sample-accurate positioning.
        // This matches how quantized launch achieves sample-accurate sync.
        deckAudioSource->pause();
        audioEngine->cancelQuantizedLaunch(getDeckIndex());

        double targetPos = cuePoint;
        if (targetPos < 0.0 && beatGrid && beatGrid->getBpm() > 0.0) {
            // Use first beat if no cue set
            targetPos = beatGrid->getFirstBeatTime();
        }
        if (targetPos >= 0.0) {
            deckAudioSource->setCuePosition(targetPos);
        }
        updatePlayingState();
    } else {
        // Paused: set cue at current position
        double currentPos = deckAudioSource->getPosition();

        // Snap to beat unless Cmd held
        if (!juce::ModifierKeys::currentModifiers.isCommandDown() && beatGrid && beatGrid->getBpm() > 0.0) {
            // Get nearest beat: convert to beat index and back to time
            int nearestBeatIndex = beatGrid->getBeatIndexAtTime(currentPos);
            currentPos = beatGrid->getBeatTimeAt(nearestBeatIndex);
        }

        cuePoint = currentPos;
        saveCuePointToSidecar();

        // Update waveform displays
        if (waveformView) {
            waveformView->setCuePoint(cuePoint);
        }
    }
}

//==============================================================================
void DeckComponent::saveCuePointToSidecar()
{
    if (!currentFile.existsAsFile()) return;

    auto sidecarFile = fk2::TrackMetadata::getSidecarPath(currentFile);
    auto metadata = fk2::TrackMetadata::loadFromFile(sidecarFile);
    metadata.cuePoint = cuePoint;
    metadata.saveToFile(sidecarFile);
}

//==============================================================================
void DeckComponent::setCuePoint(double seconds)
{
    cuePoint = seconds;
    if (waveformView) {
        waveformView->setCuePoint(cuePoint);
    }
    saveCuePointToSidecar();
}

void DeckComponent::setPlaybackRate(double rate)
{
    pitchFader.setPercentage((rate - 1.0) * 100.0);
}

//==============================================================================
fk2::DeckIndex DeckComponent::getDeckIndex() const
{
    return (deckId == DeckId::A) ? fk2::DeckIndex::A : fk2::DeckIndex::B;
}

//==============================================================================
void DeckComponent::handlePlay()
{
    auto& syncMgr = audioEngine->getSyncManager();
    fk2::DeckIndex myIndex = getDeckIndex();

    // Quantized launch: if sync enabled and not master, wait for master beat
    if (syncMgr.isSyncEnabled(myIndex) && syncMgr.getMasterDeck() != myIndex)
    {
        fk2::DeckIndex masterIdx = syncMgr.getMasterDeck();
        if (masterIdx != fk2::DeckIndex::None)
        {
            DeckAudioSource* masterDeck = (masterIdx == fk2::DeckIndex::A)
                ? &audioEngine->getDeckA()
                : &audioEngine->getDeckB();

            // Only wait if master is actually playing
            if (masterDeck->isPlaying())
            {
                const auto masterGrid = syncMgr.getBeatGrid(masterIdx);
                if (masterGrid.hasValidGrid())
                {
                    // Get master position and calculate target beat
                    double masterPos = masterDeck->getPosition();
                    double beatPeriod = 60.0 / masterGrid.getBpm();

                    // Look-back tolerance: if we just passed a beat within 50ms, use that beat
                    // This prevents "off by one" when user presses play just as a beat passes
                    constexpr double lookBackTolerance = 0.050;  // 50ms

                    // Get the NEXT beat from current position
                    double nextBeatTime = syncMgr.getQuantizedStartPosition(masterPos, 0);

                    // Calculate the PREVIOUS beat (the one we might have just passed)
                    double prevBeatTime = nextBeatTime - beatPeriod;
                    if (syncMgr.isSyncToDownbeat())
                        prevBeatTime = nextBeatTime - (beatPeriod * 4.0);  // Previous downbeat

                    // Choose target beat time
                    double targetBeatTime;
                    double timeSincePrevBeat = masterPos - prevBeatTime;
                    if (timeSincePrevBeat >= 0.0 && timeSincePrevBeat <= lookBackTolerance)
                    {
                        targetBeatTime = prevBeatTime;  // Use the beat we just passed
                    }
                    else
                    {
                        targetBeatTime = nextBeatTime;  // Use next beat as normal
                    }

                    // Calculate slave's start beat from current position.
                    // The slave starts at its OWN beat position - this is correct DJ sync behavior.
                    // The slave deck plays from its own position, just beat-matched to master tempo.
                    //
                    // CRITICAL: If slave is exactly ON a beat (e.g., at cue point), use THAT beat,
                    // not the next one. Otherwise we get off-by-one beat error. Apply same
                    // look-back tolerance as master calculation to handle floating-point edge cases.
                    double slaveStartPos;
                    if (beatGrid != nullptr && beatGrid->getBpm() > 0.0)
                    {
                        double slavePos = deckAudioSource->getPosition();

                        // Use rounding to find nearest beat (matches getBeatIndexAtTime behavior)
                        int nearestBeatIndex = beatGrid->getBeatIndexAtTime(slavePos);
                        double nearestBeatTime = beatGrid->getBeatTimeAt(nearestBeatIndex);

                        // If we're within half a sample of a beat, we're "on" it - use that beat
                        // This handles floating-point precision issues at beat boundaries
                        double fileSampleRate = deckAudioSource->getFileSampleRate();
                        double halfSampleTolerance = 0.5 / fileSampleRate;
                        double distanceToNearestBeat = std::abs(slavePos - nearestBeatTime);

                        if (distanceToNearestBeat <= halfSampleTolerance)
                        {
                            // We're exactly on a beat - start from this beat
                            slaveStartPos = nearestBeatTime;
                        }
                        else if (slavePos < nearestBeatTime)
                        {
                            // We're before the nearest beat - that IS the next beat
                            slaveStartPos = nearestBeatTime;
                        }
                        else
                        {
                            // We're past the nearest beat - next beat is one more
                            slaveStartPos = beatGrid->getBeatTimeAt(nearestBeatIndex + 1);
                        }
                    }
                    else
                    {
                        slaveStartPos = deckAudioSource->getPosition();
                    }

                    // Convert times to samples for sample-accurate launch
                    // Use rounding (not truncation) to minimize cumulative sample offset
                    // Master trigger: use output sample rate (matches masterAccumulatedSamples_)
                    // Slave start: use file sample rate (getNextAudioBlockFrom divides by fileSampleRate)
                    double outputSampleRate = audioEngine->getSampleRate();
                    int64_t triggerSample = static_cast<int64_t>(std::round(targetBeatTime * outputSampleRate));
                    int64_t slaveStartSample = static_cast<int64_t>(std::round(slaveStartPos * deckAudioSource->getFileSampleRate()));

                    // PRE-SEEK the slave deck from UI thread BEFORE requesting launch
                    // This allows the BufferingAudioSource time to fill its buffer before
                    // the audio thread needs to render. Without this, seeking on the audio
                    // thread causes a buffer cache miss, resulting in phase offset/comb filtering.
                    // NOTE: Use setPositionForLaunch which does NOT flush the outer resampler.
                    // The outer resampler is flushed on the audio thread when the launch triggers,
                    // AFTER play() starts the transport. This ensures the resampler fills with
                    // real audio, not silence from the stopped transport.
                    deckAudioSource->setPositionForLaunch(slaveStartPos);

                    // Align the engine's master position first, so the launch can't be judged
                    // against a stale one
                    audioEngine->syncMasterSamplePosition(masterIdx);

                    // Request sample-accurate quantized launch from audio engine
                    // Pass slavePreSeeked=true to indicate position is already set
                    audioEngine->requestQuantizedLaunch(myIndex, triggerSample, slaveStartSample, true);

                    return;  // Don't play yet - audio thread will start playback
                }
            }
        }
    }

    // Normal play (not synced, is master, or master not playing)
    deckAudioSource->play();
}
