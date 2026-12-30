#include "TestAudio.h"
#include "../src/audio/AudioEngine.h"
#include "../src/ui/DeckComponent.h"

/** Two real decks driven by hand: deck A plays only on the left, deck B only on the right. */
struct SyncTests : juce::UnitTest
{
    // Run once plain and once with the morph on, which renders the decks ahead
    SyncTests (const juce::String& name, const char* effectName) : juce::UnitTest (name) { effect = effectName; }
    const char* effect;

    static constexpr int blockSize = 512;
    static constexpr double sampleRate = 44100.0;

    struct Rig
    {
        AudioEngine engine;
        DeckComponent a { &engine.getDeckA(), &engine, DeckId::A };
        DeckComponent b { &engine.getDeckB(), &engine, DeckId::B };
        explicit Rig (const char* morph) { engine.getMixerParams().setMorphEffect (engine.getMorph().indexOf (morph)); engine.prepareToPlay (blockSize, sampleRate); }
        ~Rig() { engine.releaseResources(); }

        juce::AudioBuffer<float> render (double seconds)
        {
            const int blocks = (int) std::ceil (seconds * sampleRate / blockSize);
            juce::AudioBuffer<float> out (2, blocks * blockSize);
            for (int i = 0; i < blocks; ++i)
            {
                engine.getNextAudioBlock ({ &out, i * blockSize, blockSize });
                juce::Thread::sleep (3);  // about 4x real time: faster than this starves the disk read-ahead
            }
            return out;
        }
        void toggle (DeckComponent& d) { d.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)); }
    };

    /** Largest distance from any B click to its closest A click, in ms. */
    double worstOffsetMs (const juce::AudioBuffer<float>& audio)
    {
        auto ca = testaudio::findClicks (audio, 0), cb = testaudio::findClicks (audio, 1);
        expect (ca.size() > 4 && cb.size() > 4, "both decks should be audible");
        double worst = 0;
        juce::String trace;
        for (int x : cb)
        {
            if (ca.empty() || x < ca.front() || x > ca.back()) continue;
            int best = 1 << 30;
            for (int y : ca) best = juce::jmin (best, std::abs (x - y));
            worst = juce::jmax (worst, best * 1000.0 / sampleRate);
            trace << best << " ";
        }
        logMessage ("  A clicks " + juce::String ((int) ca.size()) + ", B clicks " + juce::String ((int) cb.size())
                    + ", offsets in samples: " + trace);
        return worst;
    }

    void runTest() override
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk2-sync-" + juce::Uuid().toString());
        dir.createDirectory();
        auto fa = testaudio::writeClickTrack (dir, "a.wav", 140.0, 0.3, 90.0, testaudio::Channel::left);
        auto fb = testaudio::writeClickTrack (dir, "b.wav", 145.0, 0.5, 90.0, testaudio::Channel::right);
        testaudio::writeSidecar (fa, 140.0, 0.3);
        testaudio::writeSidecar (fb, 145.0, 0.5);

        for (double wait : { 3.03, 3.13, 3.30, 3.42 })
        {
            beginTest ("synced launch lands on the beat, play pressed at " + juce::String (wait));
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.b.loadTrack (fb);
            auto& s = rig.engine.getSyncManager();
            s.setMasterDeck (fk2::DeckIndex::A);
            s.setSyncEnabled (fk2::DeckIndex::B, true);
            rig.engine.getDeckB().setPosition (0.5);  // cued on its first kick
            rig.toggle (rig.a);
            rig.render (wait);
            rig.toggle (rig.b);
            auto out = rig.render (wait < 3.1 ? 16.0 : 5.0);
            auto cb = testaudio::findClicks (out, 1);
            const auto worst = worstOffsetMs (out);
            logMessage ("  worst offset " + juce::String (worst, 3) + " ms; first B click after "
                        + juce::String (cb.empty() ? -1.0 : cb[0] / sampleRate, 3) + " s");
            expectLessThan (worst, 1.0);
            if (! cb.empty()) expectLessThan (cb[0] / sampleRate, 60.0 / 140.0 + 0.01, "should start on the very next beat");
        }

        beginTest ("turning sync on while both decks play lines the beats up");
        {
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.b.loadTrack (fb);
            rig.engine.getSyncManager().setMasterDeck (fk2::DeckIndex::A);
            rig.toggle (rig.a);
            rig.render (2.0);
            rig.toggle (rig.b);
            rig.render (1.0);
            rig.engine.setSyncEnabled (fk2::DeckIndex::B, true);
            rig.render (1.0);
            const auto worst = worstOffsetMs (rig.render (5.0));
            logMessage ("  worst offset " + juce::String (worst, 3) + " ms");
            expectLessThan (worst, 2.0);
        }

        beginTest ("bar-mode launch against a pitched master lands on the downbeat");
        {
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.b.loadTrack (fb);
            auto& s = rig.engine.getSyncManager();
            s.setMasterDeck (fk2::DeckIndex::A);
            s.setSyncEnabled (fk2::DeckIndex::B, true);
            s.setSyncToDownbeat (true);
            rig.engine.getDeckA().setPlaybackRate (1.0371);
            rig.toggle (rig.a);
            rig.render (3.0);
            rig.toggle (rig.b);
            auto out = rig.render (8.0);
            const auto worst = worstOffsetMs (out);
            logMessage ("  worst offset " + juce::String (worst, 3) + " ms");
            expectLessThan (worst, 0.5);
        }

        beginTest ("handing over master keeps the tempo");
        {
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.b.loadTrack (fb);
            rig.engine.getSyncManager().setMasterDeck (fk2::DeckIndex::A);
            rig.engine.getSyncManager().setSyncEnabled (fk2::DeckIndex::A, true);
            rig.engine.getSyncManager().setSyncEnabled (fk2::DeckIndex::B, true);
            rig.render (0.1);
            rig.engine.setMasterDeck (fk2::DeckIndex::B);
            rig.render (0.1);
            expectWithinAbsoluteError (rig.engine.getDeckB().getEffectivePlaybackRate(), 140.0 / 145.0, 1e-9);
            expectWithinAbsoluteError (rig.engine.getDeckA().getEffectivePlaybackRate(), 1.0, 1e-9);
        }

        beginTest ("turning sync off keeps the current tempo");
        {
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.b.loadTrack (fb);
            auto& s = rig.engine.getSyncManager();
            s.setMasterDeck (fk2::DeckIndex::A);
            s.setSyncEnabled (fk2::DeckIndex::B, true);
            rig.toggle (rig.a);
            rig.render (0.2);
            const auto before = rig.engine.getDeckB().getEffectivePlaybackRate();
            rig.engine.setSyncEnabled (fk2::DeckIndex::B, false);
            rig.render (0.2);
            const auto after = rig.engine.getDeckB().getEffectivePlaybackRate();
            logMessage ("  rate " + juce::String (before, 4) + " -> " + juce::String (after, 4));
            expectWithinAbsoluteError (after, before, 1e-6);
        }

        beginTest ("a corrupt file does not take the app down");
        {
            Rig rig { effect };
            rig.a.loadTrack (fa);
            rig.engine.getSyncManager().setMasterDeck (fk2::DeckIndex::A);
            rig.engine.getSyncManager().setSyncEnabled (fk2::DeckIndex::B, true);
            rig.b.loadTrack (fb);
            rig.toggle (rig.a);
            auto bad = dir.getChildFile ("bad.wav");
            bad.replaceWithText ("this is not audio");
            rig.a.loadTrack (bad);
            rig.render (0.2);
            expect (rig.a.getCurrentFile() == fa, "the good track should stay loaded");
        }

        beginTest ("loading over and over while audio runs");
        {
            Rig rig { effect };
            rig.engine.getSyncManager().setMasterDeck (fk2::DeckIndex::A);
            rig.engine.getSyncManager().setSyncEnabled (fk2::DeckIndex::B, true);
            std::atomic<bool> stop { false };
            std::thread audio ([&]
            {
                juce::AudioBuffer<float> out (2, blockSize);
                for (int i = 0; ! stop; ++i)
                {
                    if (juce::String (effect) != "Fade") rig.engine.getMixerParams().setMorphEffect (i / 50 % rig.engine.getMorph().getNumEffects());
                    rig.engine.getNextAudioBlock ({ &out, 0, blockSize });
                }
            });
            for (int i = 0; i < 300; ++i)
            {
                rig.a.loadTrack (i % 2 ? fa : fb);
                rig.b.loadTrack (i % 2 ? fb : fa);
                if (i % 3 == 0) { rig.toggle (rig.a); rig.toggle (rig.b); }
            }
            stop = true;
            audio.join();
            expect (true);
        }

        dir.deleteRecursively();
    }
};
static SyncTests syncTests ("Sync", "Fade");
static SyncTests timingTests ("Timing", "Shape");
