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
