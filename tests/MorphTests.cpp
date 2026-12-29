#include "TestAudio.h"
#include "../src/audio/AudioEngine.h"
#include "../src/ui/MixerComponent.h"

/** The morph on its own and inside the engine. */
struct MorphTests : juce::UnitTest
{
    MorphTests() : juce::UnitTest ("Morph") {}

    static constexpr double sr = 44100.0;
    using Buffer = juce::AudioBuffer<float>;

    static Buffer load (const juce::File& f)
    {
        juce::AudioFormatManager m; m.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (m.createReaderFor (f));
        Buffer b (2, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        return b;
    }

    static Buffer tone (double hz, double seconds, double amp = 0.3)
    {
        Buffer b (2, (int) (seconds * sr));
        for (int i = 0; i < b.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) (amp * std::sin (juce::MathConstants<double>::twoPi * hz * i / sr)));
        return b;
    }

    struct Parts { Buffer a, b; };

    /** Runs both decks through in odd-sized blocks and takes the latency off. */
    static Parts run (Buffer a, Buffer b, MorphMode mode, std::function<float (int)> position, bool aOn = true, bool bOn = true)
    {
        MorphProcessor m; m.prepare (sr);
        const int n = juce::jmin (a.getNumSamples(), b.getNumSamples());
        for (int at = 0, size = 1; at < n; at += size, size = size % 700 + 37)
        {
            const int len = juce::jmin (size, n - at);
            Buffer va (a.getArrayOfWritePointers(), 2, at, len), vb (b.getArrayOfWritePointers(), 2, at, len);
            m.process (va, vb, len, mode, position (at), aOn, bOn);
        }
        const int L = m.getLatency();
        Parts p { Buffer (2, n - L), Buffer (2, n - L) };
        for (int ch = 0; ch < 2; ++ch)
        {
            p.a.copyFrom (ch, 0, a, ch, L, n - L);
            p.b.copyFrom (ch, 0, b, ch, L, n - L);
        }
        return p;
    }

    static Buffer mix (const Parts& p, std::function<float (int)> position)
    {
        Buffer out (2, p.a.getNumSamples());
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            const float t = position (i) * juce::MathConstants<float>::halfPi;
            for (int ch = 0; ch < 2; ++ch)
                out.setSample (ch, i, std::cos (t) * p.a.getSample (ch, i) + std::sin (t) * p.b.getSample (ch, i));
        }
        return out;
    }

    static double worstDifference (const Buffer& x, const Buffer& y, int from = 0)
    {
        double worst = 0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < juce::jmin (x.getNumSamples(), y.getNumSamples()); ++i)
                worst = juce::jmax (worst, (double) std::abs (x.getSample (ch, i) - y.getSample (ch, i)));
        return worst;
    }

    /** Level of one frequency, by correlation. */
    static double levelAt (const Buffer& b, double hz, int from)
    {
        double re = 0, im = 0; const int n = b.getNumSamples() - from;
        for (int i = 0; i < n; ++i)
        {
            const double w = juce::MathConstants<double>::twoPi * hz * i / sr, hann = 1 - std::cos (juce::MathConstants<double>::twoPi * i / n);
            re += hann * b.getSample (0, from + i) * std::cos (w); im += hann * b.getSample (0, from + i) * std::sin (w);
        }
        return 2 * std::hypot (re, im) / n;
    }

    static double db (double x) { return 20 * std::log10 (x + 1e-9); }

    void runTest() override
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fk2-morph-" + juce::Uuid().toString());
        dir.createDirectory();
        const auto psy = load (testaudio::writePsyTrack (dir, "psy.wav", 145.0, 0.0, 0.0, 12.0));
        const auto pad = [] { auto x = tone (440, 12), y = tone (1330, 12, 0.1); for (int c = 0; c < 2; ++c) x.addFrom (c, 0, y, c, 0, x.getNumSamples()); return x; }();
        // A held chord with overtones over soft noise: closer to a real breakdown than bare sines
        const auto chord = []
        {
            Buffer x (2, (int) (12 * sr)); x.clear();
            juce::Random r (3);
            for (double root : { 110.0, 220.0, 261.6, 329.6 })
                for (int h = 1; h <= 20; ++h)
                {
                    const auto y = tone (root * h * (1 + 0.0007 * h), 12, 0.12 / h);
                    for (int c = 0; c < 2; ++c) x.addFrom (c, 0, y, c, 0, x.getNumSamples());
                }
            for (int i = 0; i < x.getNumSamples(); ++i) { const float n = 0.02f * (r.nextFloat() * 2 - 1); x.addSample (0, i, n); x.addSample (1, i, n); }
            return x;
        }();
        const MorphMode modes[] = { MorphMode::fade, MorphMode::shape, MorphMode::glide };

        for (auto mode : modes)
        {
            const auto name = juce::String ((int) mode);
            beginTest ("the audible deck is untouched at each end, mode " + name);
            const auto atA = run (psy, pad, mode, [] (int) { return 0.0f; });
            const auto atB = run (psy, pad, mode, [] (int) { return 1.0f; });
            logMessage ("  worst error " + juce::String (worstDifference (atA.a, psy), 7) + " / " + juce::String (worstDifference (atB.b, pad), 7));
            expectLessThan (worstDifference (atA.a, psy), 1e-4);
            expectLessThan (worstDifference (atB.b, pad), 1e-4);

            beginTest ("coming back to an end settles to the untouched deck, mode " + name);
            const auto back = run (psy, pad, mode, [] (int i) { return juce::jmax (0.0f, 0.5f - (float) i / (float) (sr * 4)); });
            expectLessThan (worstDifference (back.a, psy, (int) (sr * 5)), 1e-3);

            beginTest ("a silent or muted deck leaves the other alone, mode " + name);
            Buffer silence (2, psy.getNumSamples()); silence.clear();
            expectLessThan (worstDifference (run (psy, silence, mode, [] (int) { return 0.5f; }).a, psy), 1e-4);
            expectLessThan (worstDifference (run (psy, pad, mode, [] (int) { return 0.5f; }, true, false).a, psy), 1e-4);

            beginTest ("level holds through the middle, mode " + name);
            const auto middle = [] (int) { return 0.5f; };
            const int from = (int) sr;
            const auto morphed = mix (run (psy, chord, mode, middle), middle), faded = mix ({ psy, chord }, middle);
            const double change = db (morphed.getRMSLevel (0, from, morphed.getNumSamples() - from)) - db (faded.getRMSLevel (0, from, morphed.getNumSamples() - from));
            logMessage ("  level against a plain fade " + juce::String (change, 2) + " dB, peak " + juce::String (morphed.getMagnitude (from, morphed.getNumSamples() - from), 2)
                        + " vs " + juce::String (faded.getMagnitude (from, morphed.getNumSamples() - from), 2));
            expectLessThan (std::abs (change), 2.0);
        }

        beginTest ("Shape puts the beat of one deck into the other");
        {
            const auto p = run (chord, psy, MorphMode::shape, [] (int) { return 0.5f; });
            const auto swing = [&] (const Buffer& b)
            {
                float lo = 1e9f, hi = 0;
                for (int at = (int) sr * 2; at < (int) sr * 8; at += 1024) { const auto r = b.getRMSLevel (0, at, 1024); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); }
                return db (hi) - db (lo);
            };
            logMessage ("  steady chord moves by " + juce::String (swing (chord), 1) + " dB before, " + juce::String (swing (p.a), 1) + " dB after");
            expectGreaterThan (swing (p.a), 4.0);
        }

        beginTest ("Glide moves both decks' tones to the pitch in between");
        {
            const double lo = 800, hi = 1000, between = std::sqrt (lo * hi);
            const auto middle = [] (int) { return 0.5f; };
            const auto p = run (tone (lo, 6), tone (hi, 6), MorphMode::glide, middle);
            const int from = (int) sr * 2;
            double bestA = 0, bestB = 0, hzA = 0, hzB = 0;
            for (double hz = 750; hz < 1050; hz += 0.5)
            {
                if (const auto l = levelAt (p.a, hz, from); l > bestA) { bestA = l; hzA = hz; }
                if (const auto l = levelAt (p.b, hz, from); l > bestB) { bestB = l; hzB = hz; }
            }
            logMessage ("  A at " + juce::String (hzA) + " Hz (" + juce::String (db (bestA / 0.3), 1) + " dB), B at " + juce::String (hzB)
                        + " Hz (" + juce::String (db (bestB / 0.3), 1) + " dB), expected " + juce::String (between, 1));
            expectWithinAbsoluteError (hzA, between, 12.0);
            expectWithinAbsoluteError (hzB, between, 12.0);
            expectGreaterThan (db (bestA / 0.3), -3.0);
        }

        beginTest ("bad samples and wild control changes never leave bad output");
        {
            juce::Random r (7);
            Buffer bad = psy, noise = pad;
            for (int i = 0; i < 4000; ++i)
            {
                const float junk[] = { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -1e30f, 1e-40f };
                bad.setSample (r.nextInt (2), r.nextInt (bad.getNumSamples() / 2), junk[r.nextInt (4)]);
            }
            for (double rate : { 8000.0, 44100.0, 96000.0, 192000.0 })
            {
                MorphProcessor m; m.prepare (rate);
                Buffer a = bad, b = noise;
                for (int at = 0; at + 512 <= a.getNumSamples(); at += 512)
                {
                    Buffer va (a.getArrayOfWritePointers(), 2, at, 512), vb (b.getArrayOfWritePointers(), 2, at, 512);
                    m.process (va, vb, 512, modes[r.nextInt (3)], r.nextFloat(), r.nextInt (5) > 0, r.nextInt (5) > 0);
                }
                bool finite = true; float peak = 0;
                for (auto* x : { &a, &b })
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < x->getNumSamples(); ++i) { const auto v = x->getSample (c, i); finite = finite && std::isfinite (v); if (i > x->getNumSamples() * 3 / 4) peak = juce::jmax (peak, std::abs (v)); }
                expect (finite);
                expectLessThan (peak, 8.0f);
            }
        }

        beginTest ("fast enough for the audio thread");
        for (double rate : { 44100.0, 96000.0, 192000.0 })
            for (auto mode : { MorphMode::shape, MorphMode::glide })
            {
                MorphProcessor m; m.prepare (rate);
                Buffer a = psy, b = pad;
                double worst = 0; const auto start = juce::Time::getMillisecondCounterHiRes();
                int blocks = 0;
                for (int at = 0; at + 128 <= a.getNumSamples(); at += 128, ++blocks)
                {
                    Buffer va (a.getArrayOfWritePointers(), 2, at, 128), vb (b.getArrayOfWritePointers(), 2, at, 128);
                    const auto t = juce::Time::getMillisecondCounterHiRes();
                    m.process (va, vb, 128, mode, 0.5f, true, true);
                    worst = juce::jmax (worst, juce::Time::getMillisecondCounterHiRes() - t);
                }
                const double load = (juce::Time::getMillisecondCounterHiRes() - start) / (blocks * 128 / rate * 1000.0);
                logMessage ("  " + juce::String (rate) + " Hz mode " + juce::String ((int) mode) + ": " + juce::String (load * 100, 1)
                            + "% of one core, worst 128-sample block " + juce::String (worst, 2) + " ms of " + juce::String (128 / rate * 1000, 2));
                expectLessThan (load, 0.5);
            }

        if (const auto demo = juce::SystemStats::getEnvironmentVariable ("FK2_MORPH_DEMO", {}); demo.isNotEmpty())
        {
            // 2 s of deck A, a crossfade over 8 s, 1.5 s of deck B
            const auto sweep = [] (int i) { return juce::jlimit (0.0f, 1.0f, (float) (i / sr - 2.0) / 8.0f); };
            for (auto mode : modes)
            {
                const auto out = mix (run (chord, psy, mode, [&] (int i) { return sweep (i - 1024); }), sweep);
                auto file = juce::File (demo).getChildFile (juce::String (mode == MorphMode::fade ? "1-fade" : mode == MorphMode::shape ? "2-shape" : "3-glide") + ".wav");
                file.deleteFile();
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
                w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
            }
            AudioEngine e;
            MixerComponent mixer (&e.getMixerParams(), &e);
            mixer.setSize (240, 260);
            auto png = juce::File (demo).getChildFile ("mixer.png");
            png.deleteFile();
            juce::FileOutputStream stream (png);
            juce::PNGImageFormat().writeImageToStream (mixer.createComponentSnapshot (mixer.getLocalBounds(), true, 2.0f), stream);
        }

        engineTests (dir);
        dir.deleteRecursively();
    }

    void engineTests (const juce::File& dir)
    {
        const auto fa = testaudio::writeClickTrack (dir, "a.wav", 140.0, 0.3, 60.0, testaudio::Channel::left);
        const auto fb = testaudio::writeClickTrack (dir, "b.wav", 140.0, 0.3, 60.0, testaudio::Channel::right);
        const auto render = [] (AudioEngine& e, double seconds)
        {
            Buffer out (2, (int) (seconds * sr / 512) * 512);
            for (int at = 0; at < out.getNumSamples(); at += 512) { e.getNextAudioBlock ({ &out, at, 512 }); juce::Thread::sleep (3); }
            return out;
        };

        beginTest ("the mixer buttons choose the mode");
        {
            AudioEngine e;
            MixerComponent mixer (&e.getMixerParams(), &e);
            for (auto* child : mixer.getChildren())
                if (auto* button = dynamic_cast<juce::TextButton*> (child))
                {
                    button->setToggleState (true, juce::sendNotificationSync);
                    const auto expected = button->getButtonText() == "Fade" ? MorphMode::fade : button->getButtonText() == "Shape" ? MorphMode::shape : MorphMode::glide;
                    expect (e.getMixerParams().getMorphMode() == expected);
                }
        }

        beginTest ("switching the morph on and off mid-track doesn't shift or click");
        Buffer reference;
        for (bool morph : { false, true })
        {
            AudioEngine e; e.prepareToPlay (512, sr);
            e.getDeckA().loadFile (fa); e.getDeckB().loadFile (fb);
            juce::Thread::sleep (300);
            e.getMixerParams().setCrossfader (-1.0f);
            e.getDeckA().play();
            Buffer all (2, 0);
            for (int step = 0; step < 6; ++step)
            {
                if (morph) e.getMixerParams().setMorphMode (step % 3 == 1 ? MorphMode::shape : step % 3 == 2 ? MorphMode::glide : MorphMode::fade);
                const auto part = render (e, 1.0);
                const int at = all.getNumSamples();
                all.setSize (2, at + part.getNumSamples(), true);
                for (int c = 0; c < 2; ++c) all.copyFrom (c, at, part, c, 0, part.getNumSamples());
            }
            if (! morph) reference = all;
            else
            {
                const auto worst = worstDifference (all, reference);
                logMessage ("  worst difference from never switching " + juce::String (worst, 6));
                expectGreaterThan (reference.getMagnitude (0, reference.getNumSamples()), 0.5f);
                expectLessThan (worst, 1e-3);
            }
            e.releaseResources();
        }
    }
};
static MorphTests morphTests;
