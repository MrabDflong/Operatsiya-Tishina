#include "InterceptionSystem.h"

#include <algorithm>
#include <iostream>


void InterceptionSystem::setTargetFrequencyKHz(int frequencyKHz) {
    targetFrequencyKHz = frequencyKHz;

    state = InterceptionState::Idle;

    goodReceptionSeconds = 0.0f;
}

bool InterceptionSystem::begin(RadioAudio& audio) {

    if (targetFrequencyKHz == 0 || !audio.beginCapture()) {
        return false;
    }

    goodReceptionSeconds = 0.0f;
    state = InterceptionState::Recording;

    std::cout << "Recording started.\n";

    return true;
}

void InterceptionSystem::update(
    float deltaTime,
    const SignalReading& reading,
    const RadioAudio& audio
) {
    if (state != InterceptionState::Recording) {
        return;
    }

    bool receptionGood =
        reading.transmissionFrequencyKHz == targetFrequencyKHz &&
        reading.usableQuality >= requiredQuality;

    if (receptionGood) {
        goodReceptionSeconds += std::clamp(
            deltaTime,
            0.0f,
            0.1f
        );
    }

    if (!audio.captureFinished()) {
        return;
    }

    constexpr float requiredGoodSeconds = RadioAudio::captureDurationSeconds * requiredGoodFraction;

    if (goodReceptionSeconds >= requiredGoodSeconds) {
        state = InterceptionState::Recovered;

        std::cout << "Interception recovered successfully.\n";
    }
    else {
        state = InterceptionState::Failed;

        std::cout
            << "Recording complete, but reception was insufficient.\n"
            << "Good reception: "
            << goodReceptionSeconds
            << " seconds.\n";
    }
}

InterceptionState InterceptionSystem::getState() const {
    return state;
}

float InterceptionSystem::getProgress(const RadioAudio& audio) const {
    return audio.captureProgress();
}

bool InterceptionSystem::isRecovered() const {
    return state == InterceptionState::Recovered;
}
