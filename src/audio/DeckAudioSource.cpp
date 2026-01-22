#include "DeckAudioSource.h"

//==============================================================================
DeckAudioSource::DeckAudioSource()
{
    // Register audio format readers (WAV, AIFF, FLAC)
    formatManager.registerBasicFormats();

    // Start the background disk reading thread BEFORE creating any sources
    readAheadThread.startThread(juce::Thread::Priority::high);
}

DeckAudioSource::~DeckAudioSource()
{
    // Critical shutdown sequence:
    // 1. Disconnect transport source from its input
    // 2. Destroy sources in correct order (outer to inner)
    // 3. Stop the thread last (it must outlive the sources)
    transportSource.setSource(nullptr);
    resamplingSource.reset();
    readerSource.reset();
    readAheadThread.stopThread(500);
}

//==============================================================================
bool DeckAudioSource::loadFile(const juce::File& file)
{
    // Create reader for the file
    auto* reader = formatManager.createReaderFor(file);
    if (reader == nullptr)
        return false;

    // Stop current playback and disconnect existing sources
    transportSource.stop();
    transportSource.setSource(nullptr);
    resamplingSource.reset();
    readerSource.reset();

    // Create the AudioSource chain:
    // 1. AudioFormatReaderSource (PositionableAudioSource) - reads from disk
    // 2. AudioTransportSource - provides transport control and buffering
    // 3. ResamplingAudioSource - handles playback rate changes (wraps transport)

    // Wrap the reader (reader ownership transfers to AudioFormatReaderSource)
    readerSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);

    // Connect to AudioTransportSource with background buffering
    // AudioFormatReaderSource IS a PositionableAudioSource
    // 32768 = read-ahead buffer size in samples
    transportSource.setSource(
        readerSource.get(),
        32768,                  // read-ahead buffer size
        &readAheadThread,       // background thread for disk reading
        reader->sampleRate,     // source sample rate for resampling
        2                       // max number of channels
    );

    // Wrap AudioTransportSource in ResamplingAudioSource for pitch/speed control
    // false = don't delete the source when done (we manage it)
    // 2 = number of output channels
    resamplingSource = std::make_unique<juce::ResamplingAudioSource>(
        &transportSource, false, 2);

    // Store file metadata
    fileSampleRate = reader->sampleRate;
    fileLengthInSamples = reader->lengthInSamples;

    return true;
}

//==============================================================================
void DeckAudioSource::play()
{
    transportSource.start();
}

void DeckAudioSource::pause()
{
    transportSource.stop();
}

void DeckAudioSource::stop()
{
    // Stop pauses in place (does NOT jump to cue - per CONTEXT.md)
    // Cue button (Phase 2) handles "jump to cue" behavior separately
    transportSource.stop();
}

//==============================================================================
void DeckAudioSource::setPosition(double seconds)
{
    transportSource.setPosition(seconds);
}

double DeckAudioSource::getPosition() const
{
    return transportSource.getCurrentPosition();
}

double DeckAudioSource::getLength() const
{
    return transportSource.getLengthInSeconds();
}

bool DeckAudioSource::isPlaying() const
{
    return transportSource.isPlaying();
}

//==============================================================================
void DeckAudioSource::setPlaybackRate(double rate)
{
    // Lock-free: use atomic store with relaxed memory ordering
    // Relaxed is sufficient because this is a simple value update
    // with no synchronization requirements beyond eventual visibility
    playbackRate.store(rate, std::memory_order_relaxed);
}

double DeckAudioSource::getPlaybackRate() const
{
    return playbackRate.load(std::memory_order_relaxed);
}

//==============================================================================
void DeckAudioSource::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    outputSampleRate = sampleRate;

    // Prepare the full chain
    transportSource.prepareToPlay(samplesPerBlockExpected, sampleRate);

    if (resamplingSource != nullptr)
        resamplingSource->prepareToPlay(samplesPerBlockExpected, sampleRate);
}

void DeckAudioSource::releaseResources()
{
    if (resamplingSource != nullptr)
        resamplingSource->releaseResources();

    transportSource.releaseResources();
}

void DeckAudioSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // CRITICAL: This runs on the audio thread
    // - NO memory allocation
    // - NO mutex/lock acquisition
    // - NO file I/O

    if (resamplingSource == nullptr)
    {
        // No file loaded - output silence
        bufferToFill.clearActiveBufferRegion();
        return;
    }

    // Read current playback rate (lock-free atomic read)
    double rate = playbackRate.load(std::memory_order_relaxed);

    // Apply playback rate to resampling source
    // This affects pitch and speed together (no time stretching)
    resamplingSource->setResamplingRatio(rate);

    // Get audio from the resampling source (which wraps transport source)
    resamplingSource->getNextAudioBlock(bufferToFill);
}
