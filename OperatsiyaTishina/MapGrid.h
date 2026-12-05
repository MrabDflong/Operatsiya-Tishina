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
    };

    // Reference positions read from Sector 04 map.
    inline constexpr std::array<ListeningPost, 3> listeningPosts{ {
        { 1, { 11.7f, 45.8f } }, // RP-01
        { 2, { 20.2f, 44.7f } }, // RP-02
        { 3, { 16.7f, 39.6f } }  // RP-03
    } };

    // Simulated transmitter positions.
    inline constexpr std::array<Transmitter, 4> transmitters{ {
        { 6532,  { 15.3f, 44.3f } },
        { 6570,  { 18.6f, 42.4f } },
        { 8425,  { 14.2f, 46.6f } },
        { 10900, { 21.4f, 46.4f } }
    } };

    inline const Transmitter* findTransmitter(int frequencyKHz) {
        for (const Transmitter& transmitter : transmitters) {
            if (transmitter.frequencyKHz == frequencyKHz) {
                return &transmitter;
            }
        }

        return nullptr;
    }

    // Calculate bearing clockwise from North. (North = 0, East = 90, South = 180, West = 270)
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
