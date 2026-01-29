#include <JuceHeader.h>
#include "MainComponent.h"

//==============================================================================
class Fk2Application : public juce::JUCEApplication,
                       public juce::MenuBarModel
{
public:
    //==============================================================================
    // Command IDs for menu items
    enum CommandIDs
    {
        showSettings = 1
    };

    //==============================================================================
    Fk2Application() = default;

    const juce::String getApplicationName() override       { return "Fk2"; }
    const juce::String getApplicationVersion() override    { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override             { return false; }

    //==============================================================================
    void initialise(const juce::String& /*commandLine*/) override
    {
        mainWindow = std::make_unique<MainWindow>(getApplicationName());

        // Register the menu bar model for macOS app menu
        juce::MenuBarModel::setMacMainMenu(this);
    }

    void shutdown() override
    {
        // Clear the menu bar model
        juce::MenuBarModel::setMacMainMenu(nullptr);

        mainWindow = nullptr;
    }

    //==============================================================================
    // MenuBarModel implementation
    juce::StringArray getMenuBarNames() override
    {
        return { "Fk2" };
    }

    juce::PopupMenu getMenuForIndex(int menuIndex, const juce::String& /*menuName*/) override
    {
        juce::PopupMenu menu;

        if (menuIndex == 0)
        {
            // App menu - Settings item with Cmd+, shortcut
            juce::PopupMenu::Item settingsItem;
            settingsItem.itemID = showSettings;
            settingsItem.text = "Settings...";
            settingsItem.shortcutKeyDescription = juce::String(juce::CharPointer_UTF8("\xe2\x8c\x98")) + ",";
            settingsItem.isEnabled = true;
            menu.addItem(settingsItem);
        }

        return menu;
    }

    void menuItemSelected(int menuItemID, int /*topLevelMenuIndex*/) override
    {
        if (menuItemID == showSettings)
        {
            // Dispatch to MainComponent's showSettings
            if (mainWindow != nullptr)
            {
                if (auto* mainComp = dynamic_cast<MainComponent*>(mainWindow->getContentComponent()))
                {
                    mainComp->showSettings();
                }
            }
        }
    }

    //==============================================================================
    void systemRequestedQuit() override
    {
        quit();
    }

    void anotherInstanceStarted(const juce::String& /*commandLine*/) override
    {
    }

    //==============================================================================
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow(const juce::String& name)
            : DocumentWindow(name,
                             juce::Desktop::getInstance().getDefaultLookAndFeel()
                                 .findColour(juce::ResizableWindow::backgroundColourId),
                             DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new MainComponent(), true);

            #if JUCE_IOS || JUCE_ANDROID
            setFullScreen(true);
            #else
            setResizable(true, true);
            centreWithSize(getWidth(), getHeight());
            #endif

            setVisible(true);
        }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
    };

private:
    std::unique_ptr<MainWindow> mainWindow;
};

//==============================================================================
START_JUCE_APPLICATION(Fk2Application)
