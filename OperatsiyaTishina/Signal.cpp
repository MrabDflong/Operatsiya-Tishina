#include "Signal.h"

#include <algorithm>
#include <cmath>



SignalReading SignalEnvironment::sample(
    int frequencyKHz,
    int bandwidthKHz
) const {
    float totalPower = 0.0f;
    float strongestPower = 0.0f;

    int strongestSeparationKHz = 0;
    int strongestRequiredBandwidthKHz = 0;

    // Half-width of the selected receiver filter.
    float halfBandwidth = std::max(1.0f, static_cast<float>(bandwidthKHz) * 0.5f);

    for (const Transmission& transmission : transmissions) {
        int separationKHz = std::abs(frequencyKHz - transmission.frequencyKHz);

        // Broad response used to detect nearby transmissions.
        float tuningMatch = std::clamp(
            1.0f -
            static_cast<float>(separationKHz) /
            static_cast<float>(transmission.detectionRangeKHz),
            0.0f,
            1.0f
        );

        // Fourth-order filter response.
        // Nearby transmissions are increasingly rejected as the receiver bandwidth becomes narrower.
        float ratio = static_cast<float>(separationKHz) / halfBandwidth;

        float ratioSquared = ratio * ratio;

        float filterWeight = 1.0f / (1.0f + ratioSquared * ratioSquared);

        float receivedPower =
            tuningMatch *
            transmission.power *
            filterWeight;

        totalPower += receivedPower;

        // Remember which transmission currently dominates.
        if (receivedPower > strongestPower) {
            strongestPower = receivedPower;
            strongestSeparationKHz = separationKHz;

            strongestRequiredBandwidthKHz = transmission.requiredBandwidthKHz;
        }
    }

    SignalReading reading;

    reading.strength = std::clamp(
        totalPower,
        0.0f,
        1.0f
    );

    // Wider filtering admits more background noise.
    float bandwidthFraction = std::clamp(
        (static_cast<float>(bandwidthKHz) - 20.0f) /
        180.0f,
        0.0f,
        1.0f
    );

    reading.noiseFloor = 0.04f + bandwidthFraction * 0.10f;

    // Energy from competing transmissions.
    float interference = std::max(0.0f, totalPower - strongestPower);

    if (strongestPower > 0.0f) {
        // Cleanliness of the received signal.
        reading.clarity = strongestPower / (
            strongestPower +
            reading.noiseFloor +
            interference
            );

        // Precision of frequency alignment.
        constexpr float fineLockRangeKHz = 10.0f;

        reading.fineLock = std::clamp(
            1.0f -
            static_cast<float>(strongestSeparationKHz) /
            fineLockRangeKHz,
            0.0f,
            1.0f
        );

        // An overly narrow filter removes useful content.
        if (strongestRequiredBandwidthKHz > 0) {
            reading.contentRetention = std::clamp(
                static_cast<float>(bandwidthKHz) /
                static_cast<float>(strongestRequiredBandwidthKHz),
                0.0f,
                1.0f
            );
        }

        // Usable reception requires a clean, complete, accurately tuned transmission.
        reading.usableQuality =
            reading.clarity *
            reading.contentRetention *
            reading.fineLock;
    }

    return reading;
}


