#pragma once

#include <algorithm>
#include <cmath>

namespace BearingMeasurement {

    inline constexpr float minimumUsableQuality = 0.25f;

    // Convert reception quality into estimated angular uncertainty.
    inline float uncertaintyDegrees(float confidence) {
        float measurementQuality = std::clamp(
            (confidence - minimumUsableQuality) /
            (1.0f - minimumUsableQuality),
            0.0f,
            1.0f
        );

        return 0.5f + 19.5f * std::pow(
            1.0f - measurementQuality,
            1.5f
        );
    }
}
