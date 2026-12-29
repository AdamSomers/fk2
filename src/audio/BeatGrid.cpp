#include "BeatGrid.h"
#include <cmath>
#include <algorithm>

namespace fk2 {

BeatGrid::BeatGrid(double bpm, double firstBeatTime, int downbeatPosition)
    : bpm_(bpm)
    , firstBeatTime_(firstBeatTime)
    , downbeatPosition_(juce::jlimit(0, kBeatsPerBar - 1, downbeatPosition))
{
}

void BeatGrid::setBpm(double newBpm) {
    if (newBpm > 0.0 && std::abs(newBpm - bpm_) > 0.001) {
        bpm_ = newBpm;
        notifyListeners();
    }
}

void BeatGrid::setFirstBeatTime(double time) {
    if (std::abs(time - firstBeatTime_) > 0.0001) {
        firstBeatTime_ = time;
        notifyListeners();
    }
}

void BeatGrid::setDownbeatPosition(int position) {
    const int clamped = juce::jlimit(0, kBeatsPerBar - 1, position);
    if (clamped != downbeatPosition_) {
        downbeatPosition_ = clamped;
        notifyListeners();
    }
}

void BeatGrid::shiftGrid(double deltaSeconds) {
    if (std::abs(deltaSeconds) > 0.0001) {
        firstBeatTime_ += deltaSeconds;
        notifyListeners();
    }
}

double BeatGrid::getBeatTimeAt(int beatIndex) const {
    if (bpm_ <= 0.0) {
        return 0.0;
    }
    const double beatPeriod = 60.0 / bpm_;
    return firstBeatTime_ + (beatIndex * beatPeriod);
}

int BeatGrid::getBeatIndexAtTime(double time) const {
    if (bpm_ <= 0.0) {
        return 0;
    }
    const double beatPeriod = 60.0 / bpm_;
    return static_cast<int>(std::round((time - firstBeatTime_) / beatPeriod));
}

int BeatGrid::getBeatIndexAtOrBefore(double time) const {
    if (bpm_ <= 0.0) {
        return 0;
    }
    // The small offset keeps a time that is exactly on a beat on that beat
    // despite floating-point error.
    return static_cast<int>(std::floor((time - firstBeatTime_) * bpm_ / 60.0 + 1.0e-6));
}

int64_t BeatGrid::getBeatSampleAt(int beatIndex, double sampleRate) const {
    double beatTime = getBeatTimeAt(beatIndex);
    return static_cast<int64_t>(std::llround(beatTime * sampleRate));
}

int BeatGrid::getBeatIndexAtSample(int64_t samplePosition, double sampleRate) const {
    if (sampleRate <= 0.0) {
        return 0;
    }
    double time = static_cast<double>(samplePosition) / sampleRate;
    return getBeatIndexAtTime(time);
}

std::vector<double> BeatGrid::getBeatsInRange(double startTime, double endTime) const {
    std::vector<double> beats;

    if (bpm_ <= 0.0 || startTime > endTime) {
        return beats;
    }

    const double beatPeriod = 60.0 / bpm_;

    // Calculate beat indices for range
    const int startIndex = static_cast<int>(std::floor((startTime - firstBeatTime_) / beatPeriod));
    const int endIndex = static_cast<int>(std::ceil((endTime - firstBeatTime_) / beatPeriod));

    // Reserve estimated capacity
    beats.reserve(static_cast<size_t>(endIndex - startIndex + 1));

    for (int i = startIndex; i <= endIndex; ++i) {
        const double beatTime = getBeatTimeAt(i);
        if (beatTime >= startTime && beatTime <= endTime) {
            beats.push_back(beatTime);
        }
    }

    return beats;
}

bool BeatGrid::isDownbeat(int beatIndex) const {
    // Adjust for downbeat position offset
    // If downbeatPosition is 2, then beat 2, 6, 10, etc. are downbeats
    const int adjustedIndex = beatIndex - downbeatPosition_;

    // Handle negative indices correctly
    const int mod = adjustedIndex % kBeatsPerBar;
    return mod == 0 || (mod == -kBeatsPerBar);
}

void BeatGrid::addListener(Listener* listener) {
    if (listener != nullptr) {
        listeners_.push_back(listener);
    }
}

void BeatGrid::removeListener(Listener* listener) {
    auto it = std::find(listeners_.begin(), listeners_.end(), listener);
    if (it != listeners_.end()) {
        listeners_.erase(it);
    }
}

void BeatGrid::notifyListeners() {
    for (auto* listener : listeners_) {
        if (listener != nullptr) {
            listener->beatGridChanged(*this);
        }
    }
}

double BeatGrid::getNearestBeatTime(double time) const {
    const int beatIndex = getBeatIndexAtTime(time);
    return getBeatTimeAt(beatIndex);
}

} // namespace fk2
