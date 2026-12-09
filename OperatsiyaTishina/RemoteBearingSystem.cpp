
#include "RemoteBearingSystem.h"

#include "BearingMeasurement.h"
#include "MapGrid.h"

#include <array>
#include <cmath>

namespace {
    struct ReportProfile {
        int frequencyKHz;
        int postNumber;

        float quality;

        bool available;
    };


    constexpr std::array<ReportProfile, 8> profiles{ {
            // Frequency, station, quality, available.

            { 6532,  2, 0.82f, true },
            { 6532,  3, 0.50f, true },

            { 6570,  2, 0.68f, true },
            { 6570,  3, 0.00f, false },

            { 8425,  2, 0.00f, false },
            { 8425,  3, 0.74f, true },

            { 10900, 2, 0.55f, true },
            { 10900, 3, 0.88f, true }
        } };
}

std::optional<BearingCapture>RemoteBearingSystem::requestReport(int postNumber, int frequencyKHz) const {
    if (postNumber == 1) {
        return std::nullopt;
    }

    const MapGrid::Transmitter* transmitter = MapGrid::findTransmitter(frequencyKHz);

    if (transmitter == nullptr) {
        return std::nullopt;
    }

    const MapGrid::ListeningPost* post = nullptr;

    for (const MapGrid::ListeningPost& candidate : MapGrid::listeningPosts) {

        if (candidate.number == postNumber) {
            post = &candidate;
            break;
        }
    }

    if (post == nullptr) {
        return std::nullopt;
    }

    const ReportProfile* profile = nullptr;

    for (const ReportProfile& candidate : profiles) {
        if (candidate.frequencyKHz == frequencyKHz && candidate.postNumber == postNumber) {

            profile = &candidate;
            break;
        }
    }

    if (profile == nullptr || !profile->available) {
        return std::nullopt;
    }

    float trueBearing = MapGrid::bearingDegrees(post->position, transmitter->position);

    float uncertainty = BearingMeasurement::uncertaintyDegrees(profile->quality);

    float phase =
        static_cast<float>(frequencyKHz) * 0.017f +
        static_cast<float>(postNumber) * 1.731f;

    float measurementError = uncertainty * 0.65f * std::sin(phase);

    float measuredBearing = std::fmod(
        trueBearing + measurementError + 360.0f,
        360.0f
    );

    BearingCapture capture;

    capture.transmissionFrequencyKHz = frequencyKHz;
    capture.postNumber = postNumber;

    capture.bearingDegrees = measuredBearing;
    capture.uncertaintyDegrees = uncertainty;

    capture.observerEast = post->position.east;
    capture.observerNorth = post->position.north;

    return capture;
}
