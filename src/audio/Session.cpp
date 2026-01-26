#include "Session.h"

namespace fk2 {

juce::var Session::toJson() const
{
    auto* root = new juce::DynamicObject();
    root->setProperty("version", kFormatVersion);

    // Deck A state
    auto* deckAObj = new juce::DynamicObject();
    deckAObj->setProperty("trackFile", deckA.trackFile.getFullPathName());
    deckAObj->setProperty("position", deckA.position);
    deckAObj->setProperty("cuePoint", deckA.cuePoint);
    deckAObj->setProperty("syncEnabled", deckA.syncEnabled);
    deckAObj->setProperty("playbackRate", deckA.playbackRate);
    root->setProperty("deckA", juce::var(deckAObj));

    // Deck B state
    auto* deckBObj = new juce::DynamicObject();
    deckBObj->setProperty("trackFile", deckB.trackFile.getFullPathName());
    deckBObj->setProperty("position", deckB.position);
    deckBObj->setProperty("cuePoint", deckB.cuePoint);
    deckBObj->setProperty("syncEnabled", deckB.syncEnabled);
    deckBObj->setProperty("playbackRate", deckB.playbackRate);
    root->setProperty("deckB", juce::var(deckBObj));

    // Track list (array of file paths)
    juce::Array<juce::var> trackArray;
    for (const auto& track : trackList) {
        trackArray.add(track.file.getFullPathName());
    }
    root->setProperty("trackList", trackArray);

    // Settings
    root->setProperty("audioDeviceName", audioDeviceName);
    root->setProperty("masterDeck", masterDeck);
    root->setProperty("syncModeDownbeat", syncModeDownbeat);

    return juce::var(root);
}

Session Session::fromJson(const juce::var& json)
{
    Session session;

    if (!json.isObject())
        return session;

    auto* root = json.getDynamicObject();
    if (root == nullptr)
        return session;

    // Helper to parse deck state
    auto parseDeckState = [](const juce::var& deckVar) -> DeckState {
        DeckState state;
        if (auto* obj = deckVar.getDynamicObject()) {
            juce::String path = obj->getProperty("trackFile").toString();
            if (path.isNotEmpty()) {
                state.trackFile = juce::File(path);
            }
            state.position = obj->getProperty("position");
            state.cuePoint = obj->getProperty("cuePoint");
            state.syncEnabled = obj->getProperty("syncEnabled");
            state.playbackRate = obj->getProperty("playbackRate");
            if (state.playbackRate == 0.0) state.playbackRate = 1.0;  // Sensible default
        }
        return state;
    };

    session.deckA = parseDeckState(root->getProperty("deckA"));
    session.deckB = parseDeckState(root->getProperty("deckB"));

    // Track list
    if (auto* trackArray = root->getProperty("trackList").getArray()) {
        for (const auto& pathVar : *trackArray) {
            TrackEntry entry;
            entry.file = juce::File(pathVar.toString());
            entry.isMissing = !entry.file.existsAsFile();
            session.trackList.add(entry);
        }
    }

    // Settings
    session.audioDeviceName = root->getProperty("audioDeviceName").toString();
    session.masterDeck = root->getProperty("masterDeck");
    session.syncModeDownbeat = root->getProperty("syncModeDownbeat");

    return session;
}

bool Session::saveToFile(const juce::File& file) const
{
    // Atomic write: temp file then rename
    auto tempFile = file.getSiblingFile(file.getFileName() + ".tmp");
    juce::String jsonText = juce::JSON::toString(toJson(), true);

    if (tempFile.replaceWithText(jsonText)) {
        if (tempFile.moveFileTo(file)) {
            return true;
        }
        // Fallback: direct write
        tempFile.deleteFile();
        return file.replaceWithText(jsonText);
    }

    // Fallback: direct write
    return file.replaceWithText(jsonText);
}

Session Session::loadFromFile(const juce::File& file)
{
    Session session;

    if (!file.existsAsFile())
        return session;

    juce::String jsonText = file.loadFileAsString();
    juce::var json = juce::JSON::parse(jsonText);

    if (json.isVoid())
        return session;  // Parse failed

    session = fromJson(json);
    session.sessionFile = file;

    return session;
}

bool Session::hasMissingFiles() const
{
    // Check deck files
    if (deckA.trackFile.getFullPathName().isNotEmpty() && !deckA.trackFile.existsAsFile())
        return true;
    if (deckB.trackFile.getFullPathName().isNotEmpty() && !deckB.trackFile.existsAsFile())
        return true;

    // Check track list
    for (const auto& track : trackList) {
        if (track.isMissing)
            return true;
    }

    return false;
}

juce::StringArray Session::getMissingFilePaths() const
{
    juce::StringArray missing;

    if (deckA.trackFile.getFullPathName().isNotEmpty() && !deckA.trackFile.existsAsFile())
        missing.add(deckA.trackFile.getFullPathName());
    if (deckB.trackFile.getFullPathName().isNotEmpty() && !deckB.trackFile.existsAsFile())
        missing.add(deckB.trackFile.getFullPathName());

    for (const auto& track : trackList) {
        if (track.isMissing)
            missing.add(track.file.getFullPathName());
    }

    return missing;
}

void Session::clear()
{
    deckA = DeckState();
    deckB = DeckState();
    trackList.clear();
    audioDeviceName = juce::String();
    masterDeck = -1;
    syncModeDownbeat = false;
    sessionFile = juce::File();
    isDirty = false;
}

} // namespace fk2
