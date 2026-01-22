#include "ErrorDialog.h"

//==============================================================================
void ErrorDialog::showLossyFormatError(const juce::File& file, juce::Component* parent)
{
    juce::String ext = file.getFileExtension().toLowerCase();
    juce::String formatName = getFormatNameFromExtension(ext);

    juce::String message =
        "Fk2 only supports lossless audio formats to preserve audio fidelity.\n\n"
        "The file \"" + file.getFileName() + "\" is a " + formatName + " file, which uses lossy compression "
        "that permanently removes audio information.\n\n"
        "Supported formats:\n"
        "  - WAV (uncompressed)\n"
        "  - AIFF (uncompressed)\n"
        "  - FLAC (lossless compression)\n\n"
        "To use this track, please convert it to a lossless format.";

    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        "Unsupported Audio Format",
        message,
        "OK",
        parent
    );
}

//==============================================================================
void ErrorDialog::showGenericFormatError(const juce::File& file, juce::Component* parent)
{
    juce::String message =
        "Unable to load \"" + file.getFileName() + "\".\n\n"
        "The file may be corrupted or in an unsupported format.\n\n"
        "Supported formats: WAV, AIFF, FLAC";

    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::WarningIcon,
        "Cannot Load File",
        message,
        "OK",
        parent
    );
}

//==============================================================================
void ErrorDialog::showDeviceFallbackNotification(const juce::String& originalDevice, juce::Component* parent)
{
    juce::String message =
        "Your preferred audio device \"" + originalDevice + "\" was not available.\n\n"
        "Using system default output instead.\n\n"
        "You can change the audio device in Settings.";

    juce::AlertWindow::showMessageBoxAsync(
        juce::MessageBoxIconType::InfoIcon,
        "Audio Device Changed",
        message,
        "OK",
        parent
    );
}

//==============================================================================
juce::String ErrorDialog::getFormatNameFromExtension(const juce::String& extension)
{
    if (extension == ".mp3")
        return "MP3";
    if (extension == ".aac" || extension == ".m4a")
        return "AAC";
    if (extension == ".ogg")
        return "OGG";
    if (extension == ".wma")
        return "WMA";

    // Generic fallback
    return "compressed";
}
