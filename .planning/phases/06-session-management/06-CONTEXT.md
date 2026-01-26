# Phase 6: Session Management - Context

**Gathered:** 2026-01-26
**Status:** Ready for planning

<domain>
## Phase Boundary

Save/load sessions and persist track metadata via sidecar files. Users can set a cue point per deck, save complete deck states to session files, and manage a track list. MIDI support and error handling belong to Phase 7.

</domain>

<decisions>
## Implementation Decisions

### Cue point behavior
- Single cue point per deck (CDJ-style)
- Press CUE while paused: sets cue at current position (snaps to next beat unless Cmd held)
- Press CUE while playing: jumps to cue and pauses
- Default cue on track load: first detected beat (not sample 0)
- Cue marker visible on both overview and scrolling waveforms
- Cue marker color: red, with small box at top right containing "CUE" text
- Playhead: green, with tiny centered downward-pointing triangle at top

### Session file format
- JSON format (.fk2session extension)
- Saves everything: deck states, track list, sync settings, audio device prefs
- Auto-saves on changes if session file exists
- If no session file, prompt to save on quit
- Missing audio files when loading: skip and notify
  - Track list shows missing files with italicized grey filename
  - Click row opens file picker to relocate
  - Drag file with same name onto row replaces entry

### Track list UX
- Bottom panel (below decks), resizable via drag divider
- Columns: Filename, BPM, Duration
- Load to deck: drag to specific deck OR double-click (loads to first non-playing deck)
- Can only load/drag to non-playing decks
- Remove: Delete key or right-click context menu
- Reorder via drag within list
- Currently loaded tracks show A/B icon badge in row
- Empty state: placeholder message "Drag files here to build your set"

### Sidecar file handling
- Location: next to audio file (track.wav → track.fk2)
- Persists: BPM, cue point, beat grid (downbeat + edits)
- Auto-save after BPM analysis, then update on any user edits
- JSON format with version field for forward compatibility

### Claude's Discretion
- Exact panel sizing and resize constraints
- Context menu item wording
- Session file internal structure
- Sidecar migration logic for future versions

</decisions>

<specifics>
## Specific Ideas

- Cue snap to beat mimics professional CDJ behavior (Cmd bypasses for precise placement)
- Missing file UX inspired by DAW project recovery workflows
- Track list should feel minimal — just the essentials for a DJ set

</specifics>

<deferred>
## Deferred Ideas

None — discussion stayed within phase scope

</deferred>

---

*Phase: 06-session-management*
*Context gathered: 2026-01-26*
