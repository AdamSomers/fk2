---
phase: quick
plan: 006
type: execute
wave: 1
depends_on: []
files_modified:
  - src/MainComponent.cpp
  - src/ui/DeckComponent.h
autonomous: true

must_haves:
  truths:
    - "Mixer bottom edge aligns with deck bottom edge"
    - "Crossfader is at same level as transport buttons"
    - "Track list grows when window is resized taller"
    - "Decks+mixer area maintains fixed height"
  artifacts:
    - path: "src/MainComponent.cpp"
      provides: "Fixed-height decks area with flex-grow track list"
    - path: "src/ui/DeckComponent.h"
      provides: "Static constant for deck height"
  key_links:
    - from: "MainComponent::resized()"
      to: "DeckComponent::kDeckHeight"
      via: "Fixed height assignment"
      pattern: "kDeckHeight"
---

<objective>
Fix mixer/deck vertical alignment and track list flex-grow behavior.

Purpose: The mixer currently extends lower than the decks (crossfader below transport buttons) and the track list does not grow when the window is resized taller.

Output: Decks+mixer in a fixed-height container with track list using remaining space.
</objective>

<execution_context>
@./.claude/get-shit-done/workflows/execute-plan.md
</execution_context>

<context>
@.planning/STATE.md

# Key files for layout changes
@src/MainComponent.cpp
@src/ui/DeckComponent.h
@src/ui/DeckComponent.cpp
@src/ui/MixerComponent.cpp
</context>

<tasks>

<task type="auto">
  <name>Task 1: Add deck height constant and fix MainComponent layout</name>
  <files>src/ui/DeckComponent.h, src/MainComponent.cpp</files>
  <action>
1. In DeckComponent.h, add a public static constant for the total deck height:
   ```cpp
   // Fixed deck height (10 margin + 30 top + 5 gap + 145 waveform + 5 gap + 86 info + 5 gap + 40 transport + 10 margin)
   static constexpr int kDeckHeight = 336;
   ```

2. In MainComponent::resized(), change the layout strategy:
   - After removing the top row (40px for settings button), calculate the decks area with FIXED height using DeckComponent::kDeckHeight
   - Remove the StretchableLayoutManager approach for vertical layout
   - Give decks+mixer the fixed kDeckHeight
   - Track list takes ALL remaining space (no max height limit, no proportional sizing)
   - Keep the resizer bar between decks area and track list

   New layout logic:
   ```cpp
   auto area = getLocalBounds();

   // Settings button row (top)
   auto topRow = area.removeFromTop(40);
   topRow.removeFromRight(10);
   settingsButton.setBounds(topRow.removeFromRight(80).reduced(0, 5));

   // Fixed-height decks+mixer area
   constexpr int resizerHeight = 5;
   auto decksArea = area.removeFromTop(DeckComponent::kDeckHeight);

   // Resizer bar
   auto resizerArea = area.removeFromTop(resizerHeight);
   resizerBar.setBounds(resizerArea);

   // Track list gets ALL remaining space (flex-grow behavior)
   trackListComponent.setBounds(area);

   // Dual-deck layout within decksArea: 40% Deck A | 20% Mixer | 40% Deck B
   auto deckAreaWidth = decksArea.getWidth();
   int deckWidth = static_cast<int>(deckAreaWidth * 0.4f);
   int mixerWidth = deckAreaWidth - (2 * deckWidth);

   deckComponentA.setBounds(decksArea.removeFromLeft(deckWidth));
   mixerComponent.setBounds(decksArea.removeFromLeft(mixerWidth));
   deckComponentB.setBounds(decksArea);
   ```

3. Since StretchableLayoutManager is no longer needed for the main layout, remove `verticalLayout` usage. Keep the resizerBar but it will be purely cosmetic (no interactive resizing). If future resizing is wanted, that can be added later.

4. Remove the trackListHeight member variable and its usage (lines 125-128 in current code).
  </action>
  <verify>Build succeeds with `cd /Users/adam/projects/fk2/build && cmake --build . 2>&1 | tail -20`</verify>
  <done>
- DeckComponent::kDeckHeight constant exists
- MainComponent::resized() uses fixed deck height
- Track list fills remaining space
- No compile errors
  </done>
</task>

<task type="checkpoint:human-verify" gate="blocking">
  <what-built>Fixed deck/mixer alignment and track list flex-grow layout</what-built>
  <how-to-verify>
1. Launch the app: `cd /Users/adam/projects/fk2/build && ./Fk2_artefacts/Debug/Fk2.app/Contents/MacOS/Fk2`
2. Verify mixer alignment: The crossfader should be at the SAME vertical level as the deck transport buttons (PLAY/CUE/Reset)
3. Resize window taller: The track list should grow to fill the space. The decks+mixer area should NOT grow.
4. Resize window shorter: The track list should shrink. The decks+mixer area should maintain its height (may clip if window too small).
  </how-to-verify>
  <resume-signal>Type "approved" or describe any issues with the alignment or resize behavior</resume-signal>
</task>

</tasks>

<verification>
- Build: `cd /Users/adam/projects/fk2/build && cmake --build .`
- Visual: Crossfader aligned with transport buttons, track list grows with window height
</verification>

<success_criteria>
- Mixer bottom aligns with deck bottom (crossfader at transport button level)
- Track list grows when window is resized taller
- Decks+mixer have fixed height that does not change with window resize
- No layout regression in deck or mixer components
</success_criteria>

<output>
After completion, create `.planning/quick/006-ui-layout-mixer-aligned-to-decks/006-SUMMARY.md`
</output>
