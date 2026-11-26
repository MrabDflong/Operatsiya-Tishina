#pragma once

class Radio {
public:
    Radio() = default;

    // Adjust frequency by a specified number of tuning steps.
    void tune(int steps);

    // Return current frequency in kilohertz.
    int getFrequencyKHz() const;

    // Adjust receiver gain in 10% increments.
    void adjustGain(int steps);
    int getGainPercent() const;

private:
    int frequencyKHz = 6400;
    int gainPercent = 100;

    static constexpr int minFrequencyKHz = 3000;
    static constexpr int maxFrequencyKHz = 12000;
    static constexpr int tuningStepKHz = 25;

    static constexpr int minGainPercent = 0;
    static constexpr int maxGainPercent = 200;
    static constexpr int gainStepPercent = 10;
};
