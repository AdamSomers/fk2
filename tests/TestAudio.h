#pragma once
#include <JuceHeader.h>
#include "../src/audio/TrackMetadata.h"

namespace testaudio
{
enum class Channel { left, right, both };

/** Writes a kick-like click track: a decaying burst on every beat, silence between. */
inline juce::File writeClickTrack (const juce::File& dir, const juce::String& name, double bpm,
                                   double firstBeat, double seconds, Channel channel = Channel::both,
                                   double sampleRate = 44100.0)
{
    auto file = dir.getChildFile (name);
    file.deleteFile();
    const int total = (int) (seconds * sampleRate);
    juce::AudioBuffer<float> buffer (2, total);
    buffer.clear();

    for (int beat = 0;; ++beat)
    {
        const int start = juce::roundToInt ((firstBeat + beat * 60.0 / bpm) * sampleRate);
        if (start >= total) break;
        for (int i = 0; i < 4000 && start + i < total; ++i)
        {
            const double t = i / sampleRate;
            const auto v = (float) (0.8 * std::exp (-t * 40.0) * std::cos (juce::MathConstants<double>::twoPi * 100.0 * t));
            if (channel != Channel::right) buffer.setSample (0, start + i, v);
            if (channel != Channel::left)  buffer.setSample (1, start + i, v);
        }
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (file), sampleRate, 2, 24, {}, 0));
    writer->writeFromAudioSampleBuffer (buffer, 0, total);
    return file;
}

/** Closer to real psytrance: beatless noisy intro, then kick, three bass notes per beat, offbeat hats. */
inline juce::File writePsyTrack (const juce::File& dir, const juce::String& name, double bpm,
                                 double firstBeat, double introSeconds, double seconds)
{
    const double sr = 44100.0, beatLen = 60.0 / bpm;
    auto file = dir.getChildFile (name);
    file.deleteFile();
    juce::AudioBuffer<float> buffer (2, (int) (seconds * sr));
    juce::Random random (42);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const double t = i / sr, noise = random.nextFloat() * 2.0 - 1.0;
        double v = 0.03 * noise + 0.08 * std::sin (t * 1382.0) * (1.0 + std::sin (t * 0.7));
        if (t >= introSeconds)
        {
            const double inBeat = std::fmod (t - firstBeat + 1000.0 * beatLen, beatLen);
            const double sixteenth = beatLen / 4.0, inNote = std::fmod (inBeat, sixteenth);
            if (inBeat < sixteenth)
                v += 0.6 * std::exp (-inBeat * 25.0) * std::sin (300.0 * inBeat + 18.0 * (1.0 - std::exp (-inBeat * 60.0)));
            else
                v += 0.35 * std::exp (-inNote * 12.0) * std::sin (345.0 * inNote);
            if (inBeat >= 2.0 * sixteenth)
                v += 0.15 * noise * std::exp (-(inBeat - 2.0 * sixteenth) * 50.0);
        }
        buffer.setSample (0, i, (float) v);
        buffer.setSample (1, i, (float) v);
    }
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (file), sr, 2, 24, {}, 0));
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    return file;
}

inline void writeSidecar (const juce::File& track, double bpm, double firstBeat, int downbeat = 0)
{
    fk2::TrackMetadata m;
    m.bpm = bpm;
    m.firstBeatTime = firstBeat;
    m.downbeatPosition = downbeat;
    m.bpmConfidence = 1.0;
    m.saveToFile (fk2::TrackMetadata::getSidecarPath (track));
}

/** Sample index of each click start in one channel. */
inline std::vector<int> findClicks (const juce::AudioBuffer<float>& audio, int channel)
{
    std::vector<int> clicks;
    const auto* d = audio.getReadPointer (channel);
    for (int i = 0; i < audio.getNumSamples(); ++i)
        if (std::abs (d[i]) > 0.2f)
        {
            clicks.push_back (i);
            i += 8000;
        }
    return clicks;
}
}
