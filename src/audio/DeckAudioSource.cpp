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
    readerSource.reset();
    readAheadThread.stopThread(500);
}

//==============================================================================
bool DeckAudioSource::loadFile(const juce::File& file)
{
    // Create reader for the file FIRST (before modifying any state)
    auto* reader = formatManager.createReaderFor(file);
    if (reader == nullptr)
        return false;

    if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
    {
        delete reader;
        return false;
    }

    // Safe while audio runs: setSource() swaps the source under the transport's own
    // lock and only then frees the old one. The old reader must outlive that swap.
    auto newReaderSource = std::make_unique<juce::AudioFormatReaderSource>(reader, true);

    transportSource.stop();
    transportSource.setSource(
        newReaderSource.get(),
        32768,                  // read-ahead buffer size
        &readAheadThread,       // background thread for disk reading
        reader->sampleRate,     // source sample rate for resampling
        2                       // max number of channels
    );
    readerSource = std::move(newReaderSource);

    // Drop what the resampler still holds from the previous track
    pendingResamplerFlush.store(true, std::memory_order_release);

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

void DeckAudioSource::setPositionAndFlush(double seconds)
{
    transportSource.setPosition(seconds);

    // Flush resampler buffers after seek to avoid phase offset
    // Used by sync launch to ensure clean start from new position
    resamplingSource.flushBuffers();
}

void DeckAudioSource::setPositionForLaunch(double seconds)
{
    // Seek transport WITHOUT flushing outer resampler
    // Used for pre-seeking from UI thread before quantized launch.
    // The outer resampler flush happens on the audio thread when the launch triggers.
    // This allows BufferingAudioSource time to fill while we wait for the beat.
    // Note: transportSource.setPosition() internally flushes its own resampler.
    transportSource.setPosition(seconds);
}

void DeckAudioSource::setCuePosition(double seconds)
{
    // Seek transport and set pending flush flag.
    // The resampler will be flushed on the next audio callback.
    // This ensures sample-accurate cue positioning:
    // 1. Transport seeks to position (BufferingAudioSource begins filling)
    // 2. On next getNextAudioBlock, resampler is flushed first
    // 3. Audio is rendered from exact seeked position
    // This matches how quantized launch achieves sample-accurate positioning.
    transportSource.setPosition(seconds);
    pendingResamplerFlush.store(true, std::memory_order_release);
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
void DeckAudioSource::setSyncedPlaybackRate(double rate)
{
    syncedPlaybackRate.store(rate, std::memory_order_relaxed);
}

double DeckAudioSource::getSyncedPlaybackRate() const
{
    return syncedPlaybackRate.load(std::memory_order_relaxed);
}

double DeckAudioSource::getEffectivePlaybackRate() const
{
    double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);
    double manualRate = playbackRate.load(std::memory_order_relaxed);
    // When syncRate > 0.0, sync is active and controls tempo
    return (syncRate > 0.0) ? syncRate : manualRate;
}

//==============================================================================
void DeckAudioSource::prepareToPlay(int samplesPerBlockExpected, double sampleRate)
{
    // Prepare the resampler for double speed so it never has to grow its buffer on the
    // audio thread. This also prepares the transport, but at the scaled sample rate, so
    // the transport must be prepared again afterwards at the real one.
    resamplingSource.setResamplingRatio(2.0);
    resamplingSource.prepareToPlay(samplesPerBlockExpected, sampleRate);
    transportSource.prepareToPlay(samplesPerBlockExpected * 2, sampleRate);
    isPrepared = true;
}

void DeckAudioSource::releaseResources()
{
    isPrepared = false;
    resamplingSource.releaseResources();  // also releases the transport
}

void DeckAudioSource::getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill)
{
    // CRITICAL: This runs on the audio thread
    // - NO memory allocation
    // - NO mutex/lock acquisition
    // - NO file I/O

    if (! isPrepared)
    {
        // Audio device not ready - output silence
        bufferToFill.clearActiveBufferRegion();
        return;
    }

    // Check for pending resampler flush (from cue jump)
    // This ensures sample-accurate positioning after cue seek.
    // The flush must happen on audio thread AFTER transport is positioned
    // to clear any stale data in the resampler's internal buffers.
    if (pendingResamplerFlush.exchange(false, std::memory_order_acquire))
    {
        resamplingSource.flushBuffers();
    }

    // Read current playback rates (lock-free atomic reads)
    double manualRate = playbackRate.load(std::memory_order_relaxed);
    double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);

    // Calculate effective rate: sync overrides manual when active
    // When syncRate > 0.0, sync is enabled and controls tempo
    // When syncRate == 0.0, sync is disabled, use manual pitch fader
    double effectiveRate = (syncRate > 0.0) ? syncRate : manualRate;

    // Apply playback rate to resampling source
    // This affects pitch and speed together (no time stretching)
    resamplingSource.setResamplingRatio(effectiveRate);

    // Get audio from the resampling source (which wraps transport source)
    resamplingSource.getNextAudioBlock(bufferToFill);
}

//==============================================================================
void DeckAudioSource::getNextAudioBlockFrom(juce::AudioBuffer<float>& buffer,
                                            int startSampleInBuffer,
                                            int numSamplesToRender,
                                            int64_t sourcePositionSamples)
{
    // CRITICAL: This runs on the audio thread - no allocation, no locks

    if (! isPrepared)
    {
        // Audio device not ready - clear the specified region
        buffer.clear(startSampleInBuffer, numSamplesToRender);
        return;
    }

    // Set position to the requested source sample
    // Convert from samples to seconds for setPosition
    double positionSeconds = static_cast<double>(sourcePositionSamples) / fileSampleRate;
    transportSource.setPosition(positionSeconds);

    // CRITICAL: Flush resampler buffers after seek to avoid phase offset
    // The ResamplingAudioSource maintains internal buffers and state (bufferPos,
    // sampsInBuffer, subSampleOffset). After a seek, these contain stale data
    // from the old position. Without flushing, the first samples output would
    // be from the old position, causing phase/comb filtering with synced decks.
    resamplingSource.flushBuffers();

    // Apply current playback rate
    double manualRate = playbackRate.load(std::memory_order_relaxed);
    double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);
    double effectiveRate = (syncRate > 0.0) ? syncRate : manualRate;
    resamplingSource.setResamplingRatio(effectiveRate);

    // Create AudioSourceChannelInfo for the sub-buffer region
    juce::AudioSourceChannelInfo info;
    info.buffer = &buffer;
    info.startSample = startSampleInBuffer;
    info.numSamples = numSamplesToRender;

    // Get audio from resampling source (transport will stream from new position)
    resamplingSource.getNextAudioBlock(info);
}

//==============================================================================
void DeckAudioSource::getNextAudioBlockFromCurrentPosition(juce::AudioBuffer<float>& buffer,
                                                           int startSampleInBuffer,
                                                           int numSamplesToRender)
{
    // CRITICAL: This runs on the audio thread - no allocation, no locks
    //
    // This method is used when the slave deck was PRE-SEEKED from the UI thread.
    // The transport was seeked but NOT started, and the outer resampler was NOT flushed.
    // This allows the BufferingAudioSource time to fill its buffer asynchronously.
    //
    // Now we:
    // 1. Start the transport (so it returns real audio, not silence)
    // 2. Flush the outer resampler (so it doesn't have stale data)
    // 3. Render audio from the seeked position

    if (! isPrepared)
    {
        // Audio device not ready - clear the specified region
        buffer.clear(startSampleInBuffer, numSamplesToRender);
        return;
    }

    // Start the transport BEFORE flushing resampler
    // This ensures the resampler will fill with real audio, not silence
    transportSource.start();

    // Flush resampler buffers to clear any stale data from stopped state
    resamplingSource.flushBuffers();

    // Apply current playback rate
    double manualRate = playbackRate.load(std::memory_order_relaxed);
    double syncRate = syncedPlaybackRate.load(std::memory_order_relaxed);
    double effectiveRate = (syncRate > 0.0) ? syncRate : manualRate;
    resamplingSource.setResamplingRatio(effectiveRate);

    // Create AudioSourceChannelInfo for the sub-buffer region
    juce::AudioSourceChannelInfo info;
    info.buffer = &buffer;
    info.startSample = startSampleInBuffer;
    info.numSamples = numSamplesToRender;

    // Get audio from resampling source (transport streams from current position)
    resamplingSource.getNextAudioBlock(info);
}
