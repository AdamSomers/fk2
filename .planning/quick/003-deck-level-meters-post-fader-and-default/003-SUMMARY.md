---
id: "003"
type: quick
title: "Deck Level Meters Post-Fader and Default Fader Position"
subsystem: audio
tags: [metering, volume-fader, gain-staging]

key-files:
  modified:
    - src/audio/AudioEngine.cpp
    - src/audio/MeterLevels.h
    - src/ui/VolumeFader.cpp

key-decisions:
  - "Post-fader metering: deck levels measured after volume fader (before crossfader)"
  - "Default volume fader -6dB (0.501 linear gain) for headroom when mixing"

duration: 3min
completed: 2026-01-24
---

# Quick Task 003: Deck Level Meters Post-Fader Summary

**Post-fader deck metering shows actual signal contribution to mix; -6dB default faders provide headroom**

## Performance

- **Duration:** 3 min
- **Tasks:** 2
- **Files modified:** 3

## Accomplishments

- Deck level meters now display post-fader levels (after volume fader applied)
- Volume faders default to -6dB instead of unity (0dB)
- Double-click reset returns to -6dB instead of unity

## Task Commits

1. **Task 1: Move deck metering to post-fader** - `a93ff0b` (feat)
2. **Task 2: Default volume faders to -6dB** - `0e4da2a` (feat)

## Files Modified

- `src/audio/AudioEngine.cpp` - Moved level calculation after applyGainRamp() call
- `src/audio/MeterLevels.h` - Updated comments to reflect post-fader metering
- `src/ui/VolumeFader.cpp` - Changed default from 1.0 to 0.501 (-6dB)

## Decisions Made

- Post-fader metering shows signal after volume fader but before crossfader applied
- -6dB calculated as pow(10, -6.0/20.0) = 0.501 linear gain
- Both initial value and double-click reset use 0.501

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

None.

## User Experience Impact

- DJs can now see the actual contribution each deck makes to the mix (post-fader)
- Default -6dB headroom prevents clipping when both decks at center crossfader
- More intuitive: moving fader up = meter goes up

---
*Quick Task: 003*
*Completed: 2026-01-24*
