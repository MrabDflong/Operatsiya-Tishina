#pragma once

#include <array>

// A simulated radio transmission.
struct Transmission {
    int frequencyKHz;
    int detectionRangeKHz;
    float power;

    // Minimum bandwidth needed to retain all useful information.
    int requiredBandwidthKHz;

    // Whether the transmitter is still broadcasting.
    bool active = true;

    // Negative until permanent shutdown is scheduled.
    double shutdownAt = -1.0;

    // Negative until a frequency change is scheduled.
    double frequencyChangeAt = -1.0;
};

// Values returned by radio signal simulation.
struct SignalReading {
    float strength = 0.0f;
    float clarity = 0.0f;
    float noiseFloor = 0.12f;

    // Precision of frequency alignment from 0 to 1.
    float fineLock = 0.0f;

    float contentRetention = 0.0f;
    float usableQuality = 0.0f;

    // Centre frequency of the selected transmission. Zero means no transmission has been selected.
    int transmissionFrequencyKHz = 0;
};

class SignalEnvironment {
public:
    // Sample the signals received at a given frequency.
    SignalReading sample(int frequencyKHz, int bandwidthKHz) const;

    void retireTransmitter(int frequencyKHz, double now);


    bool scheduleFrequencyChange(
        int frequencyKHz,
        double now,
        double delaySeconds
    );

    int getActiveFrequencyKHz(int frequencyKHz) const;


    void update(double now);


private:
    // Temporary test transmissions. These will eventually be defined by game missions.
    std::array<Transmission, 5> transmissions{ {
            // Frequency, detection range, power, required bandwidth.

            // First playable test: interference nearby.
            { 6532, 175, 1.00f, 40 },

            // Competing narrowband transmission.
            { 6570, 160, 0.65f, 20 },

            // Wider encoded transmission.
            { 8425, 200, 0.70f, 80 },

            // Wideband transmission.
            { 10900, 150, 1.00f, 100 },

            // HE-LP transmission.
            { 9327, 175, 1.00f, 60 }
    } };
};
