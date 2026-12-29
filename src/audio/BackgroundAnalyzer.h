#pragma once

#include <JuceHeader.h>
#include <deque>
#include <vector>
#include "BpmDetector.h"

namespace fk2 {

/**
 * Detects BPM for a queue of files, one at a time, on a low-priority thread.
 *
 * The thread only reads audio. Results are delivered on the message thread, which is
 * also the only place sidecar files are written, so an edit made on a deck in the
 * meantime can't be overwritten.
 */
class BackgroundAnalyzer : private juce::Thread,
                           private juce::AsyncUpdater
{
public:
    BackgroundAnalyzer();
    ~BackgroundAnalyzer() override;

    void add(const juce::File& file);
    void cancel(const juce::File& file);
    void cancelAll();

    /** Called on the message thread. A bpm of 0 means no tempo was found. */
    std::function<void(const juce::File&, const BpmResult&)> onResult;

    /** Deliver finished results now instead of waiting for the message loop. */
    void deliverResults() { handleUpdateNowIfNeeded(); }

private:
    void run() override;
    void handleAsyncUpdate() override;

    juce::AudioFormatManager formats;
    juce::CriticalSection lock;  // guards everything below
    std::deque<juce::File> queue;
    juce::File current;          // cleared to abandon the file being analysed
    std::vector<std::pair<juce::File, BpmResult>> results;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BackgroundAnalyzer)
};

} // namespace fk2
