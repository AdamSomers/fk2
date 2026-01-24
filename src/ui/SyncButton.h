#pragma once

#include <JuceHeader.h>
#include <functional>

/**
 * SyncButton - Combined sync toggle and master indicator
 *
 * Shows SYNC toggle button and M (master) button side by side.
 * - SYNC button: toggles sync enable/disable (changes deck's tempo to match master)
 * - M button: sets this deck as tempo master
 *
 * Visual states:
 * - Sync off: SYNC button dim
 * - Sync on: SYNC button lit (blue)
 * - Master: M button lit (orange)
 */
class SyncButton : public juce::Component
{
public:
    SyncButton();
    ~SyncButton() override = default;

    // State setters (called from DeckComponent based on SyncManager state)
    void setSyncEnabled(bool enabled);
    void setIsMaster(bool isMaster);

    // State getters
    bool isSyncEnabled() const { return syncEnabled_; }

    // Callbacks for user interaction
    std::function<void(bool)> onSyncToggled;     // Called when SYNC clicked, passes new state
    std::function<void()> onMasterClicked;       // Called when Master clicked
    std::function<void(bool)> onSyncModeChanged; // Called when downbeat toggle changes

    // Sync mode (beat vs downbeat) accessors
    void setSyncToDownbeat(bool toDownbeat);
    bool isSyncToDownbeat() const;

    // Component interface
    void resized() override;

private:
    juce::TextButton syncToggle { "SYNC" };
    juce::TextButton masterButton { "Master" };
    juce::ToggleButton downbeatToggle;
    bool syncEnabled_ = false;
    bool isMaster_ = false;

    void updateMasterButtonAppearance();
    void updateSyncButtonAppearance();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SyncButton)
};
