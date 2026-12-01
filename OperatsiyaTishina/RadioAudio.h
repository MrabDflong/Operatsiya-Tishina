#pragma once

#include "Signal.h"

#include <miniaudio.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

class RadioAudio {
public:
    RadioAudio();
    ~RadioAudio();

    RadioAudio(const RadioAudio&) = delete;
    RadioAudio& operator=(const RadioAudio&) = delete;

    void update(const SignalReading& reading, int gainPercent);

    void toggleMute();
    bool isMuted() const;

private:
    static void dataCallback(
        ma_device* device,
        void* output,
        const void* input,
        ma_uint32 frameCount
    );

    void generateSamples(float* output, ma_uint32 frameCount);

    void loadVoice(const char* path);

    ma_device device{};
    bool deviceReady = false;

    std::vector<float> voiceSamples;
    std::size_t voiceCursor = 0;

    // Values shared between game and audio threads.
    std::atomic<int> targetStationKHz{ 0 };

    std::atomic<float> targetStrength{ 0.0f };
    std::atomic<float> targetClarity{ 0.0f };
    std::atomic<float> targetFineLock{ 0.0f };
    std::atomic<float> targetContent{ 0.0f };
    std::atomic<float> targetGain{ 1.0f };
    std::atomic<float> targetToneHz{ 560.0f };

    //Mute
    std::atomic<bool> muted{ false };

    // State used only by audio callback.
    float phase = 0.0f;

    float smoothedVoiceLevel = 0.0f;
    float smoothedToneLevel = 0.0f;
    float smoothedNoise = 0.0f;
    float smoothedGate = 0.0f;
    float smoothedMuteLevel = 1.0f;

    // Simple speech low-pass filter.
    float voiceFilterState = 0.0f;
    float smoothedCutoffHz = 3400.0f;

    std::uint32_t randomState = 123456789u;
    std::uint64_t sampleCounter = 0;
};
