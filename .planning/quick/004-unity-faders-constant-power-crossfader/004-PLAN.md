---
id: "004"
type: quick
wave: 1
autonomous: true
files_modified:
  - src/audio/MixerParameters.h
  - src/ui/VolumeFader.cpp
  - src/audio/AudioEngine.cpp
---

<objective>
Revert volume faders to unity gain (1.0) default and implement constant power crossfader curve.

Purpose: The -6dB default was overly conservative; DJs expect unity gain faders. The linear crossfader causes volume drop at center; constant power curve maintains perceived loudness across the range with -3dB per channel at center (summing to 0dB).

Output: Volume faders default to 0dB, crossfader uses cos/sin constant power curve.
</objective>

<context>
Current state:
- MixerParameters.h: volumeA/volumeB default to 0.501f (-6dB)
- VolumeFader.cpp: default value 0.501, double-click returns to 0.501
- AudioEngine.cpp lines 329-331: linear crossfader curve (1.0 at center for both)

Constant power crossfader formula:
- gainA = cos(theta) where theta = (xfade + 1) * pi/4
- gainB = sin(theta) where theta = (xfade + 1) * pi/4
- At xfade=0 (center): theta=pi/4, both gains = sqrt(2)/2 = ~0.707 = -3dB
- At xfade=-1 (full A): theta=0, gainA=1.0, gainB=0.0
- At xfade=+1 (full B): theta=pi/2, gainA=0.0, gainB=1.0
</context>

<tasks>

<task type="auto">
  <name>Task 1: Revert MixerParameters to unity gain defaults</name>
  <files>src/audio/MixerParameters.h</files>
  <action>
    Change volumeA and volumeB default values from 0.501f to 1.0f.
    Update the comment on line 15 to reflect "default 1.0 = 0dB unity gain".
  </action>
  <verify>grep "1.0f" src/audio/MixerParameters.h shows both volume defaults</verify>
  <done>MixerParameters initializes both deck volumes to unity gain (1.0f)</done>
</task>

<task type="auto">
  <name>Task 2: Revert VolumeFader UI to unity gain default</name>
  <files>src/ui/VolumeFader.cpp</files>
  <action>
    In VolumeFader constructor:
    - Line 8: Update comment from "default 0.501 (-6dB for headroom)" to "default 1.0 = unity (0dB)"
    - Line 11: Change volumeSlider.setValue from 0.501 to 1.0
    - Line 19: Change setDoubleClickReturnValue from 0.501 to 1.0
    - Line 18: Update comment to "Double-click resets to unity (0dB)"
  </action>
  <verify>grep -E "setValue|DoubleClickReturnValue" src/ui/VolumeFader.cpp shows 1.0 values</verify>
  <done>VolumeFader initializes at unity (1.0), double-click returns to unity</done>
</task>

<task type="auto">
  <name>Task 3: Implement constant power crossfader curve</name>
  <files>src/audio/AudioEngine.cpp</files>
  <action>
    In getNextAudioBlock(), replace the linear crossfader calculation (around lines 328-331):

    FROM (linear curve):
    ```cpp
    // Linear curve: xfade -1.0 = A full/B silent, 0.0 = both full, +1.0 = A silent/B full
    const float xfadeGainA = (xfade <= 0.0f) ? 1.0f : (1.0f - xfade);
    const float xfadeGainB = (xfade >= 0.0f) ? 1.0f : (1.0f + xfade);
    ```

    TO (constant power curve):
    ```cpp
    // Constant power curve: -3dB per channel at center, sums to 0dB
    // theta maps xfade [-1,+1] to [0, pi/2]
    const float theta = (xfade + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
    const float xfadeGainA = std::cos(theta);
    const float xfadeGainB = std::sin(theta);
    ```

    Note: cmath is already included (line 2) so std::cos/std::sin are available.
  </action>
  <verify>Build with `cd build && cmake --build . --target fk2` succeeds</verify>
  <done>Crossfader uses constant power curve: at center position both channels at -3dB (0.707 gain), at extremes one channel at unity and other at zero</done>
</task>

</tasks>

<verification>
1. Build succeeds: `cd build && cmake --build . --target fk2`
2. Launch app: volume faders show "0.0 dB" on startup
3. Move crossfader to center: both decks audible at equal perceived volume
4. Move crossfader to extremes: smooth transition, one deck fades while other rises
5. No volume "hole" at center (constant power prevents this)
</verification>

<success_criteria>
- Volume faders default to unity gain (1.0 = 0dB)
- Double-click on volume fader returns to unity
- Crossfader at center: each channel at -3dB (~0.707 linear)
- Crossfader at -1: deck A at 0dB, deck B silent
- Crossfader at +1: deck A silent, deck B at 0dB
- Smooth transitions across entire crossfader range
</success_criteria>
