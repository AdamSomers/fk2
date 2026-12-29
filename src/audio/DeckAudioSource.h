#pragma once

#include <JuceHeader.h>
#include <atomic>

//==============================================================================
/**
 * DeckAudioSource - Lock-free audio source for a single deck
 *
 * Implements the JUCE AudioSource chain pattern:
 * AudioFormatReaderSource -> ResamplingAudioSource -> AudioTransportSource
 *
 * All UI/audio thread communication uses std::atomic for lock-free operation.
 * The TimeSliceThread handles background disk streaming.
 */
class DeckAudioSource : public juce::AudioSource
{
public:
    //==============================================================================
    DeckAudioSource();
    ~DeckAudioSource() override;

    //==============================================================================
    // File loading - call from message thread only
    bool loadFile(const juce::File& file);

    //==============================================================================
    // Transport controls - call from message thread only
    void play();
    void pause();
    void stop();

    //==============================================================================
    // Position control
    void setPosition(double seconds);
    void setPositionAndFlush(double seconds);  // Seek and flush resampler (for sync launch)
    void setPositionForLaunch(double seconds); // Seek only (for pre-seek before quantized launch)
    void setCuePosition(double seconds);       // Set cue position - flushes on next audio block for accuracy
    double getPosition() const;
    double getLength() const;
    bool isPlaying() const;

    //==============================================================================
    // Playback rate - lock-free via std::atomic
    // Rate 1.0 = normal, > 1.0 = faster/higher pitch, < 1.0 = slower/lower pitch
    void setPlaybackRate(double rate);
    double getPlaybackRate() const;

    //==============================================================================
    // Sync-controlled playback rate - set by SyncManager when sync is enabled
    // When syncedPlaybackRate > 0.0, it overrides manual playback rate
    void setSyncedPlaybackRate(double rate);
    double getSyncedPlaybackRate() const;

    // Get the effective playback rate actually being used (synced or manual)
    double getEffectivePlaybackRate() const;

    //==============================================================================
    // File info
    double getFileSampleRate() const { return fileSampleRate; }
    juce::int64 getFileLengthInSamples() const { return fileLengthInSamples; }
    bool hasFileLoaded() const { return readerSource != nullptr; }

    // Access to format manager for WaveformView initialization
    juce::AudioFormatManager& getFormatManager() { return formatManager; }

    //==============================================================================
    // AudioSource interface
    void prepareToPlay(int samplesPerBlockExpected, double sampleRate) override;
    void releaseResources() override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo& bufferToFill) override;

    //==============================================================================
    // Sub-buffer rendering for sample-accurate quantized launch
    /**
     * Render audio starting from sourcePositionSamples into output buffer at startSampleInBuffer.
     * Used for sample-accurate quantized launch - renders slave audio starting mid-buffer.
     *
     * @param buffer The output buffer to write into
     * @param startSampleInBuffer Where in the output buffer to start writing (0-based offset)
     * @param numSamplesToRender Number of samples to render
     * @param sourcePositionSamples Where in the source file to start reading (sample position)
     */
    void getNextAudioBlockFrom(juce::AudioBuffer<float>& buffer,
                               int startSampleInBuffer,
                               int numSamplesToRender,
                               int64_t sourcePositionSamples);

    /**
     * Render audio from CURRENT position into output buffer at startSampleInBuffer.
     * Used when slave was pre-seeked from UI thread - avoids audio thread seek which causes
     * BufferingAudioSource cache miss and phase offset.
     *
     * @param buffer The output buffer to write into
     * @param startSampleInBuffer Where in the output buffer to start writing (0-based offset)
     * @param numSamplesToRender Number of samples to render
     */
    void getNextAudioBlockFromCurrentPosition(juce::AudioBuffer<float>& buffer,
                                              int startSampleInBuffer,
                                              int numSamplesToRender);

private:
    //==============================================================================
    juce::AudioFormatManager formatManager;
    juce::TimeSliceThread readAheadThread { "deck-read-ahead" };
    juce::AudioTransportSource transportSource;
    std::unique_ptr<juce::AudioFormatReaderSource> readerSource;
    
    // Lives as long as the deck. Loading a track only swaps the transport's source,
    // which JUCE does under its own lock, so the audio thread never sees a freed object.
    juce::ResamplingAudioSource resamplingSource { &transportSource, false, 2 };
    std::atomic<bool> isPrepared { false };

    // Lock-free playback rate (manual pitch fader)
    std::atomic<double> playbackRate { 1.0 };

    // Lock-free synced playback rate (set by SyncManager)
    // When != 1.0, overrides manual playbackRate
    std::atomic<double> syncedPlaybackRate { 1.0 };

    // Pending flush flag - set after cue seek, cleared after first audio block
    // Ensures resampler is flushed on audio thread for sample-accurate cue positioning
    std::atomic<bool> pendingResamplerFlush { false };

    // File metadata
    std::atomic<double> fileSampleRate { 44100.0 };
    juce::int64 fileLengthInSamples = 0;

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeckAudioSource)
};
