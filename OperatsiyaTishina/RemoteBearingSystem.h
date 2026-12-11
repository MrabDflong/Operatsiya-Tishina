#pragma once

#include "DirectionFinder.h"

#include <optional>

struct DistanceCapture {
    int transmissionFrequencyKHz = 0;
    int postNumber = 0;

    float distanceKm = 0.0f;
    float uncertaintyKm = 0.0f;

    float observerEast = 0.0f;
    float observerNorth = 0.0f;

    int missionNumber = 0;
};

class RemoteBearingSystem {
public:
    std::optional<BearingCapture> requestReport(int postNumber, int frequencyKHz) const;

    std::optional<DistanceCapture> requestDistanceReport(int postNumber,int frequencyKHz) const;
};
