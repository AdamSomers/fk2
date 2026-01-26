# Phase 6: Session Management - Research

**Researched:** 2026-01-26
**Domain:** JUCE file persistence, JSON serialization, list UI components, drag-drop
**Confidence:** HIGH

## Summary

Phase 6 implements session management, cue points, track lists, and sidecar file persistence. The codebase already has foundational patterns: `TrackMetadata` class handles JSON sidecar files with atomic writes, `DeckComponent` uses `FileDragAndDropTarget` for file drops, and `ScrollingWaveform` demonstrates context menus with `PopupMenu`. The phase extends these patterns rather than introducing new paradigms.

Key technical domains:
- **Cue points**: Extend existing `TrackMetadata` and `BeatGrid` with cue position, render on waveforms alongside beat markers
- **Session files**: JSON format using JUCE's `JSON::parse()`/`JSON::toString()` with `DynamicObject`, already used in `TrackMetadata.cpp`
- **Track list**: `TableListBox` or `ListBox` with custom model, drag-drop for import via `FileDragAndDropTarget`, internal reordering via `DragAndDropContainer`/`DragAndDropTarget`
- **Resizable panel**: `StretchableLayoutManager` + `StretchableLayoutResizerBar` for divider

**Primary recommendation:** Build on existing patterns - extend `TrackMetadata` for cue, use same JSON approach for `.fk2session`, implement `TableListBoxModel` for track list with existing drag-drop patterns.

## Standard Stack

The project already uses JUCE (latest stable). No additional libraries needed - all functionality is in JUCE core modules.

### Core (Already in Project)
| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| JUCE | 8.x (latest stable) | Audio app framework | Project foundation, already integrated |
| juce_data_structures | (JUCE module) | JSON, var, DynamicObject | Already used in TrackMetadata.cpp |
| juce_gui_basics | (JUCE module) | ListBox, TableListBox, drag-drop | Core UI components |

### Components to Use
| Component | Purpose | When to Use |
|-----------|---------|-------------|
| `TableListBox` + `TableListBoxModel` | Track list with columns | Main track list (Filename, BPM, Duration) |
| `StretchableLayoutManager` | Resizable panel layout | Divider between decks and track list |
| `StretchableLayoutResizerBar` | Draggable divider | Visual drag handle for panel resize |
| `DragAndDropContainer` | Internal drag-drop | Reordering tracks within list |
| `FileDragAndDropTarget` | External file drop | Adding tracks from Finder/Explorer |
| `JSON`, `DynamicObject` | Session serialization | Save/load .fk2session files |
| `PopupMenu` | Context menus | Remove track, other actions |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| TableListBox | ListBox | TableListBox provides columns and headers out-of-box |
| JSON format | XML/Binary | JSON is human-readable, matches sidecar format, simpler |
| StretchableLayoutManager | Manual resize | JUCE provides this specifically for the use case |

## Architecture Patterns

### Recommended Project Structure
```
src/
├── audio/
│   ├── TrackMetadata.h/.cpp      # EXTEND with cue point field
│   ├── Session.h/.cpp            # NEW: Session state model
│   └── ...
├── ui/
│   ├── TrackListComponent.h/.cpp # NEW: Track list panel
│   ├── TrackListModel.h/.cpp     # NEW: TableListBoxModel impl
│   ├── DeckComponent.h/.cpp      # EXTEND with cue button
│   ├── ScrollingWaveform.h/.cpp  # EXTEND with cue marker rendering
│   └── ...
└── MainComponent.h/.cpp          # EXTEND with track list panel
```

### Pattern 1: Cue Point as First-Class Property

**What:** Single cue point per deck stored in TrackMetadata, rendered on waveforms

**When to use:** Cue behavior matches CDJ workflow (one main cue point)

**Example:**
```cpp
// In TrackMetadata.h - extend existing struct
struct TrackMetadata {
    // Existing fields...
    double bpm = 0.0;
    double firstBeatTime = 0.0;
    int downbeatPosition = 0;
    bool bpmUserEdited = false;
    double bpmConfidence = 0.0;

    // NEW: Cue point
    double cuePoint = -1.0;  // -1.0 means not set (use first beat)

    // ... saveToFile/loadFromFile extended
};
```

### Pattern 2: Session Model with JSON Serialization

**What:** Centralized session state that serializes/deserializes to JSON

**When to use:** Saving complete app state including deck states, track list, settings

**Example:**
```cpp
// Source: Existing TrackMetadata.cpp pattern
class Session {
public:
    // Session state
    struct DeckState {
        juce::File trackFile;
        double position = 0.0;
        double cuePoint = -1.0;
        bool syncEnabled = false;
    };

    DeckState deckA, deckB;
    juce::StringArray trackList;  // File paths
    juce::String audioDeviceName;
    // ... other settings

    // Serialize to JSON
    juce::var toJson() const {
        auto* obj = new juce::DynamicObject();
        obj->setProperty("version", 1);

        // Deck A state
        auto* deckAObj = new juce::DynamicObject();
        deckAObj->setProperty("trackFile", deckA.trackFile.getFullPathName());
        deckAObj->setProperty("position", deckA.position);
        deckAObj->setProperty("cuePoint", deckA.cuePoint);
        obj->setProperty("deckA", juce::var(deckAObj));

        // ... similar for deckB, trackList, etc.
        return juce::var(obj);
    }

    // Deserialize from JSON
    static Session fromJson(const juce::var& json) {
        Session session;
        if (auto* obj = json.getDynamicObject()) {
            if (auto* deckAObj = obj->getProperty("deckA").getDynamicObject()) {
                session.deckA.trackFile = juce::File(
                    deckAObj->getProperty("trackFile").toString());
                session.deckA.position = deckAObj->getProperty("position");
                session.deckA.cuePoint = deckAObj->getProperty("cuePoint");
            }
        }
        return session;
    }

    // Save to file (atomic write pattern from TrackMetadata)
    void saveToFile(const juce::File& file) const {
        auto tempFile = file.getSiblingFile(file.getFileName() + ".tmp");
        if (tempFile.replaceWithText(juce::JSON::toString(toJson(), true))) {
            if (!tempFile.moveFileTo(file)) {
                file.replaceWithText(juce::JSON::toString(toJson(), true));
                tempFile.deleteFile();
            }
        }
    }

    static Session loadFromFile(const juce::File& file) {
        if (!file.existsAsFile()) return Session();
        auto json = juce::JSON::parse(file.loadFileAsString());
        return fromJson(json);
    }
};
```

### Pattern 3: TableListBoxModel for Track List

**What:** Custom model providing track data to TableListBox

**When to use:** Displaying multi-column track list with selection

**Example:**
```cpp
// Source: https://juce.com/tutorials/tutorial_table_list_box
class TrackListModel : public juce::TableListBoxModel {
public:
    // Required
    int getNumRows() override { return tracks.size(); }

    void paintRowBackground(juce::Graphics& g, int rowNumber, int width,
                           int height, bool rowIsSelected) override {
        if (rowIsSelected)
            g.fillAll(juce::Colour(0xff3a3a5a));  // Selected highlight
        else if (rowNumber % 2)
            g.fillAll(juce::Colour(0xff252525));  // Alternating row
    }

    void paintCell(juce::Graphics& g, int rowNumber, int columnId,
                  int width, int height, bool /*rowIsSelected*/) override {
        g.setColour(juce::Colours::lightgrey);

        auto& track = tracks[rowNumber];
        juce::String text;

        switch (columnId) {
            case 1: text = track.filename; break;
            case 2: text = juce::String(track.bpm, 1); break;
            case 3: text = formatDuration(track.duration); break;
        }

        g.drawText(text, 4, 0, width - 8, height, juce::Justification::centredLeft);
    }

    // Delete key handling
    void deleteKeyPressed(int lastRowSelected) override {
        if (lastRowSelected >= 0 && lastRowSelected < tracks.size()) {
            tracks.removeRange(lastRowSelected, 1);
            table->updateContent();
            if (onTrackRemoved) onTrackRemoved(lastRowSelected);
        }
    }

    // Double-click to load track
    void cellDoubleClicked(int rowNumber, int columnId,
                          const juce::MouseEvent&) override {
        if (rowNumber >= 0 && rowNumber < tracks.size()) {
            if (onTrackDoubleClicked)
                onTrackDoubleClicked(rowNumber, tracks[rowNumber].file);
        }
    }

    std::function<void(int, const juce::File&)> onTrackDoubleClicked;
    std::function<void(int)> onTrackRemoved;

private:
    struct TrackInfo {
        juce::File file;
        juce::String filename;
        double bpm = 0.0;
        double duration = 0.0;
    };
    juce::Array<TrackInfo> tracks;
    juce::TableListBox* table = nullptr;
};
```

### Pattern 4: Drag-Drop for Track Reordering

**What:** Internal drag-drop within list for reordering, external drop for importing

**When to use:** Track list must support both file import and reorder

**Example:**
```cpp
// Source: https://github.com/getdunne/juce-draggableListBox
// Source: https://docs.juce.com/master/classFileDragAndDropTarget.html

class TrackListComponent : public juce::Component,
                           public juce::FileDragAndDropTarget,
                           public juce::DragAndDropContainer,
                           public juce::DragAndDropTarget
{
public:
    // External file drop (from Finder/Explorer)
    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        for (const auto& file : files) {
            auto lower = file.toLowerCase();
            if (lower.endsWith(".wav") || lower.endsWith(".aiff") ||
                lower.endsWith(".flac"))
                return true;
        }
        return false;
    }

    void filesDropped(const juce::StringArray& files, int x, int y) override {
        for (const auto& filePath : files) {
            juce::File file(filePath);
            if (file.isDirectory()) {
                // Recursively add directory contents
                addTracksFromDirectory(file);
            } else {
                addTrack(file);
            }
        }
    }

    // Internal reordering (DragAndDropTarget)
    bool isInterestedInDragSource(const SourceDetails& details) override {
        return details.description.toString().startsWith("TrackListRow:");
    }

    void itemDropped(const SourceDetails& details) override {
        int sourceRow = details.description.toString()
            .fromFirstOccurrenceOf(":", false, false).getIntValue();
        int destRow = getRowAtY(details.localPosition.getY());

        if (sourceRow != destRow && sourceRow >= 0 && destRow >= 0) {
            model.moveTrack(sourceRow, destRow);
            table.updateContent();
        }
    }
};
```

### Pattern 5: Resizable Panel with Drag Divider

**What:** Decks area + track list with draggable divider

**When to use:** User-resizable bottom panel for track list

**Example:**
```cpp
// Source: https://docs.juce.com/master/classStretchableLayoutManager.html

class MainComponent : public juce::AudioAppComponent {
    // Layout manager for vertical split
    juce::StretchableLayoutManager layout;
    juce::StretchableLayoutResizerBar resizerBar { &layout, 1, false };

    void setupLayout() {
        // Item 0: Decks area (min 200px, default 300px, max unlimited)
        layout.setItemLayout(0, 200, -1.0, 300);

        // Item 1: Resizer bar (fixed 5px)
        layout.setItemLayout(1, 5, 5, 5);

        // Item 2: Track list (min 100px, default 150px, max 400px)
        layout.setItemLayout(2, 100, 400, 150);
    }

    void resized() override {
        auto area = getLocalBounds();

        // Let layout manager position components vertically
        juce::Component* components[] = { &decksArea, &resizerBar, &trackListComponent };
        layout.layOutComponents(components, 3,
                               area.getX(), area.getY(),
                               area.getWidth(), area.getHeight(),
                               true,  // vertical layout
                               true); // resize other components
    }
};
```

### Anti-Patterns to Avoid

- **Blocking file operations on audio thread:** Never read/write session files in audio callback
- **Storing absolute paths only:** Session files should handle missing files gracefully
- **Manual drag-drop hit detection:** Use JUCE's `DragAndDropTarget::isInterestedInDragSource()` properly
- **Skipping atomic file writes:** Always use temp file + rename pattern for crash safety

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| JSON serialization | Manual string building | JUCE `JSON::toString()` with `DynamicObject` | Handles escaping, formatting, edge cases |
| Atomic file writes | Simple `File::replaceWithText()` | Temp file + `moveFileTo()` pattern | Prevents corruption on crash |
| List with columns | Custom Component painting | `TableListBox` + `TableListBoxModel` | Handles scrolling, selection, headers |
| Resizable panels | Manual mouse tracking | `StretchableLayoutManager` + resizerbar | Proper constraints, cursor handling |
| Context menu | Custom popup Component | `PopupMenu::showMenuAsync()` | Native look, keyboard handling |
| File drop handling | Window message parsing | `FileDragAndDropTarget` | Cross-platform, handles all edge cases |

**Key insight:** The project already uses proper JUCE patterns (see `TrackMetadata.cpp` for JSON, `ScrollingWaveform.cpp` for context menus, `DeckComponent.cpp` for file drag-drop). Extend these patterns consistently.

## Common Pitfalls

### Pitfall 1: Missing Audio Files in Session

**What goes wrong:** User loads session on different machine, tracks can't be found
**Why it happens:** Session stores absolute paths, files moved or on different drive
**How to avoid:**
- Store relative paths when possible (relative to session file)
- On load, check file existence and show missing files in grey/italic
- Don't crash - skip missing files and notify user
**Warning signs:** Session fails to load entirely on different machine

### Pitfall 2: Auto-Save Overwriting User Changes

**What goes wrong:** Auto-save clobbers user's careful session arrangement
**Why it happens:** Auto-save triggers on every change without user consent
**How to avoid:**
- Only auto-save if session file already exists (user explicitly saved once)
- Use dirty flag pattern - track unsaved changes
- Consider asking before overwriting on close
**Warning signs:** User complains "I lost my session" after unexpected quit

### Pitfall 3: Track List Drag-Drop Conflicts

**What goes wrong:** External file drop and internal reorder interfere with each other
**Why it happens:** Both use drag-drop but need different handlers
**How to avoid:**
- `FileDragAndDropTarget` for external (from OS)
- `DragAndDropTarget` for internal (within app)
- Check `isInterestedInDragSource()` description to distinguish
**Warning signs:** Dropping file reorders instead of importing, or vice versa

### Pitfall 4: Cue Point Beat-Snap Confusion

**What goes wrong:** Cue point snaps when user wanted free position (or vice versa)
**Why it happens:** Context decision made: snap to beat by default, Cmd bypasses
**How to avoid:**
- Default: snap cue to next beat
- Cmd+click or Cmd+set: exact position without snap
- Visual feedback showing snap target before setting
**Warning signs:** User repeatedly adjusts cue point, seems frustrated

### Pitfall 5: TableListBox Row Selection on Custom Component

**What goes wrong:** Clicking row doesn't select it
**Why it happens:** Custom component intercepts mouse events
**How to avoid:**
- Call `setInterceptsMouseClicks(false, true)` on custom row components
- Or manually forward selection: `table.selectRowsBasedOnModifierKeys(row, event.mods, false)`
**Warning signs:** Click on row does nothing, have to click exact edge

## Code Examples

Verified patterns from official sources and existing codebase:

### Extending TrackMetadata for Cue Point
```cpp
// Source: Existing src/audio/TrackMetadata.cpp pattern

// In TrackMetadata.h - add cue field
struct TrackMetadata {
    // ... existing fields ...
    double cuePoint = -1.0;  // -1.0 means use default (first beat)
};

// In TrackMetadata.cpp - extend save
void TrackMetadata::saveToFile(const juce::File& sidecarFile) const {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("version", kFormatVersion);
    obj->setProperty("bpm", bpm);
    obj->setProperty("firstBeatTime", firstBeatTime);
    obj->setProperty("downbeatPosition", downbeatPosition);
    obj->setProperty("bpmUserEdited", bpmUserEdited);
    obj->setProperty("bpmConfidence", bpmConfidence);
    obj->setProperty("cuePoint", cuePoint);  // NEW
    // ... atomic write pattern ...
}

// In TrackMetadata.cpp - extend load
TrackMetadata TrackMetadata::loadFromFile(const juce::File& sidecarFile) {
    // ... existing parsing ...
    metadata.cuePoint = json.getProperty("cuePoint", -1.0);  // NEW
    return metadata;
}
```

### Cue Marker Rendering on Waveform
```cpp
// Source: Existing ScrollingWaveform.cpp beat grid rendering pattern

void ScrollingWaveform::drawCueMarker(juce::Graphics& g, double cueTime) {
    if (cueTime < 0.0) return;  // Not set

    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();
    double visibleDuration = visibleEnd - visibleStart;

    if (cueTime < visibleStart || cueTime > visibleEnd)
        return;  // Not visible

    // Calculate x position
    double xRatio = (cueTime - visibleStart) / visibleDuration;
    int x = static_cast<int>(xRatio * bounds.getWidth());

    // Draw red vertical line
    g.setColour(juce::Colours::red);
    g.drawVerticalLine(x, static_cast<float>(bounds.getY()),
                       static_cast<float>(bounds.getBottom()));

    // Draw "CUE" label at top
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText("CUE", x - 12, bounds.getY() + 2, 24, 12,
               juce::Justification::centred);
}
```

### Track Loading to Non-Playing Deck
```cpp
// Double-click in track list loads to first non-playing deck
void TrackListModel::cellDoubleClicked(int rowNumber, int columnId,
                                       const juce::MouseEvent&) {
    if (rowNumber < 0 || rowNumber >= tracks.size())
        return;

    const auto& track = tracks[rowNumber];

    // Callback to parent to handle deck loading logic
    if (onLoadTrack) {
        onLoadTrack(track.file);  // Parent decides which deck
    }
}

// In MainComponent or parent
void handleLoadTrack(const juce::File& file) {
    // Priority: non-playing deck, prefer A if both available
    if (!deckA.isPlaying()) {
        deckComponentA.loadTrack(file);
    } else if (!deckB.isPlaying()) {
        deckComponentB.loadTrack(file);
    }
    // If both playing, do nothing (per spec: can only load to non-playing)
}
```

### Session File Save/Load Dialog
```cpp
// Source: https://docs.juce.com/master/classjuce_1_1FileChooser.html

class MainComponent {
    std::unique_ptr<juce::FileChooser> sessionChooser;
    juce::File currentSessionFile;

    void saveSession() {
        // If already have a session file, save directly
        if (currentSessionFile.existsAsFile()) {
            saveSessionToFile(currentSessionFile);
            return;
        }

        // Otherwise show save dialog
        saveSessionAs();
    }

    void saveSessionAs() {
        sessionChooser = std::make_unique<juce::FileChooser>(
            "Save Session",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("Untitled.fk2session"),
            "*.fk2session",
            true  // native dialog
        );

        auto flags = juce::FileBrowserComponent::saveMode
                   | juce::FileBrowserComponent::canSelectFiles
                   | juce::FileBrowserComponent::warnAboutOverwriting;

        sessionChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
            auto result = fc.getResult();
            if (result != juce::File()) {
                currentSessionFile = result;
                saveSessionToFile(result);
            }
        });
    }

    void loadSession() {
        sessionChooser = std::make_unique<juce::FileChooser>(
            "Load Session",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.fk2session",
            true
        );

        auto flags = juce::FileBrowserComponent::openMode
                   | juce::FileBrowserComponent::canSelectFiles;

        sessionChooser->launchAsync(flags, [this](const juce::FileChooser& fc) {
            auto result = fc.getResult();
            if (result.existsAsFile()) {
                currentSessionFile = result;
                loadSessionFromFile(result);
            }
        });
    }
};
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| Blocking file dialogs | Async `launchAsync()` | JUCE 5.x | Required on macOS/iOS, non-blocking UI |
| XML for everything | JSON where appropriate | Ongoing | Human-readable config, matches web tools |
| Manual resize tracking | `StretchableLayoutManager` | Long-standing | Consistent resize behavior |

**Deprecated/outdated:**
- `FileChooser::browseForFileToSave()` blocking version - use `launchAsync()` instead

## Open Questions

Things that couldn't be fully resolved:

1. **Directory Drag-Drop Behavior**
   - What we know: Can detect directory drop via `File::isDirectory()`
   - What's unclear: Should recursively scan subdirectories? What depth limit?
   - Recommendation: Scan one level deep (top-level folder only), skip nested folders

2. **Session Auto-Save Frequency**
   - What we know: Auto-save only when session file exists
   - What's unclear: On every change? Debounced? Timer-based?
   - Recommendation: Debounced - save 2 seconds after last change, cancel pending on new change

3. **Track List A/B Badge Implementation**
   - What we know: Need to show which deck a track is loaded on
   - What's unclear: Custom cell component vs. paint overlay? Live update frequency?
   - Recommendation: Custom component in refreshComponentForCell, update on deck load events

## Sources

### Primary (HIGH confidence)
- [JUCE TableListBox Tutorial](https://juce.com/tutorials/tutorial_table_list_box) - Column setup, model implementation
- [JUCE JSON Class Reference](https://docs.juce.com/master/classJSON.html) - JSON::parse, JSON::toString
- [JUCE ListBoxModel Reference](https://docs.juce.com/master/classListBoxModel.html) - deleteKeyPressed, cellDoubleClicked
- [JUCE StretchableLayoutManager Reference](https://docs.juce.com/master/classStretchableLayoutManager.html) - Resizable panels
- [JUCE FileChooser Reference](https://docs.juce.com/master/classjuce_1_1FileChooser.html) - Async file dialogs
- Existing codebase: `src/audio/TrackMetadata.cpp` - JSON serialization pattern
- Existing codebase: `src/ui/ScrollingWaveform.cpp` - Context menu pattern
- Existing codebase: `src/ui/DeckComponent.cpp` - FileDragAndDropTarget pattern

### Secondary (MEDIUM confidence)
- [juce-draggableListBox GitHub](https://github.com/getdunne/juce-draggableListBox) - Reorderable list implementation

### Tertiary (LOW confidence)
- None - all patterns verified with official docs or existing codebase

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH - Uses only JUCE modules already in project
- Architecture: HIGH - Extends existing patterns from codebase
- Pitfalls: HIGH - Based on JUCE docs and existing implementation experience

**Research date:** 2026-01-26
**Valid until:** 2026-02-26 (30 days - stable domain, JUCE patterns well-established)
