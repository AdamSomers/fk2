---
id: "002"
type: quick
title: "Increase scrolling waveform zoom range"
files_modified:
  - src/ui/ScrollingWaveform.h
autonomous: true
---

<objective>
Allow deeper zoom on the scrolling waveform by reducing the minimum visible duration from 2 seconds to 0.5 seconds.

Purpose: Enable finer beat alignment and precise cueing at high zoom levels.
Output: Updated zoom constraint allowing 0.5-30 second visible range.
</objective>

<context>
@src/ui/ScrollingWaveform.h - Contains minZoom/maxZoom constants
@.planning/STATE.md - Documents current "2-30 seconds" decision
</context>

<tasks>

<task type="auto">
  <name>Update minimum zoom constraint</name>
  <files>src/ui/ScrollingWaveform.h</files>
  <action>
    Change `static constexpr double minZoom = 2.0;` to `static constexpr double minZoom = 0.5;` on line 112.

    Also update the class documentation comment on line 13 from "2-30 seconds range" to "0.5-30 seconds range".
  </action>
  <verify>
    Build succeeds: `cmake --build build`

    Manual test: Load a track, scroll mouse wheel to zoom in on scrolling waveform. Should now zoom much further in (0.5 seconds visible instead of stopping at 2 seconds).
  </verify>
  <done>
    - minZoom constant changed from 2.0 to 0.5
    - Header comment updated to reflect new range
    - Mouse wheel zoom allows viewing 0.5 seconds of audio
  </done>
</task>

</tasks>

<verification>
- Build succeeds without warnings
- Zoom in further than before (should reach 0.5 second view)
- Zoom out still reaches 30 seconds
- Waveform renders correctly at high zoom (no visual artifacts)
</verification>

<success_criteria>
Scrolling waveform can zoom from 0.5 seconds (very zoomed in) to 30 seconds (zoomed out), providing finer detail for beat alignment.
</success_criteria>
