#include "Radio.h"

#include <algorithm>

void Radio::tune(int steps) {
    coarseFrequencyKHz = std::clamp(
        coarseFrequencyKHz + steps * tuningStepKHz,
        minFrequencyKHz,
        maxFrequencyKHz
    );

    // Keep fine offset inside receiver's limits.
    fineOffsetKHz = std::clamp(
        fineOffsetKHz,
        minFrequencyKHz - coarseFrequencyKHz,
        maxFrequencyKHz - coarseFrequencyKHz
    );
}

void Radio::fineTune(int steps) {
    // Limit fine tuning to +/-12 kHz.
    fineOffsetKHz = std::clamp(
        fineOffsetKHz + steps,
        -12,
        12
    );

    // Do not exceed receiver's overall frequency range.
    fineOffsetKHz = std::clamp(
        fineOffsetKHz,
        minFrequencyKHz - coarseFrequencyKHz,
        maxFrequencyKHz - coarseFrequencyKHz
    );
}

int Radio::getFrequencyKHz() const {
    return coarseFrequencyKHz + fineOffsetKHz;
}

int Radio::getCoarseFrequencyKHz() const {
    return coarseFrequencyKHz;
}

int Radio::getFineOffsetKHz() const {
    return fineOffsetKHz;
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

void Radio::adjustBandwidth(int steps) {
    bandwidthKHz = std::clamp(
        bandwidthKHz + steps * bandwidthStepKHz,
        minBandwidthKHz,
        maxBandwidthKHz
    );
}

int Radio::getBandwidthKHz() const {
    return bandwidthKHz;
}
