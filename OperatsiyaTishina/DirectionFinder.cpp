#include "DirectionFinder.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace {
    constexpr float pi = 3.14159265358979323846f;

    constexpr float listeningPostEast = 12.0f;
    constexpr float listeningPostNorth = 18.0f;

    struct TransmitterPosition {
        int frequencyKHz;
        float east;
        float north;
    };

    constexpr std::array<TransmitterPosition, 4> transmitters{ {
        { 6532, 48.0f, 62.0f },  // Station 7
        { 6570, 63.0f, 29.0f },  // Nearby transmission
        { 8425,  8.0f, 53.0f },
        { 10900, 70.0f,  8.0f }
    } };

    // Keep angle between 0 and 360.
    float normaliseBearing(float degrees) {
        float result = std::fmod(degrees, 360.0f);

        if (result < 0.0f) {
            result += 360.0f;
        }

        return result;
    }
}

void DirectionFinder::update(const SignalReading& signal, float deltaTime, float elapsedTime) {

    const TransmitterPosition* selected = nullptr;

    for (const TransmitterPosition& transmitter : transmitters) {
        if (transmitter.frequencyKHz ==
            signal.transmissionFrequencyKHz) {

            selected = &transmitter;
            break;
        }
    }


    if (selected == nullptr ||
        signal.strength < 0.10f ||
        signal.fineLock <= 0.0f) {

        currentReading = BearingReading{};
        stableReceptionSeconds = 0.0f;
        return;
    }

    float deltaEast = selected->east - listeningPostEast;

    float deltaNorth = selected->north - listeningPostNorth;

    // atan2(east, north) produces a bearing measured clockwise from north.
    float trueBearing = normaliseBearing(
        std::atan2(deltaEast, deltaNorth) *
        180.0f / pi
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
