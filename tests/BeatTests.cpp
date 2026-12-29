#include "TestAudio.h"
#include "../src/audio/BpmDetector.h"
#include "../src/audio/SyncManager.h"

struct BeatTests : juce::UnitTest
{
    BeatTests() : juce::UnitTest ("Beats") {}

    void runTest() override
    {
        juce::TemporaryFile temp;
        auto dir = temp.getFile().getSiblingFile ("fk2-beat-tests-" + juce::Uuid().toString());
        dir.createDirectory();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        for (double bpm : { 138.0, 142.0, 145.5, 148.0 })
        {
            for (double first : { 0.0, 0.1, 0.3 })
            {
                beginTest ("detects " + juce::String (bpm) + " BPM starting at " + juce::String (first));
                auto f = testaudio::writeClickTrack (dir, "t.wav", bpm, first, 60.0);
                std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
                auto result = fk2::BpmDetector().analyze (r.get());
                logMessage ("  bpm " + juce::String (result.bpm, 3) + " first " + juce::String (result.firstBeatTime, 4));
                expectWithinAbsoluteError (result.bpm, bpm, 0.01);
                expectWithinAbsoluteError (result.firstBeatTime, first, 0.010);
            }
        }

        for (double bpm : { 138.0, 142.0, 145.23, 148.0 })
        {
            beginTest ("psytrance with a 30 s beatless intro at " + juce::String (bpm));
            auto f = testaudio::writePsyTrack (dir, "psy.wav", bpm, 0.137, 30.0, 150.0);
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
            const auto began = juce::Time::getMillisecondCounterHiRes();
            auto result = fk2::BpmDetector().analyze (r.get());
            const double period = 60.0 / bpm;
            const double error = std::remainder (result.firstBeatTime - 0.137, period);
            logMessage ("  bpm " + juce::String (result.bpm, 3) + ", grid off by " + juce::String (error * 1000.0, 2)
                        + " ms, confidence " + juce::String (result.confidence, 2) + ", took "
                        + juce::String (juce::Time::getMillisecondCounterHiRes() - began, 0) + " ms");
            expectWithinAbsoluteError (result.bpm, bpm, 0.011);
            expectLessThan (std::abs (error), 0.010);
        }

        beginTest ("silence and very short files are harmless");
        {
            auto f = testaudio::writeClickTrack (dir, "short.wav", 140.0, 0.0, 0.05);
            std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
            fk2::BpmDetector().analyze (r.get());
            f = testaudio::writeClickTrack (dir, "silent.wav", 140.0, 99.0, 5.0);
            r.reset (formats.createReaderFor (f));
            expectEquals (fk2::BpmDetector().analyze (r.get()).bpm, 0.0);
        }

        fk2::BeatGrid grid (120.0, 0.0, 0);  // a beat every 0.5 s, a bar every 2 s
        fk2::SyncManager sync;
        sync.setBeatGrid (fk2::DeckIndex::A, &grid);
        sync.setMasterDeck (fk2::DeckIndex::A);

        beginTest ("next beat never skips a beat");
        expectWithinAbsoluteError (sync.getNextMasterBeat (0.1), 0.5, 1e-9);
        expectWithinAbsoluteError (sync.getNextMasterBeat (0.4), 0.5, 1e-9);

        beginTest ("next downbeat never skips a bar");
        expectWithinAbsoluteError (sync.getNextMasterDownbeat (1.6), 2.0, 1e-9);
        expectWithinAbsoluteError (sync.getNextMasterDownbeat (1.9), 2.0, 1e-9);

        dir.deleteRecursively();
    }
};
static BeatTests beatTests;
