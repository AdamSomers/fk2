---
phase: quick-001
plan: 01
type: execute
wave: 1
depends_on: []
files_modified:
  - src/MainComponent.cpp
  - src/ui/DeckComponent.cpp
  - src/ui/SyncButton.cpp
  - src/ui/SyncButton.h
autonomous: true
---

<objective>
Fix UI sizing issues: reduce window height, fix truncated SYNC button, and improve control row proportions.

Purpose: The current UI has visual issues - excess empty space below the crossfader, SYNC button text truncated to "SY...", and uneven button proportions in the transport row.

Output: Cleaner, more compact UI with all button labels fully visible and proportional layout.
</objective>

<context>
@src/MainComponent.cpp - Window size (line 41: setSize(1200, 700))
@src/ui/DeckComponent.cpp - Transport row layout (resized() method)
@src/ui/SyncButton.cpp - SYNC/M button implementation
@src/ui/SyncButton.h - Uses ToggleButton which causes truncation
</context>

<tasks>

<task type="auto">
  <name>Task 1: Reduce window height and fix control row layout</name>
  <files>
    - src/MainComponent.cpp
    - src/ui/DeckComponent.cpp
  </files>
  <action>
1. In MainComponent.cpp line 41, reduce window height from 700 to 600:
   ```cpp
   setSize(1200, 600);
   ```

2. In DeckComponent.cpp resized() method (around line 361-368), adjust the transport row layout:
   - Change syncWidth from 80 to 90 (give SYNC+M more room)
   - Change resetWidth from 55 to 50 (slightly smaller Reset button)
   - Add a maximum width constraint for transportControls (play/pause) of 100px

   Replace the transport row section with:
   ```cpp
   // Transport row: sync button, play/pause button, and reset button
   auto transportRow = area.removeFromTop(transportHeight);
   constexpr int resetWidth = 50;
   constexpr int syncWidth = 90;
   constexpr int playMaxWidth = 100;
   resetBpmButton.setBounds(transportRow.removeFromRight(resetWidth));
   transportRow.removeFromRight(gap);
   syncButton.setBounds(transportRow.removeFromLeft(syncWidth));
   transportRow.removeFromLeft(gap);
   // Constrain play/pause button width
   int playWidth = juce::jmin(transportRow.getWidth(), playMaxWidth);
   int playX = transportRow.getX() + (transportRow.getWidth() - playWidth) / 2;
   transportControls.setBounds(playX, transportRow.getY(), playWidth, transportRow.getHeight());
   ```
  </action>
  <verify>Build with `cd /Users/adam/projects/fk2/build && cmake --build .` - should compile without errors</verify>
  <done>Window is 600px tall instead of 700px. Play/pause button constrained to max 100px width and centered in available space.</done>
</task>

<task type="auto">
  <name>Task 2: Fix SYNC button truncation by using TextButton instead of ToggleButton</name>
  <files>
    - src/ui/SyncButton.h
    - src/ui/SyncButton.cpp
  </files>
  <action>
The root cause of "SY..." truncation is that ToggleButton includes a checkbox graphic that consumes space before the text. Replace with TextButton and manage toggle state manually.

1. In SyncButton.h:
   - Change `juce::ToggleButton syncToggle { "SYNC" };` to `juce::TextButton syncToggle { "SYNC" };`
   - Add `bool syncEnabled_ = false;` member variable
   - Update `isSyncEnabled()` to return `syncEnabled_` instead of `syncToggle.getToggleState()`

2. In SyncButton.cpp constructor:
   - Remove `syncToggle.setClickingTogglesState(true);`
   - Change the onClick handler to manually toggle state:
     ```cpp
     syncToggle.onClick = [this]()
     {
         syncEnabled_ = !syncEnabled_;
         updateSyncButtonAppearance();
         if (onSyncToggled)
             onSyncToggled(syncEnabled_);
     };
     ```
   - Change initial styling from ToggleButton colors to TextButton colors:
     ```cpp
     syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
     syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
     ```

3. In setSyncEnabled():
   - Change `syncToggle.setToggleState(enabled, juce::dontSendNotification);` to `syncEnabled_ = enabled;`

4. In updateSyncButtonAppearance():
   - Change `syncToggle.getToggleState()` to `syncEnabled_`
   - Update to use TextButton colors instead of ToggleButton colors:
     ```cpp
     if (syncEnabled_)
     {
         syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff00bfff));
         syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::white);
     }
     else
     {
         syncToggle.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff2a2a2a));
         syncToggle.setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
     }
     ```

5. In resized(), adjust proportions for better SYNC/M balance:
   - Change syncWidth from 60% to 65%: `int syncWidth = static_cast<int>(area.getWidth() * 0.65f);`
  </action>
  <verify>Build with `cd /Users/adam/projects/fk2/build && cmake --build .` - should compile without errors. Launch app and verify SYNC button shows full "SYNC" text, not "SY..."</verify>
  <done>SYNC button displays full text without truncation. Button changes to blue when sync is enabled. M button still shows orange when deck is master.</done>
</task>

</tasks>

<verification>
1. Build succeeds: `cd /Users/adam/projects/fk2/build && cmake --build .`
2. Launch application and verify:
   - Window height reduced (less empty space below crossfader)
   - SYNC button shows full "SYNC" text on both decks
   - Play/Pause button is narrower (not stealing space)
   - Control row (SYNC/M/PLAY/Reset) has proportional layout
3. Functional test: Click SYNC button, verify it toggles blue/grey state
</verification>

<success_criteria>
- Window is 600px tall (reduced from 700px)
- SYNC button text fully visible (not truncated)
- Play/Pause button constrained to reasonable width
- All sync/master functionality still works correctly
</success_criteria>
