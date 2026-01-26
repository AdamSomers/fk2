#include "TrackListComponent.h"

namespace
{
    constexpr int kRowHeight = 24;
    constexpr int kHeaderHeight = 24;
    constexpr int kBpmColumnWidth = 60;
    constexpr int kDurationColumnWidth = 60;

    bool hasLosslessExtension(const juce::String& path)
    {
        auto ext = juce::File(path).getFileExtension().toLowerCase();
        return ext == ".wav" || ext == ".aiff" || ext == ".aif" || ext == ".flac";
    }
}

TrackListComponent::TrackListComponent()
{
    // Set up table columns
    auto& header = table.getHeader();
    header.addColumn("Filename", 1, 200, 100, -1, juce::TableHeaderComponent::defaultFlags);
    header.addColumn("BPM", 2, kBpmColumnWidth, kBpmColumnWidth, kBpmColumnWidth, juce::TableHeaderComponent::defaultFlags);
    header.addColumn("Duration", 3, kDurationColumnWidth, kDurationColumnWidth, kDurationColumnWidth, juce::TableHeaderComponent::defaultFlags);

    // Configure table
    table.setRowHeight(kRowHeight);
    table.setHeaderHeight(kHeaderHeight);
    table.setMultipleSelectionEnabled(true);
    table.setColour(juce::ListBox::backgroundColourId, juce::Colour(0xff1e1e1e));
    table.setColour(juce::ListBox::outlineColourId, juce::Colour(0xff3a3a3a));

    // Wire up model
    model.setTable(&table);

    // Context menu callback
    model.onRightClick = [this](int row, juce::Point<int> pos) {
        showContextMenu(row, pos);
    };

    addAndMakeVisible(table);
}

void TrackListComponent::paint(juce::Graphics& g)
{
    // Background
    g.fillAll(juce::Colour(0xff1e1e1e));

    // Empty state placeholder
    if (model.getNumRows() == 0)
    {
        g.setColour(juce::Colours::grey);
        g.setFont(juce::Font(14.0f));
        g.drawText("Drag files here to build your set",
                   getLocalBounds().reduced(20),
                   juce::Justification::centred,
                   true);
    }

    // Drag-over highlight border
    if (isDragOver)
    {
        g.setColour(juce::Colour(0xff4a90d9));
        g.drawRect(getLocalBounds(), 2);
    }
}

void TrackListComponent::paintOverChildren(juce::Graphics& g)
{
    // Draw drag insertion indicator line during internal reorder
    if (dragTargetRow >= 0)
    {
        // Calculate Y position for the insertion line
        int y = kHeaderHeight + (dragTargetRow * kRowHeight);

        // Draw a prominent blue horizontal line
        g.setColour(juce::Colour(0xff4a90d9));
        g.fillRect(0, y - 1, getWidth(), 3);  // 3px thick line
    }
}

void TrackListComponent::resized()
{
    table.setBounds(getLocalBounds());

    // Adjust filename column to fill remaining space
    auto& header = table.getHeader();
    int usedWidth = kBpmColumnWidth + kDurationColumnWidth;
    int filenameWidth = juce::jmax(100, getWidth() - usedWidth - 4);  // -4 for padding
    header.setColumnWidth(1, filenameWidth);
}

// FileDragAndDropTarget interface

bool TrackListComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        juce::File f(path);
        if (f.isDirectory() || hasLosslessExtension(path))
            return true;
    }
    return false;
}

void TrackListComponent::fileDragEnter(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(files, x, y);
    isDragOver = true;
    repaint();
}

void TrackListComponent::fileDragExit(const juce::StringArray& files)
{
    juce::ignoreUnused(files);
    isDragOver = false;
    repaint();
}

void TrackListComponent::filesDropped(const juce::StringArray& files, int x, int y)
{
    juce::ignoreUnused(x, y);
    isDragOver = false;

    for (const auto& path : files)
    {
        juce::File f(path);
        if (f.isDirectory())
            model.addTracksFromDirectory(f);
        else
            model.addTrack(f);
    }

    repaint();
}

// DragAndDropTarget interface (internal reordering)

bool TrackListComponent::isInterestedInDragSource(const SourceDetails& details)
{
    return details.description.toString().startsWith("TrackListRow:");
}

void TrackListComponent::itemDragEnter(const SourceDetails& details)
{
    dragTargetRow = getRowAtY(details.localPosition.y);
    repaint();
}

void TrackListComponent::itemDragMove(const SourceDetails& details)
{
    int newTargetRow = getRowAtY(details.localPosition.y);
    if (newTargetRow != dragTargetRow)
    {
        dragTargetRow = newTargetRow;
        repaint();
    }
}

void TrackListComponent::itemDragExit(const SourceDetails& details)
{
    juce::ignoreUnused(details);
    dragTargetRow = -1;
    repaint();
}

void TrackListComponent::itemDropped(const SourceDetails& details)
{
    auto desc = details.description.toString();

    // Parse source row from "TrackListRow:N"
    if (desc.startsWith("TrackListRow:"))
    {
        int sourceRow = desc.substring(13).getIntValue();
        int destRow = getRowAtY(details.localPosition.y);

        model.moveTrack(sourceRow, destRow);
    }

    dragTargetRow = -1;
    repaint();
}

void TrackListComponent::showContextMenu(int rowIndex, const juce::Point<int>& screenPos)
{
    if (rowIndex < 0 || rowIndex >= model.getNumRows())
        return;

    juce::PopupMenu menu;
    menu.addItem(1, "Remove from list");

    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea({ screenPos.x, screenPos.y, 1, 1 }),
        [this, rowIndex](int result) {
            if (result == 1)
            {
                model.removeTrack(rowIndex);
                table.updateContent();
            }
        });
}

int TrackListComponent::getRowAtY(int y) const
{
    // Account for header height
    int adjustedY = y - kHeaderHeight;
    if (adjustedY < 0)
        return 0;

    int row = adjustedY / kRowHeight;
    int numRows = const_cast<TrackListModel&>(model).getNumRows();
    // Allow row == numRows for "append to end" position during drag
    // This lets users drag a track to the end of the list
    return juce::jlimit(0, juce::jmax(0, numRows), row);
}
