#include "TestAudio.h"
#include "../src/audio/AudioEngine.h"
#include "../src/audio/morph/MorphEffects.h"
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

    static constexpr double bpm = 145.0;

    struct Run
    {
        juce::String effect;
        std::function<float (int)> position = [] (int) { return 0.5f; };
        bool aOn = true, bOn = true;
        float knobs[2] = { -1.0f, -1.0f };  // -1: where the effect starts
    };

    static MorphRack::Settings settingsFor (const MorphRack& m, const Run& r, int at, double rate = sr)
    {
        MorphRack::Settings s;
        s.effect = m.indexOf (r.effect);
        for (int k = 0; k < 2; ++k) s.knobs[k] = r.knobs[k] < 0 ? m.getInfo (s.effect).knobs[k].start : r.knobs[k];
        s.position = r.position (at);
        s.audible[0] = r.aOn; s.audible[1] = r.bOn;
        s.beatsPerSample = bpm / 60.0 / rate;
        s.beat = at * s.beatsPerSample;
        return s;
    }

    /** Runs both decks through in odd-sized blocks and takes the latency off. */
    static Parts run (Buffer a, Buffer b, const Run& r)
    {
        MorphRack m; m.prepare (sr);
        const int n = juce::jmin (a.getNumSamples(), b.getNumSamples());
        for (int at = 0, size = 1; at < n; at += size, size = size % 700 + 37)
        {
            const int len = juce::jmin (size, n - at);
            Buffer va (a.getArrayOfWritePointers(), 2, at, len), vb (b.getArrayOfWritePointers(), 2, at, len);
            m.process (va, vb, len, settingsFor (m, r, at));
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

    /** Plucked minor chords, one per bar, with a sixteenth arpeggio on top. */
    static Buffer music (double seconds)
    {
        Buffer b (2, (int) (seconds * sr)); b.clear();
        const double beat = 60.0 / bpm;
        const int roots[] = { 45, 41, 48, 43 }, notes[] = { 0, 3, 7, 12, 15, 19, 12, 7 };
        const auto pluck = [&] (double at, int midi, double length, double amp, double pan)
        {
            const double hz = 440.0 * std::exp2 ((midi - 69) / 12.0);
            const int start = (int) (at * sr);
            for (int i = 0; i < (int) (length * sr) && start + i < b.getNumSamples(); ++i)
            {
                const double t = i / sr; double v = 0;
                for (int h = 1; h <= 10; ++h) v += std::sin (juce::MathConstants<double>::twoPi * hz * h * t) / h * std::exp (-t * h * 1.2 / length);
                v *= amp * juce::jmin (1.0, t * 400) * juce::jmin (1.0, (length - t) * 50);
                b.addSample (0, start + i, (float) (v * (1 - pan))); b.addSample (1, start + i, (float) (v * pan));
            }
        };
        for (int bar = 0; bar * 4 * beat < seconds; ++bar)
        {
            const int root = roots[bar % 4];
            for (int n : { 0, 12, 19, root == 45 ? 15 : 16 }) pluck (bar * 4 * beat, root + n, 4 * beat, 0.08, 0.5);
            for (int s = 0; s < 16; ++s) pluck ((bar * 4 + s * 0.25) * beat, root + 24 + notes[(s * 3) % 8], 0.3, 0.12, s % 2 ? 0.3 : 0.7);
        }
        return b;
    }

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
        juce::StringArray effects;
        for (const auto& e : createMorphEffects()) effects.add (e->info.name);
        const auto middle = [] (int) { return 0.5f; };
        const int from = (int) sr;
        const auto faded = mix ({ psy, chord }, middle);

        for (const auto& name : effects)
        {
            beginTest (name + ": the audible deck is untouched at each end");
            const auto atA = run (psy, pad, { name, [] (int) { return 0.0f; } });
            const auto atB = run (psy, pad, { name, [] (int) { return 1.0f; } });
            expectLessThan (worstDifference (atA.a, psy), 1e-4);
            expectLessThan (worstDifference (atB.b, pad), 1e-4);
            const auto back = run (psy, pad, { name, [] (int i) { return juce::jmax (0.0f, 0.5f - (float) i / (float) (sr * 4)); } });
            expectLessThan (worstDifference (back.a, psy, (int) (sr * 5)), 1e-3);

            beginTest (name + ": a silent, stopped or muted deck leaves the other alone");
            Buffer silence (2, psy.getNumSamples()); silence.clear();
            expectLessThan (worstDifference (run (psy, silence, { name }).a, psy), 1e-4);
            expectLessThan (worstDifference (run (psy, pad, { name, middle, true, false }).a, psy), 1e-4);

            beginTest (name + ": changes the sound but not the level");
            juce::String levels;
            double worstLevel = 0, worstPeak = 0;
            for (auto knobs : { std::pair<float, float> { -1.0f, -1.0f }, { 0.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f }, { 1.0f, 0.0f } })
            {
                Run r { name }; r.knobs[0] = knobs.first; r.knobs[1] = knobs.second;
                const auto out = mix (run (psy, chord, r), middle);
                const int n = out.getNumSamples() - from;
                const double change = db (out.getRMSLevel (0, from, n)) - db (faded.getRMSLevel (0, from, n));
                const double peak = out.getMagnitude (from, n) / faded.getMagnitude (from, n);
                Buffer difference = out;
                for (int c = 0; c < 2; ++c) difference.addFrom (c, 0, faded, c, 0, out.getNumSamples(), -1.0f);
                const double changed = db (difference.getRMSLevel (0, from, n)) - db (faded.getRMSLevel (0, from, n));
                levels << juce::String (change, 1) << " dB, peak x" << juce::String (peak, 2) << ", changed " << juce::String (changed, 0) << " | ";
                worstLevel = juce::jmax (worstLevel, std::abs (change)); worstPeak = juce::jmax (worstPeak, peak);
                if (knobs.first < 0.0f && name != "Fade") expectGreaterThan (changed, -20.0);
            }
            logMessage ("  " + levels);
            expectLessThan (worstLevel, 4.0);
            expectLessThan (worstPeak, 2.5);
        }

        beginTest ("the same crossfader and beat always give the same Splice pattern, cut on the beat grid");
        {
            // Deck A is a steady positive level and deck B a negative one, so the sign says who is playing
            Buffer plus (2, (int) sr * 8), minus (2, (int) sr * 8);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < plus.getNumSamples(); ++i) { plus.setSample (c, i, 0.3f); minus.setSample (c, i, -0.3f); }
            Run r { "Splice" }; r.knobs[0] = 0.7f; r.knobs[1] = 0.0f;  // six slices a beat
            const auto out = mix (run (plus, minus, r), middle);
            const double perCut = sr * 60.0 / bpm / 6.0;
            int cuts = 0; double worst = 0;
            for (int i = from; i < out.getNumSamples(); ++i)
                if ((out.getSample (0, i) > 0) != (out.getSample (0, i - 1) > 0))
                {
                    ++cuts;
                    worst = juce::jmax (worst, std::abs (i / perCut - std::round (i / perCut)) * perCut / sr * 1000.0);
                }
            logMessage ("  " + juce::String (cuts) + " changes of deck, at most " + juce::String (worst, 2) + " ms from the grid");
            expectGreaterThan (cuts, 20);
            expectLessThan (worst, 2.0);  // half of the 3 ms crossfade, plus rounding
        }

        beginTest ("Stairs moves a tone by a whole step at a time");
        {
            const auto p = run (tone (1000, 8), tone (3000, 8), { "Stairs", middle, true, true, { 0.5f, 0.0f } });
            int moved = 0;
            for (double beat = 4; beat < 14; beat += 2)
            {
                const int at = (int) ((beat + 0.5) * sr * 60 / bpm), n = (int) (sr * 60 / bpm);
                Buffer part (2, n);
                for (int c = 0; c < 2; ++c) part.copyFrom (c, 0, p.a, c, at, n);
                double best = 0, hz = 0;
                for (double f = 600; f < 1500; f += 2) if (const auto l = levelAt (part, f, 0); l > best) { best = l; hz = f; }
                const double steps = (hz - 1000.0) / (std::sqrt (40.0 * 3000.0) / 4.0);
                logMessage ("  beat " + juce::String (beat) + ": " + juce::String (hz) + " Hz, " + juce::String (steps, 2) + " steps");
                expectWithinAbsoluteError (steps, std::round (steps), 0.05);
                if (std::abs (steps) > 0.5) ++moved;
            }
            expectGreaterThan (moved, 1);
        }

        beginTest ("Shape puts the beat of one deck into the other");
        {
            const auto p = run (chord, psy, { "Shape" });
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
            const auto p = run (tone (lo, 6), tone (hi, 6), { "Glide" });
            const int settled = (int) sr * 2;
            double bestA = 0, bestB = 0, hzA = 0, hzB = 0;
            for (double hz = 750; hz < 1050; hz += 0.5)
            {
                if (const auto l = levelAt (p.a, hz, settled); l > bestA) { bestA = l; hzA = hz; }
                if (const auto l = levelAt (p.b, hz, settled); l > bestB) { bestB = l; hzB = hz; }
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
                MorphRack m; m.prepare (rate);
                Buffer a = bad, b = noise;
                Run wild;
                for (int at = 0; at + 512 <= a.getNumSamples(); at += 512)
                {
                    Buffer va (a.getArrayOfWritePointers(), 2, at, 512), vb (b.getArrayOfWritePointers(), 2, at, 512);
                    // Stay on an effect for a few blocks, so each gets past its fade in
                    if (at / 512 % 30 == 0) wild.effect = effects[r.nextInt (effects.size())];
                    auto s = settingsFor (m, wild, at, rate);
                    s.position = r.nextFloat(); s.knobs[0] = r.nextFloat(); s.knobs[1] = r.nextFloat();
                    s.audible[0] = r.nextInt (50) > 0; s.audible[1] = r.nextInt (50) > 0;
                    if (r.nextInt (20) == 0) s.beat = (r.nextDouble() - 0.5) * 1e5;
                    if (r.nextInt (20) == 0) s.beatsPerSample *= r.nextDouble() * 10 + 0.01;
                    m.process (va, vb, 512, s);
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
        {
            juce::String loads;
            for (const auto& name : effects)
            {
                double worst = 0, total = 0; int blocks = 0;
                for (float k : { -1.0f, 0.0f, 1.0f })
                {
                    MorphRack m; m.prepare (rate);
                    Buffer a = psy, b = chord;
                    for (int at = 0; at + 128 <= a.getNumSamples() / 3; at += 128, ++blocks)
                    {
                        Buffer va (a.getArrayOfWritePointers(), 2, at, 128), vb (b.getArrayOfWritePointers(), 2, at, 128);
                        Run r { name }; r.knobs[0] = r.knobs[1] = k;
                        const auto s = settingsFor (m, r, at, rate);
                        const auto t = juce::Time::getMillisecondCounterHiRes();
                        m.process (va, vb, 128, s);
                        const auto took = juce::Time::getMillisecondCounterHiRes() - t;
                        worst = juce::jmax (worst, took); total += took;
                    }
                }
                const double load = total / (blocks * 128 / rate * 1000.0);
                loads << name << " " << juce::String (load * 100, 1) << "% " << juce::String (worst, 2) << " ms, ";
                expectLessThan (load, 0.5);
            }
            logMessage ("  " + juce::String (rate) + " Hz, average load and slowest 128-sample block (of " + juce::String (128 / rate * 1000, 2) + " ms): " + loads);
        }

        if (const auto demo = juce::SystemStats::getEnvironmentVariable ("FK2_MORPH_DEMO", {}); demo.isNotEmpty())
        {
            // Per effect: a bar of deck A, a crossfade over five bars, a bar of deck B
            const double bar = 4 * 60.0 / bpm;
            const auto keys = music (7 * bar);
            const auto drums = load (testaudio::writePsyTrack (dir, "drums.wav", bpm, 0.0, 0.0, 7 * bar + 0.2));
            const auto sweep = [bar] (int i) { return juce::jlimit (0.0f, 1.0f, (float) ((i / sr - bar) / (5 * bar))); };
            for (int i = 0; i < effects.size(); ++i)
            {
                const auto out = mix (run (keys, drums, { effects[i], [&] (int at) { return sweep (at - 2048); } }), sweep);
                auto file = juce::File (demo).getChildFile (juce::String (i).paddedLeft ('0', 2) + "-" + effects[i].replaceCharacter (' ', '-') + ".wav");
                file.deleteFile();
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
                w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
            }
            AudioEngine e;
            e.getMixerParams().setMorphEffect (e.getMorph().indexOf ("Splice"));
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

        beginTest ("the mixer menu chooses the effect and each effect keeps its knobs");
        {
            AudioEngine e;
            auto& params = e.getMixerParams();
            MixerComponent mixer (&params, &e);
            juce::ComboBox* menu = nullptr;
            juce::Array<juce::Slider*> knobs;
            for (auto* child : mixer.getChildren())
            {
                if (auto* box = dynamic_cast<juce::ComboBox*> (child)) menu = box;
                if (auto* s = dynamic_cast<juce::Slider*> (child); s != nullptr && s->getSliderStyle() == juce::Slider::LinearBar) knobs.add (s);
            }
            expect (menu != nullptr && knobs.size() == 2);
            expectEquals (menu->getNumItems(), e.getMorph().getNumEffects());
            expect (! knobs[0]->isVisible(), "a plain fade has nothing to set");
            for (int i = 1; i < menu->getNumItems(); ++i)
            {
                menu->setSelectedItemIndex (i, juce::sendNotificationSync);
                expectEquals (params.getMorphEffect(), i);
                expect (knobs[0]->isVisible());
                expectWithinAbsoluteError ((float) knobs[1]->getValue(), e.getMorph().getInfo (i).knobs[1].start, 0.006f);
                knobs[0]->setValue (0.01 * i, juce::sendNotificationSync);
            }
            menu->setSelectedItemIndex (3, juce::sendNotificationSync);
            expectWithinAbsoluteError (knobs[0]->getValue(), 0.03, 1e-6);
        }

        beginTest ("effects cut on the playing deck's beats, at any pitch");
        for (double rate : { 1.0, 1.043 })
        {
            const auto steady = [&] (const char* name, float level)
            {
                Buffer b (2, (int) sr * 20);
                for (int c = 0; c < 2; ++c) juce::FloatVectorOperations::fill (b.getWritePointer (c), level, b.getNumSamples());
                auto file = dir.getChildFile (name); file.deleteFile();
                juce::WavAudioFormat wav;
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
                w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                return file;
            };
            AudioEngine e; e.prepareToPlay (512, sr);
            e.getDeckA().loadFile (steady ("plus.wav", 0.3f)); e.getDeckB().loadFile (steady ("minus.wav", -0.3f));
            const fk2::BeatGrid grid (140.0, 0.31);
            e.getSyncManager().setBeatGrid (fk2::DeckIndex::A, &grid);
            e.setMasterDeck (fk2::DeckIndex::A);
            e.getDeckA().setPlaybackRate (rate);
            const int splice = e.getMorph().indexOf ("Splice");
            e.getMixerParams().setMorphKnob (splice, 0, 0.7f); e.getMixerParams().setMorphKnob (splice, 1, 0.0f);
            e.getMixerParams().setMorphEffect (splice);
            juce::Thread::sleep (300);
            e.getDeckA().play(); e.getDeckB().play();
            const auto out = render (e, 8.0);
            const double perCut = 60.0 / 140.0 / 6.0;
            int cuts = 0; double worst = 0;
            for (int i = (int) sr; i < out.getNumSamples(); ++i)
                if ((out.getSample (0, i) > 0) != (out.getSample (0, i - 1) > 0))
                {
                    ++cuts;
                    const double slices = (i / sr * rate - 0.31) / perCut;  // where in the track this sample is
                    worst = juce::jmax (worst, std::abs (slices - std::round (slices)) * perCut * 1000.0);
                }
            logMessage ("  pitch " + juce::String (rate) + ": " + juce::String (cuts) + " cuts, at most " + juce::String (worst, 2) + " ms off the track's own beats");
            expectGreaterThan (cuts, 20);
            expectLessThan (worst, 2.5);
            e.releaseResources();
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
                if (morph) e.getMixerParams().setMorphEffect (step * 3 % e.getMorph().getNumEffects());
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
