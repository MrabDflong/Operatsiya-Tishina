#pragma once

#include <array>

// A simulated radio transmission.
struct Transmission {
    int frequencyKHz;
    int detectionRangeKHz;
    float power;
};

// Values returned by radio signal simulation.
struct SignalReading {
    float strength = 0.0f;
    float clarity = 0.0f;
    float noiseFloor = 0.12f;

    // Precision of frequency alignment from 0 to 1.
    float fineLock = 0.0f;
};

class SignalEnvironment {
public:
    // Sample the signals received at a given frequency.
    SignalReading sample(int frequencyKHz) const;

private:
    // Temporary test transmissions. These will eventually be defined by game missions.
    const std::array<Transmission, 3> transmissions{ {
        { 6532, 175, 1.00f },
        { 8425, 200, 0.70f },
        { 10900, 150, 1.00f }
    } };
};
