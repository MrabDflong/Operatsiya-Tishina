#pragma once

#include "DirectionFinder.h"

#include <optional>

class RemoteBearingSystem {
public:
    // Generate report from specified remote listening post. Returns no report if the station is unavailable.
    std::optional<BearingCapture> requestReport(int postNumber, int frequencyKHz) const;
};
