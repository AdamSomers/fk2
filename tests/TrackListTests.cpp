#include "TestAudio.h"
#include "../src/ui/TrackListModel.h"

struct TrackListTests : juce::UnitTest
{
    TrackListTests() : juce::UnitTest ("TrackList") {}

    static bool waitUntilDone (TrackListModel& list)
    {
        for (int i = 0; i < 1000; ++i)
        {
            list.deliverAnalysisResults();
            bool busy = false;
            for (auto& t : list.getTracks()) busy = busy || t.isAnalyzing;
            if (! busy) return true;
            juce::Thread::sleep (10);
        }
        return false;
    }

    void runTest() override
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk2-list-" + juce::Uuid().toString());
        dir.createDirectory();
        const double bpms[] = { 138.0, 142.0, 145.0, 148.0 };
        for (double bpm : bpms)
            testaudio::writeClickTrack (dir, juce::String (bpm, 0) + ".wav", bpm, 0.2, 60.0);
        auto track = [&] (double bpm) { return dir.getChildFile (juce::String (bpm, 0) + ".wav"); };
        auto sidecar = [&] (double bpm) { return fk2::TrackMetadata::getSidecarPath (track (bpm)); };

        beginTest ("a missing track stays in the list");
        {
            TrackListModel list;
            list.addTrack (dir.getChildFile ("unplugged.wav"));
            expectEquals (list.getNumRows(), 1);
            expect (list.getTrack (0)->isMissing && ! list.getTrack (0)->isAnalyzing);
        }

        beginTest ("closing or clearing in the middle of analysis is safe");
        for (int i = 0; i < 20; ++i)
        {
            TrackListModel list;
            list.addTracksFromDirectory (dir);
            juce::Thread::sleep (i);
            if (i % 2) list.clear();
        }
        for (double bpm : bpms) expect (! sidecar (bpm).existsAsFile());

        beginTest ("a removed track is not analysed");
        {
            TrackListModel list;
            list.addTracksFromDirectory (dir);
            const auto removed = list.getTrack (0)->file;
            list.removeTrack (0);
            expect (waitUntilDone (list));
            expect (! fk2::TrackMetadata::getSidecarPath (removed).existsAsFile());
            expectEquals (list.getNumRows(), 3);
        }
        for (double bpm : bpms) sidecar (bpm).deleteFile();

        beginTest ("every added track gets its BPM and sidecar");
        {
            TrackListModel list;
            list.addTracksFromDirectory (dir);
            for (auto& t : list.getTracks()) expect (t.isAnalyzing);
            expect (waitUntilDone (list));
            for (auto& t : list.getTracks())
                expectWithinAbsoluteError (t.bpm, t.filename.getDoubleValue(), 0.01);
            for (double bpm : bpms)
                expectWithinAbsoluteError (fk2::TrackMetadata::loadFromFile (sidecar (bpm)).bpm, bpm, 0.01);
        }

        beginTest ("analysed tracks are not queued again");
        {
            TrackListModel list;
            list.addTrack (track (138.0));
            expect (! list.getTrack (0)->isAnalyzing);
        }

        beginTest ("a hand edit made during analysis wins, and an old cue point survives");
        {
            sidecar (138.0).deleteFile();
            sidecar (142.0).replaceWithText (R"({"version":2,"bpm":113.5,"cuePoint":7.25})");
            TrackListModel list;
            list.addTrack (track (138.0));
            list.addTrack (track (142.0));
            fk2::TrackMetadata edited;
            edited.bpm = 69.0;
            edited.bpmUserEdited = true;
            edited.saveToFile (sidecar (138.0));
            expect (waitUntilDone (list));
            expectEquals (list.getTrack (0)->bpm, 69.0);
            expectEquals (fk2::TrackMetadata::loadFromFile (sidecar (138.0)).bpm, 69.0);
            expectEquals (list.getTrack (1)->bpm, 142.0);
            expectEquals (fk2::TrackMetadata::loadFromFile (sidecar (142.0)).cuePoint, 7.25);
        }

        dir.deleteRecursively();
    }
};
static TrackListTests trackListTests;
