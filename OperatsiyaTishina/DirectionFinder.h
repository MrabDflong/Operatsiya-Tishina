#pragma once

#include "Signal.h"
#include "BearingMeasurement.h"

#include <optional>
#include <vector>

// Information currently shown by bearings CRT.
struct BearingReading {
    bool hasSignal = false;
    bool stable = false;

    int transmissionFrequencyKHz = 0;

    float bearingDegrees = 0.0f;

    // 0 = unreliable, 1 = excellent reception.
    float confidence = 0.0f;

    float uncertaintyDegrees = 45.0f;
};

// Bearing saved for map later.
struct BearingCapture {
    int transmissionFrequencyKHz = 0;

    int postNumber = 1;

    float bearingDegrees = 0.0f;
    float uncertaintyDegrees = 0.0f;

    // Observer location on Sector 04 grid.
    float observerEast = 0.0f;
    float observerNorth = 0.0f;

    int missionNumber = 0;
};

class DirectionFinder {
public:
    void update(
        const SignalReading& signal,
        float deltaTime,
        float elapsedTime
    );

    const BearingReading& getReading() const;

    // Save bearing when reception is stable.
    bool captureBearing(int missionNumber);

    bool addRemoteBearing(const BearingCapture& report);

    const std::optional<BearingCapture>& getLastCapture() const;

    // Saved bearings. Oldest first.
    const std::vector<BearingCapture>& getCaptures() const;

private:
    BearingReading currentReading;
    std::optional<BearingCapture> lastCapture;

    std::vector<BearingCapture> captures;

    float stableReceptionSeconds = 0.0f;

    int trackedTransmissionFrequencyKHz = 0;

    static constexpr float requiredConfidence = BearingMeasurement::minimumUsableQuality;

    static constexpr float requiredStableSeconds = 1.0f;
};
