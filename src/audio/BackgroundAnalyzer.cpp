#include "BackgroundAnalyzer.h"
#include <algorithm>

namespace fk2 {

BackgroundAnalyzer::BackgroundAnalyzer() : juce::Thread("bpm-analysis")
{
    formats.registerBasicFormats();
}

BackgroundAnalyzer::~BackgroundAnalyzer()
{
    cancelAll();
    // No timeout: JUCE kills a thread that overruns one, which could take the app down.
    // Analysis checks for a stop after every second or so of audio, so this is quick.
    stopThread(-1);
    cancelPendingUpdate();
}

void BackgroundAnalyzer::add(const juce::File& file)
{
    {
        const juce::ScopedLock sl(lock);
        if (file == current || std::find(queue.begin(), queue.end(), file) != queue.end())
            return;
        queue.push_back(file);
    }

    if (!isThreadRunning())
        startThread(juce::Thread::Priority::low);
    notify();
}

void BackgroundAnalyzer::cancel(const juce::File& file)
{
    const juce::ScopedLock sl(lock);
    queue.erase(std::remove(queue.begin(), queue.end(), file), queue.end());
    results.erase(std::remove_if(results.begin(), results.end(),
                                 [&](const auto& r) { return r.first == file; }), results.end());
    if (current == file)
        current = juce::File();
}

void BackgroundAnalyzer::cancelAll()
{
    const juce::ScopedLock sl(lock);
    queue.clear();
    results.clear();
    current = juce::File();
}

void BackgroundAnalyzer::run()
{
    while (!threadShouldExit())
    {
        juce::File file;
        {
            const juce::ScopedLock sl(lock);
            if (!queue.empty())
            {
                file = queue.front();
                queue.pop_front();
                current = file;
            }
        }

        if (file == juce::File())
        {
            wait(-1);
            continue;
        }

        BpmResult result;
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader != nullptr)
        {
            result = BpmDetector().analyze(reader.get(), [this, &file]
            {
                const juce::ScopedLock sl(lock);
                return threadShouldExit() || current != file;
            });
        }

        const juce::ScopedLock sl(lock);
        if (current == file)
        {
            results.emplace_back(file, result);
            current = juce::File();
            triggerAsyncUpdate();
        }
    }
}

void BackgroundAnalyzer::handleAsyncUpdate()
{
    std::vector<std::pair<juce::File, BpmResult>> finished;
    {
        const juce::ScopedLock sl(lock);
        finished.swap(results);
    }

    for (const auto& [file, result] : finished)
        if (onResult)
            onResult(file, result);
}

} // namespace fk2
