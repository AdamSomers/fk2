# Phase 1: Audio Foundation - Context

**Gathered:** 2026-01-22
**Status:** Ready for planning

<domain>
## Phase Boundary

Lock-free single-deck playback engine with pitch control. User can load a lossless audio track, play/pause/stop it, and adjust playback rate. Audio streams from disk. This is the foundation that all other phases build on.

</domain>

<decisions>
## Implementation Decisions

### File Loading
- Support both drag-drop and file picker button
- Show loading progress indicator for large files
- Loading a new track auto-stops current playback
- Playhead starts at saved cue point if one exists, otherwise beginning of track

### Transport Controls
- Play/Pause toggles playback
- Stop pauses in place (does NOT jump to cue)
- Separate Cue button jumps to cue point
- Play button highlights when active
- Space bar = Play/Pause shortcut

### Pitch Fader
- Range: +/- 50% (extreme range for flexibility)
- Dedicated reset button to snap to 0%
- Display shows both BPM and percentage: "144.5 BPM (+3.2%)"
- Hold Shift for fine pitch control

### Error Handling
- Modal error dialogs for all errors (consistent presentation)
- Unsupported format error includes educational explanation about lossless philosophy
- If preferred audio device unavailable at startup, fall back to system default with notification

### Claude's Discretion
- Exact loading progress bar design
- Error dialog layout and wording details
- Button placement and sizing
- Fader visual design

</decisions>

<specifics>
## Specific Ideas

- The pitch range of +/- 50% is intentionally extreme — allows half-speed and 1.5x playback
- Educational error messages should reinforce the fidelity-first philosophy without being preachy
- Stop pauses in place because Cue handles the "jump to cue" behavior separately

</specifics>

<deferred>
## Deferred Ideas

None — discussion stayed within phase scope

</deferred>

---

*Phase: 01-audio-foundation*
*Context gathered: 2026-01-22*
