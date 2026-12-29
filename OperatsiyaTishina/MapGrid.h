#pragma once

#include <array>
#include <cmath>

namespace MapGrid {

    // One map unit represents one printed kilometre grid square.
    struct Position {
        float east = 0.0f;
        float north = 0.0f;
    };

    struct ListeningPost {
        int number;
        Position position;
    };

    struct Transmitter {
        int frequencyKHz;
        Position position;

        int sourceId = 0;

        int alternateFrequencyKHz = 0;
    };


    // Reference positions read from Sector 04 map.
    inline constexpr std::array<ListeningPost, 3> listeningPosts{ {
        { 1, { 11.7f, 45.8f } }, // RP-01
        { 2, { 20.2f, 44.7f } }, // RP-02
        { 3, { 16.7f, 39.6f } }  // RP-03
    } };

    // Simulated transmitter positions.
    inline constexpr std::array<Transmitter, 5> transmitters{ {
        // Primary frequency, position, source ID, alternate frequency.
        { 6532,  { 15.3f, 44.3f }, 1, 0 },
        { 6570,  { 18.6f, 42.4f }, 2, 0 },
        { 8425,  { 14.2f, 46.6f }, 3, 0 },
        { 10900, { 21.4f, 46.4f }, 4, 0 },
        { 9327,  { 18.5f, 43.5f }, 5, 9742 }
    } };

    inline const Transmitter* findTransmitter(int frequencyKHz) {
        if (frequencyKHz <= 0) {
            return nullptr;
        }

        for (const Transmitter& transmitter : transmitters) {
            if (transmitter.frequencyKHz == frequencyKHz || transmitter.alternateFrequencyKHz == frequencyKHz) {

                return &transmitter;
            }
        }

        return nullptr;
    }

    inline bool sameTransmitter(int firstFrequencyKHz, int secondFrequencyKHz) {
        const Transmitter* first = findTransmitter(firstFrequencyKHz);

        const Transmitter* second = findTransmitter(secondFrequencyKHz);

        return first != nullptr && second != nullptr && first->sourceId == second->sourceId;
    }

    inline float bearingDegrees(const Position& observer, const Position& target) {
        constexpr float pi = 3.14159265358979323846f;

        float deltaEast = target.east - observer.east;
        float deltaNorth = target.north - observer.north;

        float degrees = std::atan2(deltaEast, deltaNorth) * 180.0f / pi;

        if (degrees < 0.0f) {
            degrees += 360.0f;
        }

        return degrees;
    }
}
