#pragma once

#include "Signal.h"
#include "MissionDefinition.h"

#include <miniaudio.h>

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>


enum class TeleprinterSound {
    None,
    Routine,
    Unregistered
};



class RadioAudio {
public:
    explicit RadioAudio(const std::vector<MissionDefinition>& missions);
    ~RadioAudio();

    RadioAudio(const RadioAudio&) = delete;
    RadioAudio& operator=(const RadioAudio&) = delete;

    void update(const SignalReading& reading, int gainPercent);

    void setActiveMissionVoiceFrequency(int frequencyKHz);

    void toggleMute();
    bool isMuted() const;

    void setPaused(bool paused);

    void playIncomingMessage(TeleprinterSound sound = TeleprinterSound::Routine);

    double teleprinterDuration(TeleprinterSound sound) const;

    // Length of one recording in seconds.
    static constexpr int captureDurationSeconds = 18;
    static constexpr int captureSampleRate = 48000;

    // Recording and playback controls.
    bool beginCapture();
    bool captureFinished() const;
    float captureProgress() const;

    void toggleCapturePlayback();
    bool isPlayingCapture() const;
    float playbackProgress() const;

    // Extract waveform data for playback CRT.
    bool getCapturedWaveform(std::array<float, 64>& waveform) const;

private:
    static void dataCallback(
        ma_device* device,
        void* output,
        const void* input,
        ma_uint32 frameCount
    );

    void generateSamples(float* output, ma_uint32 frameCount);

    void loadVoice(int frequencyKHz, const char* path);

    bool missionAudioReady() const;

    void loadNotification(const char* path, std::vector<float>& samples);

    void loadBackgroundMusic(const char* path);

    ma_device device{};
    bool deviceReady = false;

    struct VoiceClip {
        int frequencyKHz;
        std::vector<float> samples;
    };

    std::vector<VoiceClip> voiceClips;

    const std::vector<float>* activeVoiceSamples = nullptr;

    std::size_t voiceCursor = 0;

    std::vector<float> notificationSamples;
    std::vector<float> unknownNotificationSamples;

    const std::vector<float>* activeNotificationSamples = nullptr;

    std::size_t notificationCursor = 0;

    std::atomic<TeleprinterSound> notificationRequested{
        TeleprinterSound::None
    };


    std::vector<float> backgroundSamples;
    std::size_t backgroundCursor = 0;

    // Capture
    std::vector<float> capturedSamples;

    std::size_t captureCursor = 0;
    std::size_t playbackCursor = 0;

    std::atomic<bool> captureRequested{ false };
    std::atomic<bool> playbackRequested{ false };
    std::atomic<bool> stopPlaybackRequested{ false };

    // States published by audio thread.
    std::atomic<bool> capturing{ false };
    std::atomic<bool> captureComplete{ false };
    std::atomic<bool> playingCapture{ false };

    std::atomic<std::size_t> capturedFrames{ 0 };
    std::atomic<std::size_t> playedFrames{ 0 };

    // Values shared between game and audio threads.
    std::atomic<int> targetStationKHz{ 0 };

    std::atomic<int> activeMissionVoiceFrequencyKHz{ 0 };

    
    std::atomic<int> appliedMissionVoiceFrequencyKHz{ 0 };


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
