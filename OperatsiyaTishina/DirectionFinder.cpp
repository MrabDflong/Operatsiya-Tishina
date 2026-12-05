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

    // RP-01 is the player's own listening station.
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
        uncertainty *
        (
            0.45f * std::sin(
                elapsedTime * 2.3f +
                selected->frequencyKHz * 0.013f
            ) +
            0.18f * std::sin(
                elapsedTime * 6.1f +
                selected->frequencyKHz * 0.021f
            )
            );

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
    // Don't save unreliable measurement.
    if (!currentReading.hasSignal || !currentReading.stable) {

        return false;
    }

    BearingCapture capture;

    capture.transmissionFrequencyKHz = currentReading.transmissionFrequencyKHz;

    capture.bearingDegrees = currentReading.bearingDegrees;

    capture.uncertaintyDegrees = currentReading.uncertaintyDegrees;

    capture.observerEast = listeningPostEast;
    capture.observerNorth = listeningPostNorth;

    lastCapture = capture;

    captures.push_back(capture);

    // Limit memory use.
    constexpr std::size_t maximumCaptures = 64;

    if (captures.size() > maximumCaptures) {
        captures.erase(captures.begin());
    }

    return true;
}

const std::optional<BearingCapture>&
DirectionFinder::getLastCapture() const {
    return lastCapture;
}

const std::vector<BearingCapture>&
DirectionFinder::getCaptures() const {
    return captures;
}
