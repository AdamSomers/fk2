#include "TrackMetadata.h"

namespace fk2 {

juce::File TrackMetadata::getSidecarPath(const juce::File& audioFile) {
    return audioFile.getSiblingFile(audioFile.getFileNameWithoutExtension() + ".fk2");
}

void TrackMetadata::setDetected(const BpmResult& result) {
    bpm = result.bpm;
    bpmConfidence = result.confidence;
    firstBeatTime = result.firstBeatTime;
    downbeatPosition = 0;
    bpmUserEdited = false;
}

TrackMetadata TrackMetadata::loadFromFile(const juce::File& sidecarFile) {
    TrackMetadata metadata;

    if (!sidecarFile.existsAsFile()) {
        return metadata;
    }

    const auto jsonText = sidecarFile.loadFileAsString();
    const auto json = juce::JSON::parse(jsonText);

    if (!json.isObject()) {
        // Corrupt or invalid JSON - return default metadata
        return metadata;
    }

    // Read fields with defaults
    metadata.bpm = json.getProperty("bpm", 0.0);
    metadata.firstBeatTime = json.getProperty("firstBeatTime", 0.0);
    metadata.downbeatPosition = json.getProperty("downbeatPosition", 0);
    metadata.bpmUserEdited = json.getProperty("bpmUserEdited", false);
    metadata.bpmConfidence = json.getProperty("bpmConfidence", 0.0);
    metadata.cuePoint = json.getProperty("cuePoint", -1.0);

    metadata.version = json.getProperty("version", 1);

    return metadata;
}

void TrackMetadata::saveToFile(const juce::File& sidecarFile) const {
    auto* obj = new juce::DynamicObject();

    // Format version for forward compatibility
    obj->setProperty("version", kFormatVersion);

    // BPM and beat grid data
    obj->setProperty("bpm", bpm);
    obj->setProperty("firstBeatTime", firstBeatTime);
    obj->setProperty("downbeatPosition", downbeatPosition);
    obj->setProperty("bpmUserEdited", bpmUserEdited);
    obj->setProperty("bpmConfidence", bpmConfidence);
    obj->setProperty("cuePoint", cuePoint);

    juce::var json(obj);

    // Write to temp file first, then rename for atomic operation
    const auto tempFile = sidecarFile.getSiblingFile(
        sidecarFile.getFileName() + ".tmp");

    if (tempFile.replaceWithText(juce::JSON::toString(json, true))) {
        // Atomic rename
        if (!tempFile.moveFileTo(sidecarFile)) {
            // If rename fails, try direct write as fallback
            sidecarFile.replaceWithText(juce::JSON::toString(json, true));
            tempFile.deleteFile();
        }
    } else {
        // Direct write as fallback
        sidecarFile.replaceWithText(juce::JSON::toString(json, true));
    }
}

} // namespace fk2
