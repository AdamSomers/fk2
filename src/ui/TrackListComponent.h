#pragma once

#include <JuceHeader.h>
#include "TrackListModel.h"

/**
 * TrackListComponent - Track list panel with drag-drop support
 *
 * Features:
 * - External file drop from Finder (FileDragAndDropTarget)
 * - Internal reordering via drag (DragAndDropTarget)
 * - Context menu for remove
 * - Empty state placeholder
 */
class TrackListComponent : public juce::Component,
                           public juce::FileDragAndDropTarget,
                           public juce::DragAndDropContainer,
                           public juce::DragAndDropTarget
{
public:
    TrackListComponent();
    ~TrackListComponent() override = default;

    // Access model for external use
    TrackListModel& getModel() { return model; }

    // Component interface
    void paint(juce::Graphics& g) override;
    void paintOverChildren(juce::Graphics& g) override;
    void resized() override;

    // FileDragAndDropTarget interface (external files from OS)
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    // DragAndDropTarget interface (internal reordering)
    bool isInterestedInDragSource(const SourceDetails& details) override;
    void itemDragEnter(const SourceDetails& details) override;
    void itemDragMove(const SourceDetails& details) override;
    void itemDragExit(const SourceDetails& details) override;
    void itemDropped(const SourceDetails& details) override;

private:
    void showContextMenu(int rowIndex, const juce::Point<int>& screenPos);
    int getRowAtY(int y) const;

    TrackListModel model;
    juce::TableListBox table { "TrackList", &model };
    bool isDragOver = false;

    // Track the drag target row for visual feedback
    int dragTargetRow = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackListComponent)
};
