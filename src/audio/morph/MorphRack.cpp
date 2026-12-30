#include "MorphRack.h"
#include "MorphEffects.h"
#include "SpectralEffect.h"

//==============================================================================
void MorphHistory::prepare(double sampleRate)
{
    size = juce::nextPowerOfTwo(static_cast<int>(sampleRate * 5.0));
    now = 0;
    for (auto& deck : data)
        for (auto& ch : deck)
            ch.assign(static_cast<size_t>(size), 0.0f);
}

void MorphHistory::write(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int start, int numSamples)
{
    const juce::AudioBuffer<float>* buffers[2] = { &a, &b };
    for (int deck = 0; deck < 2; ++deck)
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto* in = buffers[deck]->getReadPointer(ch, start);
            auto* out = data[deck][ch].data();
            for (int i = 0; i < numSamples; ++i)
                // One bad sample in a float file would otherwise stay in the effects for good
                out[(now + i) & (size - 1)] = std::isfinite(in[i]) ? juce::jlimit(-8.0f, 8.0f, in[i]) : 0.0f;
        }
    now += numSamples;
}

//==============================================================================
MorphRack::MorphRack() : effects(createMorphEffects()) {}

int MorphRack::indexOf(juce::StringRef name) const
{
    for (int i = 0; i < getNumEffects(); ++i)
        if (name == juce::StringRef(getInfo(i).name))
            return i;
    return 0;
}

void MorphRack::prepare(double newSampleRate)
{
    sampleRate = newSampleRate;
    latency = SpectralEffect::windowSizeFor(sampleRate);
    history.prepare(sampleRate);
    wetBuffer.setSize(4, maxChunk);
    for (auto& effect : effects)
    {
        effect->prepare(sampleRate);
        effect->reset();
    }
    active = warmUp = 0;
    switchGain = wet = 0.0f;
    for (int deck = 0; deck < 2; ++deck)
    {
        presence[deck] = 0.0f;
        quietFor[deck] = std::numeric_limits<int>::max() / 2;
    }
    started = false;
}

//==============================================================================
void MorphRack::process(juce::AudioBuffer<float>& a, juce::AudioBuffer<float>& b, int numSamples, const Settings& s)
{
    followClock(s);
    for (int done = 0; done < numSamples;)
    {
        const int n = juce::jmin(maxChunk, numSamples - done);
        history.write(a, b, done, n);
        float* io[2][2] = { { a.getWritePointer(0, done), a.getWritePointer(1, done) },
                            { b.getWritePointer(0, done), b.getWritePointer(1, done) } };
        processChunk(io, n, s);
        beat += n * s.beatsPerSample;
        done += n;
    }
}

void MorphRack::followClock(const Settings& s)
{
    // The deck reports its position in whole samples. Ease towards it, so a rounding step
    // back over a beat doesn't trigger that beat twice; follow real jumps at once.
    const double error = s.beat - beat;
    beat = started && std::abs(error) < 0.02 ? beat + 0.02 * error : s.beat;
    if (!started)
    {
        position = s.position;
        knobs[0] = s.knobs[0];
        knobs[1] = s.knobs[1];
        started = true;
    }
}

void MorphRack::processChunk(float* const (&io)[2][2], int n, const Settings& s)
{
    const auto time = history.getNow() - latency - n;
    position += (s.position - position) * coeff(0.015, n);
    if (std::abs(s.position - position) < 1.0e-4f)
        position = s.position;
    for (int k = 0; k < 2; ++k)
        knobs[k] += (s.knobs[k] - knobs[k]) * coeff(0.03, n);

    // Swap effects only once the old one has faded out
    const int wanted = juce::jlimit(0, getNumEffects() - 1, s.effect);
    const float ramp = static_cast<float>(n / (0.02 * sampleRate));
    if (active != wanted && (switchGain <= 0.0f || active == 0))
    {
        active = wanted;
        switchGain = 0.0f;
        dryPower = wetPower = levelTime = 0.0;
        levelGain = 1.0f;
        effects[static_cast<size_t>(active)]->reset();
        warmUp = effects[static_cast<size_t>(active)]->getWarmUp();
    }
    auto& effect = *effects[static_cast<size_t>(active)];
    const bool on = active != 0 && active == wanted && warmUp <= 0;
    switchGain = juce::jlimit(0.0f, 1.0f, switchGain + (on ? ramp : -ramp));
    warmUp = juce::jmax(0, warmUp - n);

    // The dry decks, delayed to line up with what the effects make
    for (int deck = 0; deck < 2; ++deck)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                io[deck][ch][i] = history.at(deck, ch, time + i);
                peak = juce::jmax(peak, std::abs(io[deck][ch][i]));
            }
        // Gaps between hits still count as playing, a silent break doesn't
        quietFor[deck] = peak > 0.001f ? 0 : juce::jmin(quietFor[deck] + n, std::numeric_limits<int>::max() / 2);
        const bool present = s.audible[deck] && quietFor[deck] < 0.6 * sampleRate;
        presence[deck] = juce::jlimit(0.0f, 1.0f, presence[deck] + (present ? ramp : -ramp));
    }

    if (active == 0)
    {
        wet = 0.0f;
        return;
    }

    const MorphContext context { history, time, n, latency, sampleRate, beat - latency * s.beatsPerSample,
                                 s.beatsPerSample, position, { knobs[0], knobs[1] } };
    wetBuffer.clear();
    const MorphOutput out { { { wetBuffer.getWritePointer(0), wetBuffer.getWritePointer(1) },
                              { wetBuffer.getWritePointer(2), wetBuffer.getWritePointer(3) } } };
    effect.process(context, out);

    // Clean up, and compare the loudness with a plain fade
    const float gains[2] = { context.gain(0), context.gain(1) };
    double dry = 0.0, made = 0.0;
    for (int deck = 0; deck < 2; ++deck)
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                auto& v = out.channel[deck][ch][i];
                v = std::isfinite(v) ? juce::jlimit(-8.0f, 8.0f, v) : 0.0f;
            }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n; ++i)
        {
            dry += juce::square(gains[0] * io[0][ch][i] + gains[1] * io[1][ch][i]);
            made += juce::square(gains[0] * out.channel[0][ch][i] + gains[1] * out.channel[1][ch][i]);
        }

    const float ends = juce::jmin(1.0f, 10.0f * juce::jmin(position, 1.0f - position));
    if (warmUp <= 0)
    {
        // An average over the time since the switch at first, then over about half a second
        levelTime += n / sampleRate;
        const double c = juce::jmax(static_cast<double>(coeff(0.5, n)), n / sampleRate / levelTime);
        dryPower += (dry - dryPower) * c;
        wetPower += (made - wetPower) * c;
    }
    // At most 3 dB up, because the peaks come up with it
    const float target = static_cast<float>(juce::jlimit(0.18, 1.41, std::sqrt((dryPower + 1.0e-9) / (wetPower + 1.0e-9))));
    const float from = levelGain, wetFrom = wet;
    levelGain = 1.0f + (target - 1.0f) * ends;
    wet = switchGain * presence[0] * presence[1] * (effect.isCleanAtEnds() ? 1.0f : ends * ends * (3.0f - 2.0f * ends));

    for (int i = 0; i < n; ++i)
    {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n);
        const float w = wetFrom + (wet - wetFrom) * t, g = from + (levelGain - from) * t;
        for (int deck = 0; deck < 2; ++deck)
            for (int ch = 0; ch < 2; ++ch)
                io[deck][ch][i] += w * (g * out.channel[deck][ch][i] - io[deck][ch][i]);
    }
}
