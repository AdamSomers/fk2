---
id: "004"
type: quick
title: "Unity Faders and Constant Power Crossfader"
subsystem: audio
tags: [volume-fader, crossfader, gain-staging, mixing]

key-files:
  modified:
    - src/audio/MixerParameters.h
    - src/ui/VolumeFader.cpp
    - src/audio/AudioEngine.cpp

key-decisions:
  - "Volume faders default to unity gain (1.0 = 0dB) - DJs expect faders at top"
  - "Constant power crossfader: cos/sin curve, -3dB per channel at center"

duration: 2min
completed: 2026-01-25
---

# Quick Task 004: Unity Faders and Constant Power Crossfader Summary

**Unity gain volume faders with constant power crossfader curve for professional mixing**

## Performance

- **Duration:** 2 min
- **Tasks:** 3
- **Files modified:** 3

## Accomplishments

- Volume faders now default to unity (0dB) instead of -6dB
- Crossfader uses constant power curve instead of linear
- No more volume "hole" at crossfader center position

## Task Commits

1. **Task 1: Revert MixerParameters to unity gain** - `d2d4505` (feat)
2. **Task 2: Revert VolumeFader UI to unity gain** - `d61de00` (feat)
3. **Task 3: Implement constant power crossfader** - `62225a1` (feat)

## Files Modified

- `src/audio/MixerParameters.h` - volumeA/volumeB default from 0.501f to 1.0f
- `src/ui/VolumeFader.cpp` - Initial and double-click values from 0.501 to 1.0
- `src/audio/AudioEngine.cpp` - Linear crossfader replaced with cos/sin constant power

## Technical Details

### Constant Power Crossfader Formula

```
theta = (xfade + 1) * pi/4
gainA = cos(theta)
gainB = sin(theta)
```

| Position | theta | gainA | gainB | Result |
|----------|-------|-------|-------|--------|
| xfade=-1 | 0 | 1.0 | 0.0 | Full A |
| xfade=0  | pi/4 | 0.707 | 0.707 | Both -3dB |
| xfade=+1 | pi/2 | 0.0 | 1.0 | Full B |

At center, both channels at -3dB (0.707 linear) sum to 0dB perceived loudness.

## Decisions Made

- Reverted from -6dB default to unity; DJs expect faders at top by default
- Constant power crossfader maintains perceived loudness across entire range
- Used JUCE MathConstants for pi (type-safe, constexpr)

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

None.

## User Experience Impact

- Faders default to expected position (top = loudest)
- Smooth crossfader transitions without volume drop at center
- Professional mixing behavior matching industry standard hardware

---
*Quick Task: 004*
*Completed: 2026-01-25*
