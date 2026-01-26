---
phase: 06-session-management
plan: 02
subsystem: ui
tags: [track-list, drag-drop, table-model, session]

dependency_graph:
  requires: [04-beat-detection-grids]  # For .fk2 sidecar BPM reading
  provides: [track-list-ui, drag-drop-import, track-reorder]
  affects: [06-05-main-integration]

tech_stack:
  added: []
  patterns:
    - TableListBoxModel for list data
    - FileDragAndDropTarget for OS file drops
    - DragAndDropTarget for internal reordering
    - Callback-based event handling

key_files:
  created:
    - src/ui/TrackListModel.h
    - src/ui/TrackListModel.cpp
    - src/ui/TrackListComponent.h
    - src/ui/TrackListComponent.cpp
  modified: []

decisions:
  - id: track-columns
    choice: "Filename, BPM, Duration (3 columns)"
    reason: "Essential track info for DJ workflow"
  - id: deck-badge
    choice: "[A]/[B] prefix on filename"
    reason: "Quick visual indicator of loaded tracks"
  - id: row-height
    choice: "24px"
    reason: "Compact but readable"

metrics:
  duration: ~2min
  completed: 2026-01-26
---

# Phase 6 Plan 02: Track List UI Summary

Track list component with TableListBoxModel data management and dual drag-drop support (OS files + internal reorder).

## What Was Built

### TrackListModel (TableListBoxModel)
- **TrackInfo struct**: file, filename, bpm, duration, isMissing, loadedOnDeck
- **getNumRows/paintRowBackground/paintCell**: Standard table rendering
- **cellDoubleClicked**: Triggers onTrackDoubleClicked callback
- **cellClicked**: Right-click triggers onRightClick for context menu
- **deleteKeyPressed**: Removes selected track
- **getDragSourceDescription**: Returns "TrackListRow:N" for internal drag
- **addTrack**: Reads duration from audio, BPM from .fk2 sidecar
- **addTracksFromDirectory**: Scans one level for audio files
- **moveTrack**: Reorders array with proper index adjustment
- **setTrackLoadedOnDeck/clearDeckLoaded**: Deck badge management

### TrackListComponent (FileDragAndDropTarget + DragAndDropTarget)
- **Three columns**: Filename (flex), BPM (60px), Duration (60px)
- **isInterestedInFileDrag**: Accepts .wav/.aiff/.aif/.flac and directories
- **filesDropped**: Routes to addTrack or addTracksFromDirectory
- **isInterestedInDragSource**: Accepts "TrackListRow:" descriptions
- **itemDropped**: Parses source row, calculates dest row, calls moveTrack
- **showContextMenu**: "Remove from list" option
- **Empty state**: Centered grey text "Drag files here to build your set"
- **Drag-over highlight**: Blue border when dragging files over

## Format Restrictions

Only lossless formats accepted:
- `.wav`
- `.aiff` / `.aif`
- `.flac`

## Key Implementation Details

```cpp
// Deck badge display in paintCell
if (track.loadedOnDeck == 0)
    text = "[A] " + track.filename;
else if (track.loadedOnDeck == 1)
    text = "[B] " + track.filename;

// Duration formatting (M:SS)
juce::String(minutes) + ":" + juce::String(secs).paddedLeft('0', 2);

// Move track with index adjustment
auto track = tracks[fromIndex];
tracks.remove(fromIndex);
if (toIndex > fromIndex)
    toIndex--;
tracks.insert(toIndex, track);
```

## Commits

| Hash | Description |
|------|-------------|
| c29be89 | feat(06-02): add TrackListModel for track list data management |
| cddd724 | feat(06-02): add TrackListComponent with drag-drop support |

## Verification

- [x] Build succeeds without errors
- [x] TrackListModel provides track data to TableListBox
- [x] Files can be added via drag-drop (single files and folders)
- [x] Delete key removes selected track
- [x] Right-click shows context menu
- [x] Internal drag reorders tracks
- [x] Empty list shows placeholder message

## Deviations from Plan

None - plan executed exactly as written. Context menu support was fully integrated into Tasks 1 and 2.

## Next Phase Readiness

Ready for:
- **06-05**: Integration into MainComponent (track list panel alongside decks)
- Future: Double-click to load track onto deck (callback wired, needs deck integration)
