#include "Signal.h"

#include <algorithm>
#include <cmath>

SignalReading SignalEnvironment::sample(int frequencyKHz) const {
    float totalPower = 0.0f;
    float strongestPower = 0.0f;

    // Frequency separation from strongest received transmission.
    int strongestSeparationKHz = 0;

    // Calculate contribution from each transmission.
    for (const Transmission& transmission : transmissions) {
        int separationKHz = std::abs(frequencyKHz - transmission.frequencyKHz);

        // Signal strength decreases with frequency separation.
        float tuningMatch = std::clamp(
            1.0f -
            static_cast<float>(separationKHz) /
            static_cast<float>(transmission.detectionRangeKHz),
            0.0f,
            1.0f
        );

        float receivedPower = tuningMatch * transmission.power;

        totalPower += receivedPower;

        if (receivedPower > strongestPower) {
            strongestPower = receivedPower;
            strongestSeparationKHz = separationKHz;
        }
    }

    SignalReading reading;

    // Total received signal strength. Limited to 0–1.
    reading.strength = std::clamp(
        totalPower,
        0.0f,
        1.0f
    );

    // Other transmissions contribute interference.
    float interference = totalPower - strongestPower;

    // Clarity depends on strongest signal compared with background noise and competing transmissions.
    if (strongestPower > 0.0f) {
        reading.clarity = strongestPower / (
            strongestPower +
            reading.noiseFloor +
            interference
            );
    }

    // Fine alignment uses a much narrower range than main signal-strength calculation.
    constexpr float fineLockRangeKHz = 10.0f;

    if (strongestPower > 0.0f) {
        reading.fineLock = std::clamp(
            1.0f -
            static_cast<float>(strongestSeparationKHz) /
            fineLockRangeKHz,
            0.0f,
            1.0f
        );
    }

    return reading;
}
