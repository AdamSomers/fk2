# Phase 3: Waveform Visualization - Context

**Gathered:** 2026-01-22
**Status:** Ready for planning

<domain>
## Phase Boundary

Visual feedback for mixing: waveform displays with playhead, time/BPM display, and level meters for each deck plus master output. Users can seek via waveform and zoom the view. Beat detection and grid overlay are Phase 4.

</domain>

<decisions>
## Implementation Decisions

### Waveform rendering
- Single color per deck (Deck A = one color, Deck B = another)
- Mono (summed L+R) waveform display
- Dual view: overview at top, scrolling detail below
- Uniform color throughout (no dimming of played section)

### Playhead & seeking
- Scrolling view: fixed center playhead, waveform scrolls underneath
- Overview: moving playhead marker + region box showing scrolling view's visible area
- Click-to-seek works on both views, even during playback
- Zoom via two-finger scroll / mouse wheel on scrolling view
- Region box edges are draggable to adjust zoom level
- Hover shows vertical line + time tooltip at cursor position

### Time & BPM display
- Time format: MM:SS.ms (with milliseconds)
- Both elapsed and remaining time shown simultaneously
- BPM shown with one decimal place (e.g., 128.0)
- Manual BPM entry for now (Phase 4 adds auto-detection)
- BPM display adjusts based on current playback rate

### Level meters
- Solid bar style (not segmented LED)
- Stereo (L/R) meters for both decks and master output
- Peak hold: 2-3 seconds before dropping
- Clip indicator: flash and auto-clear (not latched)

### Claude's Discretion
- Exact colors for deck A vs deck B waveforms
- Waveform rendering algorithm and resolution
- Zoom range limits
- Meter color gradient (green/yellow/red zones)
- Exact clip indicator timing
- Layout positioning of time/BPM displays

</decisions>

<specifics>
## Specific Ideas

- Overview region box should be interactive: drag edges to resize (affects zoom), drag center to scroll
- Hover time tooltip on waveform helps with precise seeking
- Fixed-center playhead in scrolling view mimics CDJ behavior

</specifics>

<deferred>
## Deferred Ideas

None — discussion stayed within phase scope

</deferred>

---

*Phase: 03-waveform-visualization*
*Context gathered: 2026-01-22*
