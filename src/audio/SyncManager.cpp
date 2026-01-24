#include "SyncManager.h"
#include <cmath>

namespace fk2 {

SyncManager::SyncManager()
    : masterDeck_(static_cast<int>(DeckIndex::None))
    , syncEnabledA_(false)
    , syncEnabledB_(false)
    , beatGridA_(nullptr)
    , beatGridB_(nullptr)
{
}

void SyncManager::setMasterDeck(DeckIndex deck)
{
    masterDeck_.store(static_cast<int>(deck), std::memory_order_relaxed);
}

DeckIndex SyncManager::getMasterDeck() const
{
    return static_cast<DeckIndex>(masterDeck_.load(std::memory_order_relaxed));
}

void SyncManager::setSyncEnabled(DeckIndex deck, bool enabled)
{
    if (deck == DeckIndex::A) {
        syncEnabledA_.store(enabled, std::memory_order_relaxed);
    } else if (deck == DeckIndex::B) {
        syncEnabledB_.store(enabled, std::memory_order_relaxed);
    }

    // Auto-assign master: if enabling sync and no master set, make this deck master
    if (enabled && getMasterDeck() == DeckIndex::None) {
        setMasterDeck(deck);
    }
}

bool SyncManager::isSyncEnabled(DeckIndex deck) const
{
    if (deck == DeckIndex::A) {
        return syncEnabledA_.load(std::memory_order_relaxed);
    } else if (deck == DeckIndex::B) {
        return syncEnabledB_.load(std::memory_order_relaxed);
    }
    return false;
}

void SyncManager::setBeatGrid(DeckIndex deck, const BeatGrid* grid)
{
    // Use release ordering to ensure grid contents are visible to readers
    if (deck == DeckIndex::A) {
        beatGridA_.store(grid, std::memory_order_release);
    } else if (deck == DeckIndex::B) {
        beatGridB_.store(grid, std::memory_order_release);
    }
}

const BeatGrid* SyncManager::getBeatGrid(DeckIndex deck) const
{
    // Use acquire ordering to synchronize with release in setBeatGrid
    if (deck == DeckIndex::A) {
        return beatGridA_.load(std::memory_order_acquire);
    } else if (deck == DeckIndex::B) {
        return beatGridB_.load(std::memory_order_acquire);
    }
    return nullptr;
}

double SyncManager::getSyncedPlaybackRate(DeckIndex deck, double deckBaseBpm) const
{
    // Master deck defines tempo, no rate adjustment needed
    if (deck == getMasterDeck()) {
        return 1.0;
    }

    // Sync not enabled for this deck, no adjustment
    if (!isSyncEnabled(deck)) {
        return 1.0;
    }

    // No master set, no adjustment
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None) {
        return 1.0;
    }

    // Get master beat grid for BPM
    const BeatGrid* masterGrid = getBeatGrid(master);
    if (masterGrid == nullptr) {
        return 1.0;
    }

    double masterBpm = masterGrid->getBpm();
    if (masterBpm <= 0.0) {
        return 1.0;
    }

    // Invalid deck BPM, can't calculate ratio
    if (deckBaseBpm <= 0.0) {
        return 1.0;
    }

    // Return ratio: masterBpm / deckBaseBpm
    return masterBpm / deckBaseBpm;
}

double SyncManager::getBeatPhase(DeckIndex deck, double positionSeconds) const
{
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr) {
        return 0.0;
    }

    double bpm = grid->getBpm();
    if (bpm <= 0.0) {
        return 0.0;
    }

    double beatPeriod = 60.0 / bpm;
    double relativePosition = positionSeconds - grid->getFirstBeatTime();
    double phase = std::fmod(relativePosition / beatPeriod, 1.0);

    // Normalize negative phase to positive (0.0-1.0)
    if (phase < 0.0) {
        phase += 1.0;
    }

    return phase;
}

double SyncManager::getBarPhase(DeckIndex deck, double positionSeconds) const
{
    const BeatGrid* grid = getBeatGrid(deck);
    if (grid == nullptr) {
        return 0.0;
    }

    double bpm = grid->getBpm();
    if (bpm <= 0.0) {
        return 0.0;
    }

    double beatPeriod = 60.0 / bpm;

    // Account for downbeat position offset
    // downbeatPosition indicates which beat (0-3) is "beat 1"
    double downbeatOffset = grid->getDownbeatPosition() * beatPeriod;
    double relativePosition = positionSeconds - grid->getFirstBeatTime() + downbeatOffset;

    // Bar phase is 0.0-4.0 (4 beats per bar)
    double phase = std::fmod(relativePosition / beatPeriod, 4.0);

    // Normalize negative phase to positive (0.0-4.0)
    if (phase < 0.0) {
        phase += 4.0;
    }

    return phase;
}

double SyncManager::getNextMasterDownbeat(double masterPosition) const
{
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None) {
        return masterPosition;
    }

    const BeatGrid* grid = getBeatGrid(master);
    if (grid == nullptr) {
        return masterPosition;
    }

    double bpm = grid->getBpm();
    if (bpm <= 0.0) {
        return masterPosition;
    }

    // Get current beat index
    int currentBeatIndex = grid->getBeatIndexAtTime(masterPosition);

    // Downbeats occur at beat indices where (index - downbeatPosition) % 4 == 0
    // Find next downbeat index
    int downbeatPosition = grid->getDownbeatPosition();

    // Adjust current index to find next downbeat
    // We want the next beat index where (index % 4) == downbeatPosition
    int beatsIntoBar = (currentBeatIndex - downbeatPosition) % 4;
    if (beatsIntoBar < 0) {
        beatsIntoBar += 4;
    }

    // Beats until next downbeat (if we're on a downbeat, go to next one)
    int beatsUntilDownbeat = (4 - beatsIntoBar) % 4;
    if (beatsUntilDownbeat == 0) {
        beatsUntilDownbeat = 4;  // If on downbeat, go to next one
    }

    int nextDownbeatIndex = currentBeatIndex + beatsUntilDownbeat;
    return grid->getBeatTimeAt(nextDownbeatIndex);
}

double SyncManager::getQuantizedStartPosition(double masterPosition, int /*slaveStartBeatIndex*/) const
{
    // If syncToDownbeat is true, wait for next downbeat (more musical)
    // If false (default), wait for next beat only (faster sync)
    if (syncToDownbeat_.load(std::memory_order_relaxed)) {
        return getNextMasterDownbeat(masterPosition);
    } else {
        return getNextMasterBeat(masterPosition);
    }
}

void SyncManager::setSyncToDownbeat(bool toDownbeat)
{
    syncToDownbeat_.store(toDownbeat, std::memory_order_relaxed);
}

bool SyncManager::isSyncToDownbeat() const
{
    return syncToDownbeat_.load(std::memory_order_relaxed);
}

double SyncManager::getNextMasterBeat(double masterPosition) const
{
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None) {
        return masterPosition;
    }

    const BeatGrid* grid = getBeatGrid(master);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return masterPosition;
    }

    // Get current beat index using floor-based calculation
    int currentBeatIndex = grid->getBeatIndexAtTime(masterPosition);
    // Return time of next beat
    return grid->getBeatTimeAt(currentBeatIndex + 1);
}

// =========================================================================
// Sample-based methods for sample-accurate sync
// =========================================================================

int64_t SyncManager::getNextMasterBeatSample(int64_t masterSamplePosition, double sampleRate) const
{
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None || sampleRate <= 0.0) {
        return masterSamplePosition;
    }

    const BeatGrid* grid = getBeatGrid(master);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return masterSamplePosition;
    }

    // Get current beat index from sample position
    int currentBeatIndex = grid->getBeatIndexAtSample(masterSamplePosition, sampleRate);
    // Return sample position of next beat
    return grid->getBeatSampleAt(currentBeatIndex + 1, sampleRate);
}

int64_t SyncManager::getNextMasterDownbeatSample(int64_t masterSamplePosition, double sampleRate) const
{
    DeckIndex master = getMasterDeck();
    if (master == DeckIndex::None || sampleRate <= 0.0) {
        return masterSamplePosition;
    }

    const BeatGrid* grid = getBeatGrid(master);
    if (grid == nullptr || grid->getBpm() <= 0.0) {
        return masterSamplePosition;
    }

    // Convert sample position to time for beat index calculation
    double masterTime = static_cast<double>(masterSamplePosition) / sampleRate;
    int currentBeatIndex = grid->getBeatIndexAtTime(masterTime);

    // Find next downbeat index (same logic as getNextMasterDownbeat)
    int downbeatPosition = grid->getDownbeatPosition();
    int beatsIntoBar = (currentBeatIndex - downbeatPosition) % 4;
    if (beatsIntoBar < 0) {
        beatsIntoBar += 4;
    }

    int beatsUntilDownbeat = (4 - beatsIntoBar) % 4;
    if (beatsUntilDownbeat == 0) {
        beatsUntilDownbeat = 4;  // If on downbeat, go to next one
    }

    int nextDownbeatIndex = currentBeatIndex + beatsUntilDownbeat;
    return grid->getBeatSampleAt(nextDownbeatIndex, sampleRate);
}

int64_t SyncManager::getQuantizedStartSample(int64_t masterSamplePosition, double sampleRate) const
{
    // If syncToDownbeat is true, wait for next downbeat (more musical)
    // If false (default), wait for next beat only (faster sync)
    if (syncToDownbeat_.load(std::memory_order_relaxed)) {
        return getNextMasterDownbeatSample(masterSamplePosition, sampleRate);
    } else {
        return getNextMasterBeatSample(masterSamplePosition, sampleRate);
    }
}

} // namespace fk2
