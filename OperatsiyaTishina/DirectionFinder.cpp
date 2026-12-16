#include "DirectionFinder.h"
#include "MapGrid.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
    float normaliseBearing(float degrees) {
        float result = std::fmod(degrees, 360.0f);

        if (result < 0.0f) {
            result += 360.0f;
        }

        return result;
    }
}

void DirectionFinder::update(const SignalReading& signal, float deltaTime, float elapsedTime) {

    const MapGrid::Transmitter* selected = MapGrid::findTransmitter(signal.transmissionFrequencyKHz);


    if (selected == nullptr || signal.strength < 0.10f || signal.fineLock <= 0.0f) {

        currentReading = BearingReading{};
        stableReceptionSeconds = 0.0f;
        trackedTransmissionFrequencyKHz = 0;

        return;
    }


    if (trackedTransmissionFrequencyKHz != signal.transmissionFrequencyKHz) {

        trackedTransmissionFrequencyKHz = signal.transmissionFrequencyKHz;

        stableReceptionSeconds = 0.0f;
    }


    const MapGrid::Position& observer = MapGrid::listeningPosts[0].position;

    float trueBearing = MapGrid::bearingDegrees(observer, selected->position);

    // Bearing confidence
    float confidence = std::clamp(
        signal.usableQuality,
        0.0f,
        1.0f
    );


    // Bearing measurement uncertainty

    float uncertainty = BearingMeasurement::uncertaintyDegrees(confidence);

    // Simulated measurement instability.
    float drift =
        uncertainty * (
            0.40f * std::sin(elapsedTime * 0.85f + selected->frequencyKHz * 0.013f) +
            0.18f * std::sin(elapsedTime * 2.10f + selected->frequencyKHz * 0.021f)
        );


    currentReading.hasSignal = true;


    currentReading.transmissionFrequencyKHz = signal.transmissionFrequencyKHz;

    currentReading.bearingDegrees = normaliseBearing(trueBearing + drift);

    currentReading.confidence = confidence;
    currentReading.uncertaintyDegrees = uncertainty;

    // Reception must remain sufficiently clear before direction-finding instrument reports a lock.
    if (confidence >= requiredConfidence) {
        stableReceptionSeconds += std::clamp(
            deltaTime,
            0.0f,
            0.1f
        );
    }
    else {
        stableReceptionSeconds = 0.0f;
    }

    currentReading.stable = stableReceptionSeconds >= requiredStableSeconds;
}

const BearingReading& DirectionFinder::getReading() const {
    return currentReading;
}

bool DirectionFinder::captureBearing(int missionNumber) {
    // Don't save bad measurement.
    if (missionNumber <= 0 || !currentReading.hasSignal || !currentReading.stable) {

        return false;
    }

    BearingCapture capture;

    capture.missionNumber = missionNumber;

    capture.transmissionFrequencyKHz = currentReading.transmissionFrequencyKHz;

    capture.bearingDegrees = currentReading.bearingDegrees;

    capture.uncertaintyDegrees = currentReading.uncertaintyDegrees;

    capture.postNumber = 1;

    capture.observerEast = MapGrid::listeningPosts[0].position.east;

    capture.observerNorth = MapGrid::listeningPosts[0].position.north;

    lastCapture = capture;

    captures.push_back(capture);

    // Limit memory use.
    constexpr std::size_t maximumCaptures = 64;

    if (captures.size() > maximumCaptures) {
        captures.erase(captures.begin());
    }

    return true;
}



bool DirectionFinder::addRemoteBearing(const BearingCapture& report) {
    // Only registered remote posts may submit reports.
    bool recognisedPost = std::any_of(MapGrid::listeningPosts.begin(), MapGrid::listeningPosts.end(),
        [&](const MapGrid::ListeningPost& post) {
            return post.number == report.postNumber && post.number != 1;
        }
    );

    if (!recognisedPost) {
        return false;
    }

    if (MapGrid::findTransmitter(report.transmissionFrequencyKHz) == nullptr) {
        return false;
    }


    bool alreadyReceived = std::any_of(captures.begin(), captures.end(),
        [&](const BearingCapture& saved) {
            return
                saved.missionNumber == report.missionNumber &&
                saved.transmissionFrequencyKHz ==
                report.transmissionFrequencyKHz &&
                saved.postNumber == report.postNumber;
        }
    );

    if (alreadyReceived) {
        return false;
    }

    captures.push_back(report);

    constexpr std::size_t maximumCaptures = 64;

    if (captures.size() > maximumCaptures) {
        captures.erase(captures.begin());
    }

    return true;
}



const std::optional<BearingCapture>& DirectionFinder::getLastCapture() const {
    return lastCapture;
}

const std::vector<BearingCapture>& DirectionFinder::getCaptures() const {
    return captures;
}
