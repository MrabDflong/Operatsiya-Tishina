#include "Signal.h"

#include <algorithm>
#include <cmath>
#include <limits>




SignalReading SignalEnvironment::sample(int frequencyKHz, int bandwidthKHz) const {
    float totalPower = 0.0f;
    float selectedPower = 0.0f;

    int closestSeparationKHz = std::numeric_limits<int>::max();
    int selectedRequiredBandwidthKHz = 0;
    int selectedFrequencyKHz = 0;

    float halfBandwidth = std::max(
        1.0f,
        static_cast<float>(bandwidthKHz) * 0.5f
    );

    for (const Transmission& transmission : transmissions) {
        int separationKHz = std::abs(frequencyKHz - transmission.frequencyKHz);

        float tuningMatch = std::clamp(
            1.0f -
            static_cast<float>(separationKHz) /
            static_cast<float>(transmission.detectionRangeKHz),
            0.0f,
            1.0f
        );

        float ratio = static_cast<float>(separationKHz) / halfBandwidth;

        float ratioSquared = ratio * ratio;

        float filterWeight = 1.0f / (1.0f + ratioSquared * ratioSquared);

        float receivedPower =
            tuningMatch *
            transmission.power *
            filterWeight;

        totalPower += receivedPower;

        // Prefer nearest station that is actually detectable. On an equal-distance tie, prefer stronger one.
        constexpr float detectionThreshold = 0.001f;

        if (receivedPower > detectionThreshold &&
            (separationKHz < closestSeparationKHz ||
                (separationKHz == closestSeparationKHz &&
                    receivedPower > selectedPower))) {

            selectedPower = receivedPower;
            closestSeparationKHz = separationKHz;

            selectedRequiredBandwidthKHz = transmission.requiredBandwidthKHz;

            selectedFrequencyKHz = transmission.frequencyKHz;
        }
    }

    SignalReading reading;

    reading.strength = std::clamp(
        totalPower,
        0.0f,
        1.0f
    );

    float bandwidthFraction = std::clamp(
        (static_cast<float>(bandwidthKHz) - 20.0f) /
        180.0f,
        0.0f,
        1.0f
    );

    reading.noiseFloor = 0.04f + bandwidthFraction * 0.10f;

    if (selectedFrequencyKHz != 0) {
        reading.transmissionFrequencyKHz = selectedFrequencyKHz;

        // All other received power counts as interference.
        float interference = std::max(
            0.0f,
            totalPower - selectedPower
        );

        reading.clarity = selectedPower / (
            selectedPower +
            reading.noiseFloor +
            interference
            );

        constexpr float fineLockRangeKHz = 10.0f;

        reading.fineLock = std::clamp(
            1.0f -
            static_cast<float>(closestSeparationKHz) /
            fineLockRangeKHz,
            0.0f,
            1.0f
        );

        if (selectedRequiredBandwidthKHz > 0) {
            reading.contentRetention = std::clamp(
                static_cast<float>(bandwidthKHz) /
                static_cast<float>(selectedRequiredBandwidthKHz),
                0.0f,
                1.0f
            );
        }

        reading.usableQuality = reading.clarity * reading.contentRetention * reading.fineLock;
    }

    return reading;
}



