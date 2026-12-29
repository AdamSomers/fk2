#include "TrackListModel.h"
#include "../audio/TrackMetadata.h"

TrackListModel::TrackListModel()
{
    analyzer.onResult = [this](const juce::File& file, const fk2::BpmResult& result) {
        analysisFinished(file, result);
    };
}

int TrackListModel::getNumRows()
{
    return tracks.size();
}

void TrackListModel::paintRowBackground(juce::Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
    if (rowIsSelected)
    {
        g.fillAll(juce::Colour(0xff3a3a5a));  // Selection highlight
    }
    else if (rowNumber % 2 == 0)
    {
        g.fillAll(juce::Colour(0xff252525));  // Alternating row
    }
    else
    {
        g.fillAll(juce::Colour(0xff1e1e1e));  // Default background
    }
}

void TrackListModel::paintCell(juce::Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected)
{
    if (rowNumber < 0 || rowNumber >= tracks.size())
        return;

    const auto& track = tracks.getReference(rowNumber);

    // Set text colour and font based on state
    if (track.isMissing)
    {
        g.setColour(juce::Colours::grey);
        g.setFont(juce::Font(14.0f).italicised());
    }
    else
    {
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(14.0f));
    }

    juce::String text;

    switch (columnId)
    {
        case 1:  // Filename
        {
            // Add deck badge if loaded
            if (track.loadedOnDeck == 0)
                text = "[A] " + track.filename;
            else if (track.loadedOnDeck == 1)
                text = "[B] " + track.filename;
            else
                text = track.filename;
            break;
        }
        case 2:  // BPM
        {
            if (track.isAnalyzing)
                text = "...";
            else if (track.bpm > 0.0)
                text = juce::String(track.bpm, 1);
            else
                text = "--";
            break;
        }
        case 3:  // Duration
        {
            if (track.duration > 0.0)
                text = formatDuration(track.duration);
            else
                text = "--:--";
            break;
        }
        default:
            break;
    }

    g.drawText(text, 4, 0, width - 8, height, juce::Justification::centredLeft, true);
}

void TrackListModel::cellDoubleClicked(int rowNumber, int columnId, const juce::MouseEvent& e)
{
    juce::ignoreUnused(columnId, e);

    if (rowNumber >= 0 && rowNumber < tracks.size() && onTrackDoubleClicked)
    {
        const auto& track = tracks.getReference(rowNumber);
        onTrackDoubleClicked(rowNumber, track.file);
    }
}

void TrackListModel::cellClicked(int rowNumber, int columnId, const juce::MouseEvent& e)
{
    juce::ignoreUnused(columnId);

    if (e.mods.isPopupMenu() && onRightClick)
    {
        onRightClick(rowNumber, e.getScreenPosition());
    }
}

void TrackListModel::deleteKeyPressed(int lastRowSelected)
{
    if (lastRowSelected >= 0 && lastRowSelected < tracks.size())
    {
        removeTrack(lastRowSelected);
    }
}

void TrackListModel::backgroundClicked(const juce::MouseEvent&)
{
    if (table != nullptr)
        table->deselectAllRows();
}

juce::var TrackListModel::getDragSourceDescription(const juce::SparseSet<int>& selectedRows)
{
    if (selectedRows.size() == 1)
    {
        return "TrackListRow:" + juce::String(selectedRows[0]);
    }
    return {};
}

void TrackListModel::addTrack(const juce::File& file)
{
    if (!isLosslessAudioFile(file))
        return;

    // Check if already in list
    for (const auto& track : tracks)
    {
        if (track.file == file)
            return;
    }

    TrackInfo info;
    info.file = file;
    info.filename = file.getFileName();
    info.isMissing = !file.existsAsFile();

    // Read duration from audio file
    bool isReadable = false;
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    if (auto* reader = formatManager.createReaderFor(file))
    {
        info.duration = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
        delete reader;
        isReadable = true;
    }

    // Read BPM from sidecar file
    auto sidecar = fk2::TrackMetadata::getSidecarPath(file);
    auto metadata = fk2::TrackMetadata::loadFromFile(sidecar);
    info.bpm = metadata.bpm;
    info.isAnalyzing = isReadable && metadata.needsAnalysis();

    tracks.add(info);

    if (info.isAnalyzing)
        analyzer.add(file);

    if (table != nullptr)
        table->updateContent();

    if (onTracksChanged)
        onTracksChanged();
}

void TrackListModel::addTracksFromDirectory(const juce::File& directory)
{
    if (!directory.isDirectory())
        return;

    // Scan one level only
    for (const auto& entry : juce::RangedDirectoryIterator(directory, false, "*", juce::File::findFiles))
    {
        addTrack(entry.getFile());
    }
}

void TrackListModel::removeTrack(int index)
{
    if (index >= 0 && index < tracks.size())
    {
        analyzer.cancel(tracks.getReference(index).file);
        tracks.remove(index);

        if (table != nullptr)
            table->updateContent();

        if (onTrackRemoved)
            onTrackRemoved(index);

        if (onTracksChanged)
            onTracksChanged();
    }
}

void TrackListModel::moveTrack(int fromIndex, int toIndex)
{
    if (fromIndex < 0 || fromIndex >= tracks.size())
        return;

    // Clamp destination - allow toIndex == tracks.size() for "append to end"
    toIndex = juce::jlimit(0, static_cast<int>(tracks.size()), toIndex);

    if (fromIndex == toIndex)
        return;

    auto track = tracks[fromIndex];
    tracks.remove(fromIndex);

    // Adjust toIndex if necessary after removal
    // When moving forward (toIndex > fromIndex), removing the source shifts indices down
    // When toIndex == original size (append to end), after removal it becomes size-1 which is correct
    if (toIndex > fromIndex)
        toIndex--;

    tracks.insert(toIndex, track);

    if (table != nullptr)
        table->updateContent();

    if (onTracksChanged)
        onTracksChanged();
}

void TrackListModel::clear()
{
    analyzer.cancelAll();
    tracks.clear();

    if (table != nullptr)
        table->updateContent();

    if (onTracksChanged)
        onTracksChanged();
}

const TrackListModel::TrackInfo* TrackListModel::getTrack(int index) const
{
    if (index >= 0 && index < tracks.size())
        return &tracks.getReference(index);
    return nullptr;
}

void TrackListModel::setTrackLoadedOnDeck(const juce::File& file, int deckIndex)
{
    for (auto& track : tracks)
    {
        if (track.file == file)
        {
            track.loadedOnDeck = deckIndex;
        }
        else if (track.loadedOnDeck == deckIndex)
        {
            // Clear previous track on this deck
            track.loadedOnDeck = -1;
        }
    }

    if (table != nullptr)
        table->repaint();
}

void TrackListModel::clearDeckLoaded(int deckIndex)
{
    for (auto& track : tracks)
    {
        if (track.loadedOnDeck == deckIndex)
            track.loadedOnDeck = -1;
    }

    if (table != nullptr)
        table->repaint();
}

juce::String TrackListModel::formatDuration(double seconds)
{
    if (seconds < 0.0)
        return "--:--";

    int totalSeconds = static_cast<int>(seconds);
    int minutes = totalSeconds / 60;
    int secs = totalSeconds % 60;

    return juce::String(minutes) + ":" + juce::String(secs).paddedLeft('0', 2);
}

void TrackListModel::analysisFinished(const juce::File& file, const fk2::BpmResult& result)
{
    for (auto& track : tracks)
    {
        if (track.file != file)
            continue;

        // Read the sidecar again: the track may have been loaded or edited on a deck meanwhile
        const auto sidecar = fk2::TrackMetadata::getSidecarPath(file);
        auto metadata = fk2::TrackMetadata::loadFromFile(sidecar);
        if (metadata.needsAnalysis())
        {
            metadata.setDetected(result);
            if (metadata.hasValidBpm())
                metadata.saveToFile(sidecar);
        }

        track.bpm = metadata.bpm;
        track.isAnalyzing = false;
    }

    if (table != nullptr)
        table->repaint();
}

void TrackListModel::refreshTrackMetadata(const juce::File& file)
{
    const auto metadata = fk2::TrackMetadata::loadFromFile(fk2::TrackMetadata::getSidecarPath(file));
    for (auto& track : tracks)
    {
        if (track.file == file && !metadata.needsAnalysis())
        {
            // A deck has analysed it already, so the queued analysis isn't needed
            analyzer.cancel(file);
            track.bpm = metadata.bpm;
            track.isAnalyzing = false;
        }
    }

    if (table != nullptr)
        table->repaint();
}

bool TrackListModel::isLosslessAudioFile(const juce::File& file)
{
    auto ext = file.getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".aiff" || ext == ".aif" || ext == ".flac";
}
