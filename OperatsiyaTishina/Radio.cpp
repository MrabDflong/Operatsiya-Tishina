#include "Radio.h"

#include <algorithm>

void Radio::tune(int steps) {
    frequencyKHz += steps * tuningStepKHz;

    frequencyKHz = std::clamp(
        frequencyKHz,
        minFrequencyKHz,
        maxFrequencyKHz
    );
}

int Radio::getFrequencyKHz() const {
    return frequencyKHz;
}

void Radio::adjustGain(int steps) {
    gainPercent += steps * gainStepPercent;

    gainPercent = std::clamp(
        gainPercent,
        minGainPercent,
        maxGainPercent
    );
}

int Radio::getGainPercent() const {
    return gainPercent;
}
