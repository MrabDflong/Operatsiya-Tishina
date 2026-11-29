#pragma once

class Radio {
public:
    Radio() = default;

    // Adjust frequency by a specified number of tuning steps.
    void tune(int steps);

    // Adjust frequency in 1 kHz increments.
    void fineTune(int steps);

    // Return current frequency in kilohertz.
    int getFrequencyKHz() const;

    // Return coarse frequency for main knob animation.
    int getCoarseFrequencyKHz() const;

    // Return fine-tuning offset.
    int getFineOffsetKHz() const;

    // Adjust receiver's filter bandwidth.
    void adjustBandwidth(int steps);

    // Current bandwidth in kilohertz.
    int getBandwidthKHz() const;

    // Adjust receiver gain in 10% increments.
    void adjustGain(int steps);
    int getGainPercent() const;

private:
    int coarseFrequencyKHz = 6400;
    int fineOffsetKHz = 0;
    int gainPercent = 100;
    int bandwidthKHz = 160;

    static constexpr int minBandwidthKHz = 20;
    static constexpr int maxBandwidthKHz = 200;
    static constexpr int bandwidthStepKHz = 20;

    static constexpr int minFrequencyKHz = 3000;
    static constexpr int maxFrequencyKHz = 12000;
    static constexpr int tuningStepKHz = 25;

    static constexpr int minGainPercent = 0;
    static constexpr int maxGainPercent = 200;
    static constexpr int gainStepPercent = 10;
};
