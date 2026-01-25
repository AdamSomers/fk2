---
phase: quick
plan: 005
type: execute
wave: 1
depends_on: []
files_modified:
  - src/ui/PitchFader.h
  - src/ui/PitchFader.cpp
autonomous: true
---

<objective>
Remove the BPM/percentage text label displayed below the pitch fader slider.

Purpose: Clean up the rate slider UI by removing the text display that shows "144.5 BPM\n(+3.2%)" beneath the slider.
Output: PitchFader component without the bpmLabel
</objective>

<execution_context>
@./.claude/get-shit-done/workflows/execute-plan.md
@./.claude/get-shit-done/templates/summary.md
</execution_context>

<context>
@.planning/STATE.md
@src/ui/PitchFader.h
@src/ui/PitchFader.cpp
</context>

<tasks>

<task type="auto">
  <name>Task 1: Remove bpmLabel from PitchFader</name>
  <files>src/ui/PitchFader.h, src/ui/PitchFader.cpp</files>
  <action>
In PitchFader.h:
- Remove the `juce::Label bpmLabel;` member variable declaration (line 52)
- Remove the `void updateBPMDisplay();` private method declaration (line 48)
- Remove the `double baseBPM = 120.0;` member variable (line 54)
- Remove the `void setBaseBPM(double bpm);` public method declaration (line 27)
- Update the class docstring to remove "with BPM display" description

In PitchFader.cpp:
- Remove all bpmLabel configuration in constructor (lines 23-27: setJustificationType, setColour, setFont, addAndMakeVisible)
- Remove `updateBPMDisplay()` call in constructor (line 30)
- Remove the entire `setBaseBPM()` method (lines 37-41)
- In `resized()`: Remove `bpmLabel.setBounds(area.removeFromBottom(35));` (line 64) - slider takes full area
- In `sliderValueChanged()`: Remove the `updateBPMDisplay();` call (line 75)
- In `setPercentage()`: Remove the `updateBPMDisplay();` call (line 55)
- Remove the entire `updateBPMDisplay()` method definition (lines 101-111)

Keep:
- The pitchSlider and its configuration
- The onRatioChanged callback
- getCurrentRatio() and setPercentage() methods (still needed for sync)
- modifierKeysChanged() for fine control
  </action>
  <verify>Build compiles: `cd /Users/adam/projects/fk2 && cmake --build build 2>&1 | tail -20`</verify>
  <done>PitchFader no longer has bpmLabel, builds cleanly, slider takes full component height</done>
</task>

<task type="auto">
  <name>Task 2: Remove setBaseBPM calls from DeckComponent</name>
  <files>src/ui/DeckComponent.cpp</files>
  <action>
Search DeckComponent.cpp for any calls to pitchFader.setBaseBPM() and remove them.
These calls update the BPM display which no longer exists.

Use: `grep -n "setBaseBPM" src/ui/DeckComponent.cpp` to find call sites.
Remove all found setBaseBPM calls.
  </action>
  <verify>Build compiles: `cd /Users/adam/projects/fk2 && cmake --build build 2>&1 | tail -20`</verify>
  <done>No setBaseBPM calls remain, clean build</done>
</task>

</tasks>

<verification>
1. Build succeeds without errors
2. App launches and pitch fader appears without text below it
3. Pitch fader still works (drag changes playback speed)
4. Double-click reset still works (returns to 0%)
5. Shift+drag for fine control still works
</verification>

<success_criteria>
- PitchFader component no longer displays any text labels
- Slider takes full vertical space of the component
- All pitch control functionality preserved (ratio changes, fine control, reset)
- Clean build with no warnings related to removed code
</success_criteria>

<output>
After completion, create `.planning/quick/005-remove-text-labels-under-rate-slider/005-SUMMARY.md`
</output>
