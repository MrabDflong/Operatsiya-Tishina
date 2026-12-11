#pragma once

#include "RadioAudio.h"
#include "Signal.h"

enum class InterceptionState {
    Idle = 0,
    Recording = 1,
    Recovered = 2,
    Failed = 3
};

class InterceptionSystem {
public:
    void setTargetFrequencyKHz(int frequencyKHz);

    bool begin(RadioAudio& audio);

    void update(
        float deltaTime,
        const SignalReading& reading,
        const RadioAudio& audio
    );

    InterceptionState getState() const;

    float getProgress(const RadioAudio& audio) const;

    bool isRecovered() const;

private:
    InterceptionState state = InterceptionState::Idle;

    float goodReceptionSeconds = 0.0f;

    int targetFrequencyKHz = 0;

    // At least 75% of the recording must have 85% quality.
    static constexpr float requiredQuality = 0.85f;
    static constexpr float requiredGoodFraction = 0.75f;
};
