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


    if (selected == nullptr ||
        signal.strength < 0.10f ||
        signal.fineLock <= 0.0f) {

        currentReading = BearingReading{};
        stableReceptionSeconds = 0.0f;
        return;
    }

    const MapGrid::Position& observer = MapGrid::listeningPosts[0].position;

    float trueBearing = MapGrid::bearingDegrees(
        observer,
        selected->position
    );

    // Bearing confidence.
    float confidence = std::clamp(
        signal.usableQuality,
        0.0f,
        1.0f
    );

    // Very clean signal approaches two degrees uncertainty.
    float uncertainty = 2.0f + (1.0f - confidence) * 35.0f;

    // Simulated measurement instability.
    float drift =
        uncertainty * (0.45f * std::sin(elapsedTime * 2.3f + 
            selected->frequencyKHz * 0.013f) + 0.18f * std::sin(elapsedTime * 6.1f +
            selected->frequencyKHz * 0.021f)
        );

    if (confidence >= requiredConfidence) {
        drift *= 0.05f;
    }

    currentReading.hasSignal = true;


    currentReading.transmissionFrequencyKHz = selected->frequencyKHz;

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

bool DirectionFinder::captureBearing() {
    // Don't save bad measurement.
    if (!currentReading.hasSignal || !currentReading.stable) {

        return false;
    }

    BearingCapture capture;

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


bool DirectionFinder::requestRemoteBearings() {
    // User has to capture a bearing first.
    if (!lastCapture ||
        !currentReading.hasSignal ||
        !currentReading.stable) {
        return false;
    }

    int frequencyKHz = currentReading.transmissionFrequencyKHz;


    if (lastCapture->transmissionFrequencyKHz != frequencyKHz) {
        return false;
    }

    const MapGrid::Transmitter* transmitter = MapGrid::findTransmitter(frequencyKHz);

    if (transmitter == nullptr) {
        return false;
    }

    bool addedAny = false;

    for (std::size_t i = 1;
        i < MapGrid::listeningPosts.size();
        ++i) {

        const MapGrid::ListeningPost& post =
            MapGrid::listeningPosts[i];

        bool alreadyReceived = std::any_of(
            captures.begin(),
            captures.end(),
            [&](const BearingCapture& saved) {
                return
                    saved.transmissionFrequencyKHz == frequencyKHz &&
                    saved.postNumber == post.number;
            }
        );

        if (alreadyReceived) {
            continue;
        }

        BearingCapture capture;

        capture.transmissionFrequencyKHz = frequencyKHz;
        capture.postNumber = post.number;

        capture.observerEast = post.position.east;
        capture.observerNorth = post.position.north;

        capture.bearingDegrees = MapGrid::bearingDegrees(post.position,transmitter->position);

        capture.uncertaintyDegrees = 2.0f;

        captures.push_back(capture);
        addedAny = true;
    }

    constexpr std::size_t maximumCaptures = 64;

    while (captures.size() > maximumCaptures) {
        captures.erase(captures.begin());
    }

    return addedAny;
}



const std::optional<BearingCapture>&
DirectionFinder::getLastCapture() const {
    return lastCapture;
}

const std::vector<BearingCapture>&
DirectionFinder::getCaptures() const {
    return captures;
}
