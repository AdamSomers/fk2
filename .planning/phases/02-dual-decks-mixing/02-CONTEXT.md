# Phase 2: Dual Decks + Mixing - Context

**Gathered:** 2026-01-22
**Status:** Ready for planning

<domain>
## Phase Boundary

Two-deck mixing with crossfader and per-deck volume controls. Users can load tracks on two independent decks, blend between them with a crossfader, adjust per-deck volume, and mute individual decks. Master volume and PFL/headphone cueing are out of scope for this phase.

</domain>

<decisions>
## Implementation Decisions

### Deck layout
- Side-by-side layout — Deck A on left, Deck B on right
- Mixer controls in center column (crossfader at bottom, volume faders above)
- Always equal deck sizing — fixed 50/50 split
- No special "active deck" indicator — play button state and level meters (Phase 3) cover this

### Crossfader behavior
- Horizontal orientation — matches physical DJ mixer layout
- Linear curve — 50% crossfader = 50% volume from each deck
- Visual center marker (no snap behavior)
- Full left = Deck B silent (0% volume), full right = Deck A silent
- Double-click resets to center position

### Volume controls
- Vertical faders — traditional mixer style, up = louder
- Cut-only range (0dB max at top) — no boost above unity
- Unity (0dB) is default position (double-click reset)
- No separate trim/gain knob — volume fader only

### Mute behavior
- Quick fade (50ms) to avoid click artifacts
- Toggle button — click to mute, click to unmute

### Global interaction pattern
- Double-click any fader resets to default value

### Claude's Discretion
- Fader visual styling and sizing
- Exact center column dimensions
- Mute button placement within deck or mixer section

</decisions>

<specifics>
## Specific Ideas

No specific references — open to standard DJ mixer approaches. Layout should feel familiar to anyone who's used a DJ mixer.

</specifics>

<deferred>
## Deferred Ideas

- PFL/cue headphone preview — future phase
- Master volume fader — not needed now, revisit if requested
- Trim/gain knobs — skip for now

</deferred>

---

*Phase: 02-dual-decks-mixing*
*Context gathered: 2026-01-22*
