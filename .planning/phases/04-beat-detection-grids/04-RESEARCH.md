# Phase 4: Beat Detection + Grids - Research

**Researched:** 2026-01-22
**Domain:** BPM detection, beat grid generation, and interactive grid editing
**Confidence:** HIGH

## Summary

This phase implements automatic BPM detection when tracks load, beat grid generation and display on the scrolling waveform, and user editing of grids (spacing adjustment, offset shifting, downbeat setting). The implementation uses MiniBPM for BPM estimation, custom beat grid calculation from BPM and phase offset, and JUCE's ComponentDragger pattern for responsive marker dragging.

MiniBPM is the right choice for this project: it's a single C++ file with zero dependencies, handles fixed-tempo music well (ideal for psytrance at 140-150 BPM), and provides `getTempoCandidates()` which returns ranked tempo estimates for deriving confidence. Beat grid generation is straightforward calculation: given BPM and first beat position (phase offset), compute beat times at regular intervals. The UI requires careful attention to responsiveness: grid editing must feel immediate with no perceived lag.

**Primary recommendation:** Use MiniBPM for BPM detection (analyze on file load, blocking), implement custom BeatGrid class storing BPM + phase offset + downbeat position, render beat markers as vertical lines in ScrollingWaveform, and use ComponentDragger patterns for marker interaction. Persist all data to JSON sidecar files (.fk2) immediately on any edit.

## Standard Stack

The established libraries/tools for this domain:

### Core

| Library | Version | Purpose | Why Standard |
|---------|---------|---------|--------------|
| MiniBPM | 1.0 | BPM detection | Single C++ file, zero dependencies, GPL-2.0 (commercial available), proven 2007-2025 |
| juce::JSON | (JUCE module) | Sidecar file I/O | Built-in JSON parsing, no external dependency |
| std::atomic | C++17 | Lock-free BPM/grid access | Audio thread may need grid data for future sync features |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| juce::ComponentDragger | 8.x | Marker drag interaction | Grid editing, responsive dragging |
| juce::PopupMenu | 8.x | Context menu for downbeat | Right-click "Set as beat 1" |
| juce::Label | 8.x | Editable BPM display | Click-to-edit BPM value |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| MiniBPM | aubio | aubio is GPL-3.0, more complex, provides real-time beat tracking (not needed for fixed-tempo psytrance) |
| MiniBPM | Essentia | AGPL-3.0 problematic for commercial, overkill for BPM-only detection |
| JSON sidecar | Embedded metadata | WAV doesn't support metadata, sidecar travels with file, forward-compatible |
| JSON sidecar | SQLite database | Database adds complexity, sidecar is simpler and more portable |

**Installation:**

MiniBPM is two files to copy into the project:
```
lib/
  minibpm/
    MiniBpm.h
    MiniBpm.cpp
```

Add to CMakeLists.txt:
```cmake
target_sources(${PROJECT_NAME} PRIVATE
    lib/minibpm/MiniBpm.h
    lib/minibpm/MiniBpm.cpp
)
```

## Architecture Patterns

### Recommended Project Structure

```
src/
├── audio/
│   ├── BpmDetector.h/cpp       # MiniBPM wrapper, runs analysis
│   ├── BeatGrid.h/cpp          # Beat grid data model + calculation
│   └── TrackMetadata.h/cpp     # Sidecar file read/write
├── ui/
│   ├── BPMDisplay.h/cpp        # Extended: click-to-edit, confidence indicator
│   ├── ScrollingWaveform.h/cpp # Extended: beat grid overlay + editing
│   └── BeatMarker.h/cpp        # Draggable beat marker component (if needed)
```

### Pattern 1: BPM Detection on Load (Blocking)

**What:** Analyze entire track for BPM before making playback available
**When to use:** Per user decision - show BPM result before playback available
**Example:**

```cpp
// BpmDetector.h
#include "MiniBpm.h"

struct BpmResult {
    double bpm;           // Estimated BPM (e.g., 145.0)
    double confidence;    // 0.0-1.0 derived from candidate spread
    bool lowConfidence;   // True if user should verify
};

class BpmDetector {
public:
    // Blocking analysis - call from message thread during file load
    BpmResult analyze(juce::AudioFormatReader* reader);

private:
    // Derive confidence from getTempoCandidates() spread
    double calculateConfidence(const std::vector<double>& candidates);
};

// BpmDetector.cpp
BpmResult BpmDetector::analyze(juce::AudioFormatReader* reader) {
    breakfastquay::MiniBPM bpm(static_cast<float>(reader->sampleRate));
    bpm.setBPMRange(55.0f, 190.0f);  // Reasonable DJ range

    // Read entire file into mono buffer (MiniBPM requires single channel)
    const int totalSamples = static_cast<int>(reader->lengthInSamples);
    juce::AudioBuffer<float> buffer(1, totalSamples);

    reader->read(&buffer, 0, totalSamples, 0, true, false);  // Left channel only

    // Process
    double estimatedBpm = bpm.estimateTempoOfSamples(
        buffer.getReadPointer(0), totalSamples);

    // Get candidates for confidence calculation
    std::vector<double> candidates = bpm.getTempoCandidates();

    double conf = calculateConfidence(candidates);
    bool lowConf = conf < 0.7;  // Threshold for "?" indicator

    return { estimatedBpm, conf, lowConf };
}

double BpmDetector::calculateConfidence(const std::vector<double>& candidates) {
    if (candidates.size() < 2) return 1.0;  // Single candidate = high confidence

    // Compare top candidate strength to runner-up
    // If top is much stronger than second, high confidence
    double top = candidates[0];
    double second = candidates[1];

    // Candidates are ranked by likelihood - if second is far from top,
    // confidence is high. Use ratio of closeness.
    double diff = std::abs(top - second);
    double avgBpm = (top + second) / 2.0;
    double normalizedDiff = diff / avgBpm;

    // If difference is small (<2%), tempos are similar = lower confidence
    // If difference is large (>10%), clear winner = high confidence
    return juce::jlimit(0.0, 1.0, normalizedDiff * 10.0);
}
```

### Pattern 2: Beat Grid Data Model

**What:** Store BPM, phase offset, and downbeat position; calculate beat times
**When to use:** Core data structure for beat grid feature
**Example:**

```cpp
// BeatGrid.h
class BeatGrid {
public:
    BeatGrid() = default;
    BeatGrid(double bpm, double firstBeatTime, int downbeatPosition = 0);

    // Core properties
    double getBpm() const { return bpm; }
    double getFirstBeatTime() const { return firstBeatTime; }
    int getDownbeatPosition() const { return downbeatPosition; }

    // Modification (triggers listener callback)
    void setBpm(double newBpm);
    void setFirstBeatTime(double time);
    void setDownbeatPosition(int position);
    void shiftGrid(double deltaSeconds);

    // Calculation
    double getBeatTimeAt(int beatIndex) const;
    int getBeatIndexAtTime(double time) const;
    std::vector<double> getBeatsInRange(double startTime, double endTime) const;

    // Downbeat detection (which beats are "beat 1")
    bool isDownbeat(int beatIndex) const;
    int getDownbeatIndex(int beatIndex) const;  // Which downbeat this beat belongs to

    // Listener for changes (auto-save)
    struct Listener {
        virtual ~Listener() = default;
        virtual void beatGridChanged(const BeatGrid& grid) = 0;
    };
    void addListener(Listener* l);
    void removeListener(Listener* l);

private:
    double bpm = 120.0;
    double firstBeatTime = 0.0;  // Phase offset in seconds
    int downbeatPosition = 0;    // Which beat (0-3 for 4/4) is "beat 1"
    int beatsPerBar = 4;         // Always 4 for this app (4/4 time)

    std::vector<Listener*> listeners;
    void notifyListeners();
};

// BeatGrid.cpp
double BeatGrid::getBeatTimeAt(int beatIndex) const {
    double beatPeriod = 60.0 / bpm;
    return firstBeatTime + (beatIndex * beatPeriod);
}

int BeatGrid::getBeatIndexAtTime(double time) const {
    if (bpm <= 0.0) return 0;
    double beatPeriod = 60.0 / bpm;
    return static_cast<int>(std::round((time - firstBeatTime) / beatPeriod));
}

std::vector<double> BeatGrid::getBeatsInRange(double startTime, double endTime) const {
    std::vector<double> beats;
    if (bpm <= 0.0) return beats;

    double beatPeriod = 60.0 / bpm;
    int startIndex = static_cast<int>(std::floor((startTime - firstBeatTime) / beatPeriod));
    int endIndex = static_cast<int>(std::ceil((endTime - firstBeatTime) / beatPeriod));

    for (int i = startIndex; i <= endIndex; ++i) {
        double beatTime = getBeatTimeAt(i);
        if (beatTime >= startTime && beatTime <= endTime) {
            beats.push_back(beatTime);
        }
    }
    return beats;
}

bool BeatGrid::isDownbeat(int beatIndex) const {
    // Adjust for downbeat position offset
    int adjustedIndex = beatIndex - downbeatPosition;
    return (adjustedIndex % beatsPerBar) == 0;
}
```

### Pattern 3: JSON Sidecar File Format

**What:** Persist track metadata to .fk2 JSON file alongside audio file
**When to use:** On any BPM/grid change, on track load (read existing)
**Example:**

```cpp
// TrackMetadata.h
struct TrackMetadata {
    // BPM and beat grid
    double bpm = 0.0;
    double firstBeatTime = 0.0;
    int downbeatPosition = 0;
    bool bpmUserEdited = false;    // True if user manually entered BPM
    double bpmConfidence = 0.0;    // From detection

    // Reserved for future phases
    // std::vector<CuePoint> cuePoints;

    // File operations
    static juce::File getSidecarPath(const juce::File& audioFile);
    static TrackMetadata loadFromFile(const juce::File& sidecarFile);
    void saveToFile(const juce::File& sidecarFile) const;
};

// TrackMetadata.cpp
juce::File TrackMetadata::getSidecarPath(const juce::File& audioFile) {
    return audioFile.getSiblingFile(audioFile.getFileNameWithoutExtension() + ".fk2");
}

TrackMetadata TrackMetadata::loadFromFile(const juce::File& sidecarFile) {
    TrackMetadata metadata;

    if (!sidecarFile.existsAsFile())
        return metadata;

    auto jsonText = sidecarFile.loadFileAsString();
    auto json = juce::JSON::parse(jsonText);

    if (json.isObject()) {
        metadata.bpm = json.getProperty("bpm", 0.0);
        metadata.firstBeatTime = json.getProperty("firstBeatTime", 0.0);
        metadata.downbeatPosition = json.getProperty("downbeatPosition", 0);
        metadata.bpmUserEdited = json.getProperty("bpmUserEdited", false);
        metadata.bpmConfidence = json.getProperty("bpmConfidence", 0.0);
    }

    return metadata;
}

void TrackMetadata::saveToFile(const juce::File& sidecarFile) const {
    auto* obj = new juce::DynamicObject();
    obj->setProperty("version", 1);  // Format version for forward compatibility
    obj->setProperty("bpm", bpm);
    obj->setProperty("firstBeatTime", firstBeatTime);
    obj->setProperty("downbeatPosition", downbeatPosition);
    obj->setProperty("bpmUserEdited", bpmUserEdited);
    obj->setProperty("bpmConfidence", bpmConfidence);

    juce::var json(obj);
    sidecarFile.replaceWithText(juce::JSON::toString(json, true));
}
```

### Pattern 4: Beat Grid Rendering in ScrollingWaveform

**What:** Draw vertical lines at beat positions, thicker for downbeats
**When to use:** In ScrollingWaveform::paint() after waveform drawing
**Example:**

```cpp
// In ScrollingWaveform (extended)
void ScrollingWaveform::paint(juce::Graphics& g) {
    // ... existing waveform drawing code ...

    // Draw beat grid if available
    if (beatGrid != nullptr && beatGrid->getBpm() > 0.0) {
        drawBeatGrid(g);
    }

    // ... existing playhead drawing code ...
}

void ScrollingWaveform::drawBeatGrid(juce::Graphics& g) {
    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();
    double visibleDuration = visibleEnd - visibleStart;

    auto beats = beatGrid->getBeatsInRange(visibleStart, visibleEnd);

    for (size_t i = 0; i < beats.size(); ++i) {
        double beatTime = beats[i];
        double normalizedX = (beatTime - visibleStart) / visibleDuration;
        int x = static_cast<int>(normalizedX * bounds.getWidth());

        // Determine if this is a downbeat
        int beatIndex = beatGrid->getBeatIndexAtTime(beatTime);
        bool isDownbeat = beatGrid->isDownbeat(beatIndex);

        if (isDownbeat) {
            // Downbeat: thicker, brighter
            g.setColour(beatMarkerColour.withAlpha(0.9f));
            g.drawVerticalLine(x - 1, bounds.getY(), bounds.getBottom());
            g.drawVerticalLine(x, bounds.getY(), bounds.getBottom());
            g.drawVerticalLine(x + 1, bounds.getY(), bounds.getBottom());
        } else {
            // Regular beat: thinner, more subtle
            g.setColour(beatMarkerColour.withAlpha(0.5f));
            g.drawVerticalLine(x, bounds.getY(), bounds.getBottom());
        }
    }
}
```

### Pattern 5: Beat Marker Drag Interaction

**What:** Drag beat markers to shift grid offset or stretch BPM
**When to use:** Grid editing - responsive marker manipulation
**Example:**

```cpp
// ScrollingWaveform extended for interaction
class ScrollingWaveform : public juce::Component {
public:
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu() && beatGrid != nullptr) {
            showBeatContextMenu(e);
            return;
        }

        // Check if clicking on a beat marker
        int beatIndex = findBeatAtPosition(e.x);
        if (beatIndex >= 0) {
            draggedBeatIndex = beatIndex;
            dragStartX = e.x;
            dragStartTime = beatGrid->getFirstBeatTime();
            isDragging = true;
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (!isDragging || beatGrid == nullptr) return;

        double deltaX = e.x - dragStartX;
        double visibleDuration = getVisibleEnd() - getVisibleStart();
        double deltaTime = (deltaX / getWidth()) * visibleDuration;

        if (e.mods.isShiftDown()) {
            // Shift+drag: adjust BPM (stretch grid)
            // Calculate new BPM based on drag distance
            double originalBpm = beatGrid->getBpm();
            double stretchFactor = 1.0 + (deltaX / getWidth()) * 0.1;  // 10% range
            double newBpm = originalBpm * stretchFactor;
            newBpm = juce::jlimit(55.0, 190.0, newBpm);
            beatGrid->setBpm(newBpm);
        } else {
            // Regular drag: shift entire grid offset
            double newFirstBeat = dragStartTime + deltaTime;
            beatGrid->setFirstBeatTime(newFirstBeat);
        }

        repaint();
    }

    void mouseUp(const juce::MouseEvent&) override {
        isDragging = false;
        draggedBeatIndex = -1;
    }

private:
    int findBeatAtPosition(int x) const {
        if (beatGrid == nullptr) return -1;

        double visibleStart = getVisibleStart();
        double visibleEnd = getVisibleEnd();
        double visibleDuration = visibleEnd - visibleStart;

        auto beats = beatGrid->getBeatsInRange(visibleStart, visibleEnd);
        for (size_t i = 0; i < beats.size(); ++i) {
            double normalizedX = (beats[i] - visibleStart) / visibleDuration;
            int beatX = static_cast<int>(normalizedX * getWidth());
            if (std::abs(x - beatX) < 5) {  // 5px hit zone
                return beatGrid->getBeatIndexAtTime(beats[i]);
            }
        }
        return -1;
    }

    void showBeatContextMenu(const juce::MouseEvent& e) {
        int beatIndex = findBeatAtPosition(e.x);
        if (beatIndex < 0) return;

        juce::PopupMenu menu;
        menu.addItem("Set as beat 1", [this, beatIndex]() {
            // Calculate new downbeat position
            int currentDownbeat = beatGrid->getDownbeatPosition();
            int newDownbeat = (beatIndex % 4);  // 4/4 time
            beatGrid->setDownbeatPosition(newDownbeat);
        });

        menu.showMenuAsync(juce::PopupMenu::Options());
    }

    bool isDragging = false;
    int draggedBeatIndex = -1;
    int dragStartX = 0;
    double dragStartTime = 0.0;
    BeatGrid* beatGrid = nullptr;  // Not owned
};
```

### Pattern 6: Clickable/Editable BPM Display

**What:** Click BPM display to manually enter/override value
**When to use:** User wants to correct detected BPM
**Example:**

```cpp
// BPMDisplay extended
class BPMDisplay : public juce::Component,
                   public juce::Label::Listener {
public:
    BPMDisplay() {
        bpmLabel.setEditable(false, true);  // Not directly editable, double-click to edit
        bpmLabel.addListener(this);
        addAndMakeVisible(bpmLabel);

        confidenceIndicator.setVisible(false);
        addAndMakeVisible(confidenceIndicator);
    }

    void setLowConfidence(bool isLow) {
        confidenceIndicator.setVisible(isLow);
        // Show "?" indicator when confidence is low
        if (isLow) {
            confidenceIndicator.setText("?", juce::dontSendNotification);
            confidenceIndicator.setColour(juce::Label::textColourId,
                                          juce::Colour(0xffffaa00));  // Warning orange
        }
        resized();
    }

    void labelTextChanged(juce::Label* label) override {
        if (label == &bpmLabel) {
            // User finished editing
            double newBpm = bpmLabel.getText().getDoubleValue();
            if (newBpm >= 55.0 && newBpm <= 190.0) {
                baseBPM = newBpm;
                if (onBpmManuallyChanged)
                    onBpmManuallyChanged(newBpm);
            } else {
                // Revert to previous value
                updateLabel();
            }
        }
    }

    std::function<void(double)> onBpmManuallyChanged;

private:
    juce::Label bpmLabel;
    juce::Label confidenceIndicator;  // Shows "?" for low confidence
};
```

### Anti-Patterns to Avoid

- **Analyzing BPM on audio thread:** Never call MiniBPM from getNextAudioBlock(). Analysis is blocking and CPU-intensive. Run on message thread during file load.

- **Re-analyzing on every grid edit:** Only re-run MiniBPM on explicit "reset" button. Grid edits just modify offset/BPM values.

- **Storing beat times instead of calculating:** Don't store vector of all beat times. Store BPM + offset and calculate as needed. More memory efficient and allows infinite grid.

- **Immediate file writes on every drag:** Use debouncing. Save sidecar file after drag ends (mouseUp), not on every mouseDrag event.

- **Allocating in beat grid queries:** getBeatsInRange() returns vector by value. Consider pre-allocated array if called frequently in paint().

## Don't Hand-Roll

Problems that look simple but have existing solutions:

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| BPM detection | Custom autocorrelation | MiniBPM | Proven algorithm, handles edge cases, zero dependencies |
| JSON parsing | Custom parser | juce::JSON | Built-in, handles escaping, error cases |
| Drag interaction | Custom mouse tracking | ComponentDragger pattern | Handles constraints, coordinate transforms |
| Context menu | Custom popup component | juce::PopupMenu | Native look, keyboard support, positioning |
| Editable label | TextEditor swap-in | juce::Label::setEditable | Built-in editor transition, focus handling |
| Debouncing saves | Custom timer logic | juce::Timer with lambda | Cleaner, handles edge cases |

**Key insight:** Beat grid is fundamentally simple math (BPM + offset = beat times). The complexity is in the interaction (responsive editing, good UX) and reliability (always saving, not losing data). Focus effort on polishing interaction, not reinventing detection algorithms.

## Common Pitfalls

### Pitfall 1: BPM Octave Errors

**What goes wrong:** MiniBPM detects 72 BPM instead of 144 BPM (or vice versa)
**Why it happens:** Tempo estimation can confuse half-time and double-time
**How to avoid:**
- Set sensible BPM range for DJ music: `setBPMRange(55.0f, 190.0f)`
- For psytrance specifically (140-150 range), could narrow further
- Show detected BPM clearly so user notices errors
- Make manual correction easy (one click to edit)
**Warning signs:** BPM appears to be exactly half or double expected value

### Pitfall 2: Grid Phase Offset Drift

**What goes wrong:** Beat grid slowly drifts out of sync with actual beats
**Why it happens:** Small BPM error accumulates over long track (5-10 minute tracks)
**How to avoid:**
- Don't just detect BPM - also detect first beat position
- Allow user to adjust both BPM AND offset
- Consider using onset detection for first beat (energy spike at track start)
**Warning signs:** Grid aligns at start but is off by end of track

### Pitfall 3: Sidecar File Race Conditions

**What goes wrong:** Sidecar file corrupted or partially written
**Why it happens:** Saving while another save is in progress, or crash during save
**How to avoid:**
- Write to temp file, then atomic rename
- Add format version to detect old/corrupt files
- On load failure, treat as no metadata (re-analyze)
**Warning signs:** Corrupt JSON, missing fields, parse errors

### Pitfall 4: Sluggish Grid Editing

**What goes wrong:** Noticeable lag when dragging beat markers
**Why it happens:** Repaint too slow, or doing expensive work in mouseDrag
**How to avoid:**
- Repaint only the waveform area, not entire UI
- Don't recalculate all beat positions on every drag - just shift offset
- Use dirty flag to avoid unnecessary repaints
- Consider drawing beat markers to cached image
**Warning signs:** Mouse movement doesn't feel 1:1 with marker movement

### Pitfall 5: BPM Analysis Freezes UI

**What goes wrong:** App becomes unresponsive during file load
**Why it happens:** BPM analysis runs on message thread, blocks UI
**How to avoid:**
- Per user decision, blocking analysis is acceptable ("show BPM before playback")
- But consider showing "Analyzing..." feedback
- For very long files, could analyze first 30-60 seconds only
- Or move to background thread with progress callback
**Warning signs:** Window doesn't redraw during file load, feels frozen

### Pitfall 6: Confidence Calculation Unreliable

**What goes wrong:** High confidence on wrong BPM, low confidence on correct BPM
**Why it happens:** Simple confidence metric doesn't capture all failure modes
**How to avoid:**
- Use getTempoCandidates() spread as one signal, not only signal
- Consider tempo plausibility (psytrance 140-150 range is strong prior)
- When multiple candidates are close (e.g., 144 vs 145), that's high confidence
- When candidates are half/double (72 vs 144), that's low confidence
**Warning signs:** Confidence indicator doesn't match user experience

## Code Examples

Verified patterns from official sources:

### Complete BPM Detection Integration

```cpp
// In DeckComponent::loadTrack() - integrate BPM detection

void DeckComponent::loadTrack(const juce::File& file) {
    // ... existing format validation ...

    if (deckAudioSource->loadFile(file)) {
        // Load or create track metadata
        auto sidecarPath = TrackMetadata::getSidecarPath(file);
        auto metadata = TrackMetadata::loadFromFile(sidecarPath);

        if (metadata.bpm <= 0.0) {
            // No existing BPM - run detection
            auto* reader = formatManager.createReaderFor(file);
            if (reader != nullptr) {
                BpmDetector detector;
                auto result = detector.analyze(reader);
                delete reader;

                metadata.bpm = result.bpm;
                metadata.bpmConfidence = result.confidence;
                metadata.firstBeatTime = 0.0;  // Default to track start
                metadata.saveToFile(sidecarPath);
            }
        }

        // Apply metadata to UI
        bpmDisplay.setBaseBPM(metadata.bpm);
        bpmDisplay.setLowConfidence(metadata.bpmConfidence < 0.7);

        // Initialize beat grid
        beatGrid = BeatGrid(metadata.bpm, metadata.firstBeatTime,
                            metadata.downbeatPosition);

        // Pass beat grid reference to waveform
        if (waveformView != nullptr) {
            waveformView->setBeatGrid(&beatGrid);
        }

        // ... rest of existing loadTrack code ...
    }
}
```

### First Beat Detection (Simple Energy-Based)

```cpp
// Simple first beat detection - find first significant energy spike
double BpmDetector::findFirstBeat(juce::AudioFormatReader* reader,
                                   double bpm) {
    const int windowSizeSamples = 1024;
    const int hopSizeSamples = 256;
    const double sampleRate = reader->sampleRate;

    juce::AudioBuffer<float> buffer(1, windowSizeSamples);
    std::vector<float> energyProfile;

    // Scan first 10 seconds
    int maxSamples = static_cast<int>(10.0 * sampleRate);
    int numWindows = maxSamples / hopSizeSamples;

    for (int i = 0; i < numWindows; ++i) {
        int startSample = i * hopSizeSamples;
        reader->read(&buffer, 0, windowSizeSamples, startSample, true, false);

        float energy = buffer.getRMSLevel(0, 0, windowSizeSamples);
        energyProfile.push_back(energy);
    }

    // Find first significant spike (above threshold)
    float maxEnergy = *std::max_element(energyProfile.begin(), energyProfile.end());
    float threshold = maxEnergy * 0.3f;  // 30% of max

    for (size_t i = 0; i < energyProfile.size(); ++i) {
        if (energyProfile[i] > threshold) {
            // This is roughly where the first beat is
            double timeSeconds = (i * hopSizeSamples) / sampleRate;

            // Quantize to beat grid
            double beatPeriod = 60.0 / bpm;
            double quantizedTime = std::round(timeSeconds / beatPeriod) * beatPeriod;
            return quantizedTime;
        }
    }

    return 0.0;  // Default to track start
}
```

### Fine-Tune BPM Buttons

```cpp
// +/- buttons for fine BPM adjustment
class BpmFineControls : public juce::Component {
public:
    BpmFineControls() {
        plusButton.setButtonText("+");
        minusButton.setButtonText("-");

        plusButton.onClick = [this]() { adjustBpm(0.1); };
        minusButton.onClick = [this]() { adjustBpm(-0.1); };

        addAndMakeVisible(plusButton);
        addAndMakeVisible(minusButton);
    }

    void adjustBpm(double delta) {
        if (onBpmAdjust)
            onBpmAdjust(delta);
    }

    std::function<void(double)> onBpmAdjust;

private:
    juce::TextButton plusButton, minusButton;
};
```

### Reset Button (Re-analyze)

```cpp
void DeckComponent::resetBeatGrid() {
    if (!currentFile.existsAsFile()) return;

    // Re-run BPM detection
    auto* reader = formatManager.createReaderFor(currentFile);
    if (reader != nullptr) {
        BpmDetector detector;
        auto result = detector.analyze(reader);
        delete reader;

        // Update beat grid
        beatGrid.setBpm(result.bpm);
        beatGrid.setFirstBeatTime(0.0);  // Reset offset
        beatGrid.setDownbeatPosition(0); // Reset downbeat

        // Update UI
        bpmDisplay.setBaseBPM(result.bpm);
        bpmDisplay.setLowConfidence(result.lowConfidence);

        // Save to sidecar
        TrackMetadata metadata;
        metadata.bpm = result.bpm;
        metadata.firstBeatTime = 0.0;
        metadata.downbeatPosition = 0;
        metadata.bpmConfidence = result.confidence;
        metadata.bpmUserEdited = false;
        metadata.saveToFile(TrackMetadata::getSidecarPath(currentFile));

        // Trigger waveform repaint
        if (waveformView != nullptr)
            waveformView->repaint();
    }
}
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| Manual BPM entry | Auto-detection with manual override | Standard practice | Better UX, less prep work |
| Fixed beat grid | Editable grid with undo | Modern DAWs/DJ software | User can correct errors |
| Database storage | Sidecar files | XMP standard, DJ software | Metadata travels with files |
| Complex onset detection | BPM + simple phase alignment | For fixed-tempo music | Simpler, sufficient for target genre |

**Deprecated/outdated:**

- Complex multi-algorithm BPM voting: Overkill for fixed-tempo music. MiniBPM's single-pass is sufficient.
- Storing raw beat timestamps: Wastes storage, makes editing harder. Store BPM + offset.
- Modal dialogs for BPM edit: Inline editing is smoother UX.

## Open Questions

Things that couldn't be fully resolved:

1. **MiniBPM confidence metric reliability**
   - What we know: getTempoCandidates() returns ranked estimates
   - What's unclear: Best formula for converting to 0-1 confidence score
   - Recommendation: Start with simple spread-based metric, tune threshold based on testing

2. **Optimal first beat detection**
   - What we know: Energy-based detection works for tracks with clear intro
   - What's unclear: Handling tracks that start with vocals or ambient sounds
   - Recommendation: Use simple energy threshold for v1, improve if users report issues

3. **Memory usage for long tracks**
   - What we know: MiniBPM requires full file in memory for analysis
   - What's unclear: Impact on 10+ minute psytrance tracks (50-100MB audio buffers)
   - Recommendation: Analyze first 60 seconds only for BPM (tempo is fixed), note in docs

4. **Grid editing UX refinement**
   - What we know: Drag to shift, Shift+drag to stretch is common pattern
   - What's unclear: Whether users prefer this or separate "lock" mode
   - Recommendation: Implement pattern, gather feedback, iterate

## Sources

### Primary (HIGH confidence)

- [MiniBPM GitHub](https://github.com/breakfastquay/minibpm) - API, integration, getTempoCandidates()
- [MiniBPM Official](https://breakfastquay.com/minibpm/) - Feature description, licensing
- [JUCE Label Documentation](https://docs.juce.com/master/classLabel.html) - setEditable() for click-to-edit
- [JUCE PopupMenu Documentation](https://docs.juce.com/master/classPopupMenu.html) - Context menu pattern
- [JUCE ComponentDragger](https://docs.juce.com/master/classComponentDragger.html) - Drag interaction pattern
- [JUCE JSON Documentation](https://docs.juce.com/master/classJSON.html) - Sidecar file I/O

### Secondary (MEDIUM confidence)

- [Mixxx Beat and Bar Edit Workflow](https://github.com/mixxxdj/mixxx/wiki/Beat-and-Bar-Edit-Workflow) - Grid editing patterns from mature DJ software
- [Mixxx Downbeats and Phrase Detection](https://github.com/mixxxdj/mixxx/wiki/Downbeats-And-Phrase-Detection) - Downbeat detection algorithms
- [DJ.Studio Beatgridding Guide](https://dj.studio/blog/dj-beatgridding) - User expectations for beat grid features
- [Essentia RhythmExtractor2013](https://essentia.upf.edu/tutorial_rhythm_beatdetection.html) - Confidence measure pattern (applied to MiniBPM)

### Tertiary (LOW confidence)

- [ISMIR Tempo Confidence Paper](https://archives.ismir.net/ismir2016/paper/000195.pdf) - Academic approach to confidence estimation
- [JUCE Forum: Draggable Markers](https://forum.juce.com/t/movable-draggable-rectangular-component/32066) - Community patterns for marker interaction

## Metadata

**Confidence breakdown:**

- Standard stack: HIGH - MiniBPM is explicitly chosen in STACK.md, well-documented
- Architecture: HIGH - Beat grid math is straightforward, patterns from Mixxx/Serato
- Pitfalls: MEDIUM - Based on DJ software patterns and common BPM detection issues
- Code examples: MEDIUM - Synthesized from API docs and patterns, not production-tested

**Research date:** 2026-01-22
**Valid until:** ~90 days (MiniBPM is stable, patterns are established)
