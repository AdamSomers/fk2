#include "ScrollingWaveform.h"

//==============================================================================
ScrollingWaveform::ScrollingWaveform(juce::AudioThumbnail& thumbnailRef)
    : thumbnail(thumbnailRef)
{
}

//==============================================================================
void ScrollingWaveform::setPosition(double seconds)
{
    currentPosition = seconds;
    repaint();
}

void ScrollingWaveform::setTrackLength(double seconds)
{
    trackLength = seconds;
    repaint();
}

void ScrollingWaveform::setZoomLevel(double seconds)
{
    zoomLevel = juce::jlimit(minZoom, maxZoom, seconds);
    repaint();
}

void ScrollingWaveform::setWaveformColour(juce::Colour c)
{
    waveformColour = c;
    repaint();
}

void ScrollingWaveform::setBeatGrid(fk2::BeatGrid* grid)
{
    beatGrid = grid;
    repaint();
}

void ScrollingWaveform::setCuePoint(double seconds)
{
    cuePoint = seconds;
    repaint();
}

double ScrollingWaveform::getVisibleStart() const
{
    // Always center on current position - no clamping
    // This keeps the playhead fixed at center even at track start/end
    double halfVisible = zoomLevel / 2.0;
    return currentPosition - halfVisible;
}

double ScrollingWaveform::getVisibleEnd() const
{
    // Always center on current position - no clamping
    double halfVisible = zoomLevel / 2.0;
    return currentPosition + halfVisible;
}

//==============================================================================
int ScrollingWaveform::findBeatAtPosition(int x) const
{
    if (beatGrid == nullptr || beatGrid->getBpm() <= 0.0)
        return -1;

    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();
    double visibleDuration = visibleEnd - visibleStart;

    if (visibleDuration <= 0.0 || bounds.getWidth() <= 0)
        return -1;

    // Get all beat times in visible range
    auto beatTimes = beatGrid->getBeatsInRange(visibleStart, visibleEnd);

    for (double beatTime : beatTimes)
    {
        // Calculate x position of this beat
        double xRatio = (beatTime - visibleStart) / visibleDuration;
        int beatX = static_cast<int>(xRatio * bounds.getWidth());

        // Check if click is within hit zone
        if (std::abs(x - beatX) <= kBeatHitZone)
        {
            return beatGrid->getBeatIndexAtTime(beatTime);
        }
    }

    return -1;
}

//==============================================================================
void ScrollingWaveform::showBeatContextMenu(const juce::MouseEvent& event)
{
    int beatIndex = findBeatAtPosition(event.x);
    if (beatIndex < 0 || beatGrid == nullptr)
        return;

    juce::PopupMenu menu;
    menu.addItem(1, "Set as beat 1");

    menu.showMenuAsync(juce::PopupMenu::Options(),
        [this, beatIndex](int result)
        {
            if (result == 1 && beatGrid != nullptr)
            {
                // Calculate new downbeat position so clicked beat becomes downbeat
                // isDownbeat() checks (beatIndex - downbeatPosition) % 4 == 0
                // So we need downbeatPosition = beatIndex % 4
                int newDownbeat = beatIndex % 4;

                beatGrid->setDownbeatPosition(newDownbeat);
                repaint();

                if (onGridChanged)
                    onGridChanged();
            }
        });
}

//==============================================================================
void ScrollingWaveform::mouseDown(const juce::MouseEvent& event)
{
    // Right-click: show context menu (only for beat markers)
    if (event.mods.isPopupMenu())
    {
        if (beatGrid != nullptr)
            showBeatContextMenu(event);
        return;
    }

    // Check modifier keys for different drag modes
    bool hasCmd = event.mods.isCommandDown();
    bool hasShift = event.mods.isShiftDown();

    if (hasShift && hasCmd && beatGrid != nullptr)
    {
        // Shift+Cmd: BPM fine adjustment with vertical drag
        isAdjustingBpm = true;
        dragStartY = event.y;
        bpmAtDragStart = beatGrid->getBpm();
    }
    else if (hasCmd && beatGrid != nullptr)
    {
        // Cmd: grid offset adjustment
        isDraggingBeat = true;
        draggedBeatIndex = 0;  // Not tracking specific beat, just grid offset
        dragStartX = event.x;
        dragStartTime = beatGrid->getFirstBeatTime();
    }
    else
    {
        // No modifiers: content-dragging (seek/scrub)
        isSeeking = true;
        dragStartX = event.x;
        seekStartPosition = currentPosition;

        // Initialize velocity tracking
        lastDragX = event.x;
        lastDragTime = juce::Time::currentTimeMillis();
        velocity = 0.0;

        // Stop any ongoing ballistics animation
        stopTimer();
    }
}

void ScrollingWaveform::mouseDrag(const juce::MouseEvent& event)
{
    auto bounds = getLocalBounds();
    double visibleDuration = getVisibleEnd() - getVisibleStart();

    if (bounds.getWidth() <= 0 || visibleDuration <= 0.0)
        return;

    if (isAdjustingBpm && beatGrid != nullptr)
    {
        // Shift+Cmd: BPM adjustment with vertical drag
        // Drag up = increase BPM, drag down = decrease BPM
        int deltaY = dragStartY - event.y;  // Inverted so up = positive
        // Scale: 100 pixels = 1 BPM change (fine adjustment)
        double deltaBpm = static_cast<double>(deltaY) / 100.0;
        double newBpm = juce::jlimit(55.0, 190.0, bpmAtDragStart + deltaBpm);

        beatGrid->setBpm(newBpm);

        if (onBpmAdjust)
            onBpmAdjust(newBpm);

        repaint();
    }
    else if (isDraggingBeat && beatGrid != nullptr)
    {
        // Cmd: grid offset adjustment
        int deltaX = event.x - dragStartX;
        double deltaTime = (static_cast<double>(deltaX) / bounds.getWidth()) * visibleDuration;

        double newFirstBeatTime = dragStartTime + deltaTime;
        beatGrid->setFirstBeatTime(newFirstBeatTime);

        repaint();
    }
    else if (isSeeking && trackLength > 0.0)
    {
        // Content-dragging: drag right = see earlier content (seek backward)
        // drag left = see later content (seek forward)
        int deltaX = event.x - dragStartX;
        double deltaTime = (static_cast<double>(deltaX) / bounds.getWidth()) * visibleDuration;

        // Subtract delta because dragging right should show earlier time
        double seekTime = seekStartPosition - deltaTime;
        seekTime = juce::jlimit(0.0, trackLength, seekTime);

        if (onSeek)
            onSeek(seekTime);

        // Calculate velocity for ballistics
        juce::int64 now = juce::Time::currentTimeMillis();
        juce::int64 timeDelta = now - lastDragTime;
        if (timeDelta > 0)
        {
            double pixelDelta = event.x - lastDragX;
            double timeDeltaSeconds = (pixelDelta / bounds.getWidth()) * visibleDuration;
            // Velocity in seconds of audio per millisecond of real time
            velocity = -timeDeltaSeconds / static_cast<double>(timeDelta);
        }
        lastDragX = event.x;
        lastDragTime = now;
    }
}

void ScrollingWaveform::mouseUp(const juce::MouseEvent& /*event*/)
{
    if (isAdjustingBpm)
    {
        isAdjustingBpm = false;

        // Notify that grid changed (for auto-save)
        if (onGridChanged)
            onGridChanged();
    }

    if (isDraggingBeat)
    {
        isDraggingBeat = false;
        draggedBeatIndex = -1;

        // Notify that grid changed (for auto-save)
        if (onGridChanged)
            onGridChanged();
    }

    if (isSeeking)
    {
        isSeeking = false;

        // Start ballistics animation if there's significant velocity
        if (std::abs(velocity) > kVelocityThreshold && trackLength > 0.0)
        {
            startTimer(1000 / kBallisticsFrameRate);
        }
    }
}

//==============================================================================
void ScrollingWaveform::drawCueMarker(juce::Graphics& g)
{
    if (cuePoint < 0.0) return;  // Not set

    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();

    if (cuePoint < visibleStart || cuePoint > visibleEnd)
        return;  // Not in visible range

    // Calculate x position (similar to beat grid)
    double visibleDuration = visibleEnd - visibleStart;
    double xRatio = (cuePoint - visibleStart) / visibleDuration;
    int x = static_cast<int>(xRatio * bounds.getWidth());

    // Draw red vertical line (2px wide for visibility)
    g.setColour(juce::Colours::red);
    g.fillRect(x - 1, bounds.getY(), 2, bounds.getHeight());

    // Draw "CUE" label in small box at top-right of marker
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    int labelWidth = 22;
    int labelHeight = 12;
    int labelX = x + 2;  // Right of marker
    int labelY = bounds.getY() + 2;

    // Box background
    g.setColour(juce::Colours::red.withAlpha(0.8f));
    g.fillRoundedRectangle(static_cast<float>(labelX), static_cast<float>(labelY),
                            static_cast<float>(labelWidth), static_cast<float>(labelHeight), 2.0f);

    // Text
    g.setColour(juce::Colours::white);
    g.drawText("CUE", labelX, labelY, labelWidth, labelHeight, juce::Justification::centred);
}

//==============================================================================
void ScrollingWaveform::drawBeatGrid(juce::Graphics& g)
{
    if (beatGrid == nullptr || beatGrid->getBpm() <= 0.0)
        return;

    auto bounds = getLocalBounds();
    double visibleStart = getVisibleStart();
    double visibleEnd = getVisibleEnd();
    double visibleDuration = visibleEnd - visibleStart;

    if (visibleDuration <= 0.0)
        return;

    // Get all beat times in visible range
    auto beatTimes = beatGrid->getBeatsInRange(visibleStart, visibleEnd);

    for (double beatTime : beatTimes)
    {
        // Calculate x position
        double xRatio = (beatTime - visibleStart) / visibleDuration;
        int x = static_cast<int>(xRatio * bounds.getWidth());

        // Get beat index and check if downbeat
        int beatIndex = beatGrid->getBeatIndexAtTime(beatTime);
        bool isDownbeat = beatGrid->isDownbeat(beatIndex);

        // Draw vertical line: downbeat thicker/brighter, regular beat thinner/subtle
        if (isDownbeat)
        {
            // Downbeat: 3px thick, bright white with high alpha
            g.setColour(juce::Colours::white.withAlpha(1.0f));
            g.drawVerticalLine(x,
                               static_cast<float>(bounds.getY()),
                               static_cast<float>(bounds.getBottom()));
        }
        else
        {
            // Regular beat: 1px thick, subtle white with lower alpha
            g.setColour(juce::Colours::white.withAlpha(0.5f));
            g.drawVerticalLine(x,
                               static_cast<float>(bounds.getY()),
                               static_cast<float>(bounds.getBottom()));
        }
    }
}

//==============================================================================
void ScrollingWaveform::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    // Dark background
    g.fillAll(juce::Colour(0xff1a1a1a));

    // Draw waveform if thumbnail has data
    if (thumbnail.getTotalLength() > 0.0 && trackLength > 0.0)
    {
        // Calculate visible range (centered on current position)
        double visibleStart = getVisibleStart();
        double visibleEnd = getVisibleEnd();
        double visibleDuration = visibleEnd - visibleStart;

        // Calculate the valid portion of visible range (within track bounds)
        double validStart = juce::jmax(0.0, visibleStart);
        double validEnd = juce::jmin(trackLength, visibleEnd);

        // Only draw if there's a valid portion to draw
        if (validEnd > validStart && visibleDuration > 0.0)
        {
            // Calculate pixel bounds for the valid portion
            double startRatio = (validStart - visibleStart) / visibleDuration;
            double endRatio = (validEnd - visibleStart) / visibleDuration;

            int drawX = static_cast<int>(startRatio * bounds.getWidth());
            int drawWidth = static_cast<int>((endRatio - startRatio) * bounds.getWidth());

            // Create clipped bounds for waveform drawing
            auto waveformBounds = bounds.withX(bounds.getX() + drawX).withWidth(drawWidth);

            // Draw waveform only in valid region
            g.setColour(waveformColour);
            thumbnail.drawChannel(g, waveformBounds,
                                  validStart, validEnd,
                                  0, 1.0f);
        }

        // Draw beat grid AFTER waveform but BEFORE playhead
        drawBeatGrid(g);

        // Draw cue marker (after beats, before playhead)
        drawCueMarker(g);

        // Draw fixed center playhead (white vertical line)
        // Playhead is always at center since visible range is centered on currentPosition
        int playheadX = bounds.getWidth() / 2;

        g.setColour(juce::Colours::white);
        g.drawVerticalLine(playheadX,
                           static_cast<float>(bounds.getY()),
                           static_cast<float>(bounds.getBottom()));
    }
    else
    {
        // No waveform loaded - show placeholder text
        g.setColour(juce::Colour(0xff4a4a4a));
        g.setFont(juce::FontOptions(12.0f));
        g.drawText("No track loaded", bounds, juce::Justification::centred);
    }
}

void ScrollingWaveform::mouseWheelMove(const juce::MouseEvent& /*event*/,
                                        const juce::MouseWheelDetails& wheel)
{
    // Adjust zoom level: deltaY > 0 = zoom in (decrease visible seconds)
    //                    deltaY < 0 = zoom out (increase visible seconds)
    double zoomFactor = 1.0 - (wheel.deltaY * 0.3);  // Smooth zoom
    double newZoom = zoomLevel * zoomFactor;

    setZoomLevel(newZoom);
}

//==============================================================================
void ScrollingWaveform::timerCallback()
{
    if (trackLength <= 0.0)
    {
        stopTimer();
        velocity = 0.0;
        return;
    }

    // Apply velocity to position
    // velocity is in seconds of audio per millisecond, convert to per-frame
    double frameInterval = 1000.0 / kBallisticsFrameRate;
    double deltaTime = velocity * frameInterval;

    double newPosition = currentPosition + deltaTime;
    newPosition = juce::jlimit(0.0, trackLength, newPosition);

    if (onSeek)
        onSeek(newPosition);

    // Apply damping
    velocity *= kDamping;

    // Stop when velocity drops below threshold or we hit track boundaries
    if (std::abs(velocity) < kVelocityThreshold ||
        (newPosition <= 0.0 && velocity < 0.0) ||
        (newPosition >= trackLength && velocity > 0.0))
    {
        stopTimer();
        velocity = 0.0;
    }
}
