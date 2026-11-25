#pragma once

class Radio {
public:
    Radio() = default;

    // Adjust frequency by a specified number of tuning steps.
    void tune(int steps);

    // Return current frequency in kilohertz.
    int getFrequencyKHz() const;

private:
    int frequencyKHz = 6400;

    static constexpr int minFrequencyKHz = 3000;
    static constexpr int maxFrequencyKHz = 12000;
    static constexpr int tuningStepKHz = 25;
};
