---
created: 2026-01-23T01:45
title: Improve scrolling waveform display rendering to remove flickering effect
area: ui
files:
  - src/ui/ScrollingWaveform.cpp
  - src/ui/ScrollingWaveform.h
---

## Problem

The scrolling waveform display (CDJ-style fixed center playhead view) exhibits a flickering effect during playback. This affects the visual experience when mixing and monitoring track position.

The ScrollingWaveform component uses JUCE's AudioThumbnail for rendering. The flickering may be caused by:
- Timer-driven repaints at 30Hz conflicting with audio thumbnail updates
- Visible range calculation causing jumps
- Full repaint on each timer tick instead of partial updates

## Solution

TBD - Investigate:
1. Check if AudioThumbnail caching is being used effectively
2. Consider double-buffering the waveform render
3. Review repaint region optimization
4. Potentially use a background thread for thumbnail rendering
5. Check if zoom level changes during playback cause recalculation
