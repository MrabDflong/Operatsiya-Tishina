#include "Signal.h"
#include "MapGrid.h"

#include <algorithm>
#include <cmath>
#include <limits>



void SignalEnvironment::retireTransmitter(int frequencyKHz, double now) {
    constexpr double shutdownDelaySeconds = 15.0;

    for (Transmission& transmission : transmissions) {
        if (!transmission.active || transmission.shutdownAt >= 0.0) {

            continue;
        }

        if (MapGrid::sameTransmitter(transmission.frequencyKHz, frequencyKHz)) {
            transmission.shutdownAt = now + shutdownDelaySeconds;

            transmission.frequencyChangeAt = -1.0;
        }
    }
}


bool SignalEnvironment::scheduleFrequencyChange(int frequencyKHz, double now, double delaySeconds) {
    for (Transmission& transmission : transmissions) {

        if (!transmission.active || transmission.shutdownAt >= 0.0 || transmission.frequencyChangeAt >= 0.0) {

            continue;
        }

        if (!MapGrid::sameTransmitter(transmission.frequencyKHz, frequencyKHz)) {
            continue;
        }

        const MapGrid::Transmitter* source = MapGrid::findTransmitter(transmission.frequencyKHz);

        if (source == nullptr || source->alternateFrequencyKHz <= 0) {

            return false;
        }

        if (transmission.frequencyKHz != source->frequencyKHz) {
            return false;
        }

        transmission.frequencyChangeAt = now + (std::max)(0.0, delaySeconds);

        return true;
    }

    return false;
}


int SignalEnvironment::getActiveFrequencyKHz(int frequencyKHz) const {
    for (const Transmission& transmission : transmissions) {

        if (transmission.active && MapGrid::sameTransmitter(transmission.frequencyKHz, frequencyKHz)) {

            return transmission.frequencyKHz;
        }
    }

    return 0;
}


void SignalEnvironment::update(double now) {
    for (Transmission& transmission : transmissions) {

        if (!transmission.active) {
            continue;
        }

        if (transmission.shutdownAt >= 0.0) {

            if (now >= transmission.shutdownAt) {
                transmission.active = false;
            }

            continue;
        }

        if (transmission.frequencyChangeAt >= 0.0 && now >= transmission.frequencyChangeAt) {

            const MapGrid::Transmitter* source = MapGrid::findTransmitter(transmission.frequencyKHz);

            if (source != nullptr && source->alternateFrequencyKHz > 0) {

                transmission.frequencyKHz = source->alternateFrequencyKHz;
            }

            transmission.frequencyChangeAt = -1.0;
        }
    }
}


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

        if (!transmission.active) {
            continue;
        }

        int separationKHz = std::abs(
            frequencyKHz - transmission.frequencyKHz
        );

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



