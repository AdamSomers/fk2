# Phase 4: Beat Detection + Grids - Context

**Gathered:** 2026-01-23
**Status:** Ready for planning

<domain>
## Phase Boundary

Automatic BPM detection when tracks load, with beat grids displayed on waveforms. Users can edit grids (adjust spacing, shift position) and set downbeats. Beat grids enable sync functionality in Phase 5.

</domain>

<decisions>
## Implementation Decisions

### BPM Detection Behavior
- Analyze on load (blocking) — show BPM result before playback available
- Low-confidence results shown with visual indicator (e.g., "?" or warning color)
- Auto-save detected BPM to .fk2 sidecar file immediately after analysis
- Users can click BPM display to manually enter/override value

### Beat Grid Display
- Vertical lines through waveform at each beat position
- Downbeat (beat 1) distinguished by thicker/brighter line (same color, more prominent)
- Beat grid shown only on scrolling waveform (not overview)
- Always assume 4/4 time signature (covers 95%+ of DJ music)

### Grid Editing Interaction
- Adjust spacing: drag marker to stretch grid AND +/- buttons for fine BPM tuning
- Shift offset: drag any beat marker to shift entire grid left/right
- Reset option: button to discard edits and re-run BPM detection
- Auto-save on edit — every change writes to sidecar immediately

### Downbeat Setting
- Set downbeat via right-click context menu on any beat marker ("Set as beat 1")
- System attempts auto-detection of downbeat (best effort), user can correct
- Instant visual update when downbeat is set/changed
- Downbeat shown visually only (no bar:beat counter or number labels)

### Claude's Discretion
- BPM detection algorithm choice
- Exact visual styling of beat markers (color, opacity, line style)
- Low-confidence threshold and indicator design
- Fine-tune button increment amounts

</decisions>

<specifics>
## Specific Ideas

- Grid editing should feel responsive — no lag when dragging markers
- Re-analyze should be quick since audio is already loaded
- Sidecar format should be forward-compatible for future metadata (cue points, etc.)

</specifics>

<deferred>
## Deferred Ideas

None — discussion stayed within phase scope

</deferred>

---

*Phase: 04-beat-detection-grids*
*Context gathered: 2026-01-23*
