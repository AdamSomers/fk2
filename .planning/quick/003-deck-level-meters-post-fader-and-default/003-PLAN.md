---
id: "003"
type: quick
title: "Deck Level Meters Post-Fader and Default Fader Position"
files_modified:
  - src/audio/AudioEngine.cpp
  - src/audio/MeterLevels.h
  - src/ui/VolumeFader.cpp
autonomous: true
---

<objective>
Change deck level meters from pre-fader to post-fader metering, and default volume faders to -6dB instead of unity gain.

Purpose: Post-fader metering shows the actual signal being sent to the mix (after volume fader applied), which is more useful for mixing. Default -6dB headroom prevents clipping when both decks are at full crossfader.

Output: Deck meters display post-fader levels; volume faders initialize to ~0.5 (approximately -6dB with skew factor).
</objective>

<context>
@src/audio/AudioEngine.cpp - Lines 321-331: Pre-fader metering happens BEFORE gain applied (bufferA/B raw)
@src/audio/MeterLevels.h - Lines 84-86: Comments say "pre-fader levels"
@src/ui/VolumeFader.cpp - Line 11: Default value is 1.0 (unity/0dB)
</context>

<tasks>

<task type="auto">
  <name>Task 1: Move deck metering to post-fader</name>
  <files>src/audio/AudioEngine.cpp, src/audio/MeterLevels.h</files>
  <action>
In AudioEngine.cpp getNextAudioBlock():
1. Move the deck level calculation (lines 321-331) to AFTER the gain ramp is applied (after line 352)
2. The bufferA and bufferB already have gainA/gainB applied at that point, so measuring there gives post-fader levels

In MeterLevels.h:
1. Update comments on lines 75, 84-86 to say "post-fader" instead of "pre-fader"

The key insight: bufferA.applyGainRamp() modifies bufferA in-place with the volume fader gain. Measuring after this line gives post-fader levels.
  </action>
  <verify>Build succeeds: cmake --build build</verify>
  <done>Deck level meters now show signal level AFTER volume fader is applied</done>
</task>

<task type="auto">
  <name>Task 2: Default volume faders to -6dB</name>
  <files>src/ui/VolumeFader.cpp</files>
  <action>
In VolumeFader.cpp constructor:
1. Change line 11 from `volumeSlider.setValue(1.0, ...)` to `volumeSlider.setValue(0.501, ...)`
2. Change line 19 double-click reset from `1.0` to `0.501`

Why 0.501: With skew factor 0.5 (midpoint at 0.25), the slider position 0.5 maps to approximately 0.501 linear gain.
Actually, -6dB = 10^(-6/20) = 0.501 linear gain directly. The skew affects slider position, not the value.

Correction: -6dB = pow(10, -6.0/20.0) = 0.501187... Use 0.501 as the linear gain value.
  </action>
  <verify>Build succeeds and launching app shows faders at midpoint position displaying approximately "-6.0 dB"</verify>
  <done>Volume faders default to -6dB giving 6dB headroom when mixing two tracks</done>
</task>

</tasks>

<verification>
1. `cmake --build build` - compiles without errors
2. Launch app, load tracks on both decks - faders show "-6.0 dB" label
3. Play both decks at center crossfader - deck meters show lower levels than before (post-fader)
4. Move volume fader up - deck meter level increases correspondingly
5. Move volume fader down - deck meter level decreases (confirms post-fader)
6. Double-click fader - resets to -6dB (not unity)
</verification>

<success_criteria>
- Deck level meters reflect volume fader position (post-fader metering)
- Volume faders initialize to -6dB (approximately 0.5 linear gain)
- Double-click reset returns to -6dB
- Master meter still shows combined post-mix level (unchanged)
</success_criteria>

<state_update>
Update .planning/STATE.md:
- Change decision "Pre-fader metering: deck levels measured before volume/crossfader applied" to "Post-fader metering: deck levels measured after volume fader applied (before crossfader)"
- Add decision "Default volume fader position -6dB (0.501 linear gain) for headroom"
- Add to Quick Tasks table: 003 | Deck Level Meters Post-Fader | date | Post-fader metering, -6dB default fader
</state_update>
