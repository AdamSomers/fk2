#pragma once

#include <JuceHeader.h>

//==============================================================================
/**
 * ErrorDialog - Static utility class for modal error dialogs
 *
 * Provides async error dialogs for file loading issues and device fallback.
 * All dialogs are async (non-blocking) per JUCE best practices.
 */
class ErrorDialog
{
public:
    //==============================================================================
    /**
     * Show educational error for lossy format files (MP3, AAC, OGG, etc.)
     * Explains Fk2's lossless-only philosophy and suggests conversion.
     */
    static void showLossyFormatError(const juce::File& file, juce::Component* parent);

    /**
     * Show generic error for corrupt or unreadable files
     * Lists supported formats for reference.
     */
    static void showGenericFormatError(const juce::File& file, juce::Component* parent);

    /**
     * Show notification when falling back to default audio device
     * Informs user their preferred device was unavailable.
     */
    static void showDeviceFallbackNotification(const juce::String& originalDevice, juce::Component* parent);

private:
    //==============================================================================
    // Utility: Get friendly format name from extension
    static juce::String getFormatNameFromExtension(const juce::String& extension);

    //==============================================================================
    ErrorDialog() = delete;  // Static class, no instances
};
