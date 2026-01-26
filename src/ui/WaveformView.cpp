#include "WaveformView.h"

//==============================================================================
WaveformView::WaveformView(juce::AudioFormatManager& fm)
    : formatManager(fm)
{
    // Register for thumbnail updates
    thumbnail.addChangeListener(this);

    // Wire onSeek callback from both waveforms to forward to parent
    overviewWaveform.onSeek = [this](double pos)
    {
        if (onSeek)
            onSeek(pos);
    };
    scrollingWaveform.onSeek = [this](double pos)
    {
        if (onSeek)
            onSeek(pos);
    };

    // Add child components
    addAndMakeVisible(overviewWaveform);
    addAndMakeVisible(scrollingWaveform);

    // Start timer at 30ms for smooth updates (sync region box to scrolling view)
    startTimer(30);
}

WaveformView::~WaveformView()
{
    thumbnail.removeChangeListener(this);
    stopTimer();
}

//==============================================================================
void WaveformView::setSource(double sampleRate, juce::int64 lengthInSamples)
{
    // This method is for when we have audio data but no file
    // For now, just update track length
    if (lengthInSamples > 0 && sampleRate > 0)
    {
        trackLength = static_cast<double>(lengthInSamples) / sampleRate;
        overviewWaveform.setTrackLength(trackLength);
        scrollingWaveform.setTrackLength(trackLength);
    }
}

void WaveformView::setFile(const juce::File& file)
{
    // Clear existing thumbnail
    thumbnail.clear();

    // Create reader to get file info
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));

    if (reader != nullptr)
    {
        // Store track length
        trackLength = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
        overviewWaveform.setTrackLength(trackLength);
        scrollingWaveform.setTrackLength(trackLength);

        // Set thumbnail source (takes ownership of the InputSource)
        thumbnail.setSource(new juce::FileInputSource(file));
    }
}

void WaveformView::clear()
{
    thumbnail.clear();
    currentPosition = 0.0;
    trackLength = 0.0;
    overviewWaveform.setPosition(0.0);
    overviewWaveform.setTrackLength(0.0);
    scrollingWaveform.setPosition(0.0);
    scrollingWaveform.setTrackLength(0.0);
    repaint();
}

//==============================================================================
void WaveformView::setPosition(double seconds)
{
    currentPosition = seconds;
    overviewWaveform.setPosition(seconds);
    scrollingWaveform.setPosition(seconds);

    // Update overview region box from scrolling view's visible range
    overviewWaveform.setVisibleRange(scrollingWaveform.getVisibleStart(),
                                      scrollingWaveform.getVisibleEnd());
}

void WaveformView::setTrackLength(double seconds)
{
    trackLength = seconds;
    overviewWaveform.setTrackLength(seconds);
    scrollingWaveform.setTrackLength(seconds);
}

void WaveformView::setWaveformColour(juce::Colour c)
{
    overviewWaveform.setWaveformColour(c);
    scrollingWaveform.setWaveformColour(c);
}

void WaveformView::setBeatGrid(fk2::BeatGrid* grid)
{
    scrollingWaveform.setBeatGrid(grid);
}

void WaveformView::setOnGridChanged(std::function<void()> callback)
{
    scrollingWaveform.onGridChanged = std::move(callback);
}

void WaveformView::setOnBpmAdjust(std::function<void(double)> callback)
{
    scrollingWaveform.onBpmAdjust = std::move(callback);
}

//==============================================================================
void WaveformView::paint(juce::Graphics& g)
{
    // Background (visible in gap between views)
    g.fillAll(juce::Colour(0xff0a0a0a));
}

void WaveformView::resized()
{
    auto area = getLocalBounds();

    // Overview: top 60px
    overviewWaveform.setBounds(area.removeFromTop(60));

    // Small gap (5px)
    area.removeFromTop(5);

    // Scrolling: remaining space
    scrollingWaveform.setBounds(area);
}

//==============================================================================
void WaveformView::changeListenerCallback(juce::ChangeBroadcaster* source)
{
    // Thumbnail updated (finished loading or changed)
    if (source == &thumbnail)
    {
        repaint();
        overviewWaveform.repaint();
        scrollingWaveform.repaint();
    }
}

//==============================================================================
void WaveformView::timerCallback()
{
    // Sync overview region box to scrolling view's visible range
    // This handles zoom changes in the scrolling view
    overviewWaveform.setVisibleRange(scrollingWaveform.getVisibleStart(),
                                      scrollingWaveform.getVisibleEnd());
}

//==============================================================================
void WaveformView::setCuePoint(double position)
{
    cuePoint = position;
    overviewWaveform.setCuePoint(position);
    scrollingWaveform.setCuePoint(position);
}
