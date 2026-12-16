#include "RadioAudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <utility>

namespace {
    constexpr float pi = 3.14159265358979323846f;
    constexpr float sampleRate = 48000.0f;
}

RadioAudio::RadioAudio(const std::vector<MissionDefinition>& missions) {

    // Allocate enough space for 18 seconds of audio.
    capturedSamples.resize(
        static_cast<std::size_t>(captureSampleRate) *
        captureDurationSeconds,
        0.0f
    );


    // Load WAV.
    for (const MissionDefinition& mission : missions) {
        loadVoice(
            mission.target.frequencyKHz,
            mission.voicePath.c_str()
        );
    }

    loadNotification("../Assets/Audio/Incoming_Teleprinter_RTTY.wav", notificationSamples);

    loadNotification("../Assets/Audio/Teleprinter_Unknown.wav", unknownNotificationSamples);


    // Temporary AI background music.
    loadBackgroundMusic("../Assets/Audio/Sector_04_The_Late_Watch_Chamber.wav");

    ma_device_config config = ma_device_config_init(ma_device_type_playback);

    config.playback.format = ma_format_f32;
    config.playback.channels = 2;
    config.sampleRate = static_cast<ma_uint32>(sampleRate);

    config.dataCallback = RadioAudio::dataCallback;
    config.pUserData = this;

    if (ma_device_init(nullptr, &config, &device) != MA_SUCCESS) {
        std::cerr << "Warning: Could not initialise radio audio.\n";
        return;
    }

    if (ma_device_start(&device) != MA_SUCCESS) {
        std::cerr << "Warning: Could not start radio audio.\n";

        ma_device_uninit(&device);
        return;
    }

    deviceReady = true;

    std::cout << "Radio audio initialised.\n";
}

RadioAudio::~RadioAudio() {
    if (deviceReady) {
        ma_device_uninit(&device);
    }
}

void RadioAudio::setPaused(bool paused) {
    if (!deviceReady) {
        return;
    }

    const ma_result result = paused ? ma_device_stop(&device) : ma_device_start(&device);

    if (result != MA_SUCCESS) {
        std::cerr << "Failed to change audio pause state.\n";
    }
}

void RadioAudio::loadVoice(int frequencyKHz, const char* path) {
    VoiceClip clip{ frequencyKHz, {} };

    ma_decoder_config config = ma_decoder_config_init(
        ma_format_f32,
        1,
        static_cast<ma_uint32>(sampleRate)
    );

    ma_decoder decoder{};

    if (ma_decoder_init_file(path, &config, &decoder) != MA_SUCCESS) {
        std::cerr << "Warning: Voice recording not found: " << path << '\n';
        return;
    }

    // Decode recording into memory in small chunks.
    constexpr std::size_t chunkSize = 4096;

    std::array<float, chunkSize> chunk{};

    while (true) {
        ma_uint64 framesRead = 0;

        ma_result result = ma_decoder_read_pcm_frames(
            &decoder,
            chunk.data(),
            static_cast<ma_uint64>(chunk.size()),
            &framesRead
        );

        if (framesRead > 0) {
            clip.samples.insert(
                clip.samples.end(),
                chunk.data(),
                chunk.data() + static_cast<std::size_t>(framesRead)
            );
        }

        if (result != MA_SUCCESS || framesRead < chunk.size()) {
            break;
        }
    }

    ma_decoder_uninit(&decoder);

    if (clip.samples.empty()) {
        std::cerr << "Warning: Voice recording contains no samples.\n";
        return;
    }

    std::cout << "Voice recording loaded for "
        << frequencyKHz << " kHz: "
        << static_cast<float>(clip.samples.size()) / sampleRate
        << " seconds.\n";

    voiceClips.push_back(std::move(clip));
}

void RadioAudio::loadNotification(const char* path, std::vector<float>& samples) {
    ma_decoder_config config = ma_decoder_config_init(
        ma_format_f32,
        1,
        static_cast<ma_uint32>(sampleRate)
    );

    ma_decoder decoder{};

    if (ma_decoder_init_file(path, &config, &decoder) != MA_SUCCESS) {
        std::cerr << "Warning: Teleprinter sound not found: " << path << '\n';

        return;
    }

    constexpr std::size_t chunkSize = 4096;
    std::array<float, chunkSize> chunk{};

    samples.clear();

    while (true) {
        ma_uint64 framesRead = 0;

        ma_result result = ma_decoder_read_pcm_frames(
            &decoder,
            chunk.data(),
            chunk.size(),
            &framesRead
        );

        samples.insert(
            samples.end(),
            chunk.data(),
            chunk.data() + static_cast<std::size_t>(framesRead)
        );

        if (result != MA_SUCCESS || framesRead < chunk.size()) {
            break;
        }
    }

    ma_decoder_uninit(&decoder);

    if (samples.empty()) {
        std::cerr << "Warning: Empty teleprinter sound: " << path << '\n';

        return;
    }

    std::cout << "Teleprinter sound loaded: "
        << path << " | "
        << samples.size() / sampleRate
        << " seconds.\n";
}


void RadioAudio::loadBackgroundMusic(const char* path) {

    ma_decoder_config config = ma_decoder_config_init(
        ma_format_f32,
        2,
        static_cast<ma_uint32>(sampleRate)
    );

    ma_decoder decoder{};

    if (ma_decoder_init_file(path, &config, &decoder) != MA_SUCCESS) {
        std::cerr
            << "Warning: Background music not found: "
            << path << '\n';
        return;
    }

    constexpr ma_uint64 chunkFrames = 2048;


    std::array<float, chunkFrames * 2> chunk{};

    while (true) {
        ma_uint64 framesRead = 0;

        ma_result result = ma_decoder_read_pcm_frames(
            &decoder,
            chunk.data(),
            chunkFrames,
            &framesRead
        );

        if (framesRead > 0) {
            backgroundSamples.insert(
                backgroundSamples.end(),
                chunk.data(),
                chunk.data() +
                static_cast<std::size_t>(framesRead) * 2
            );
        }

        if (result != MA_SUCCESS || framesRead < chunkFrames) {
            break;
        }
    }

    ma_decoder_uninit(&decoder);

    backgroundCursor = 0;

    std::cout
        << "Background music loaded: "
        << backgroundSamples.size() / (sampleRate * 2.0f)
        << " seconds.\n";
}



void RadioAudio::update(const SignalReading& reading, int gainPercent) {
    targetStationKHz.store(reading.transmissionFrequencyKHz);

    targetStrength.store(reading.strength);
    targetClarity.store(reading.clarity);
    targetFineLock.store(reading.fineLock);
    targetContent.store(reading.contentRetention);

    targetGain.store(static_cast<float>(gainPercent) / 100.0f);


    float toneHz = 560.0f;

    switch (reading.transmissionFrequencyKHz) {
    case 6570:
        toneHz = 730.0f;
        break;

    case 8425:
        toneHz = 880.0f;
        break;

    case 10900:
        toneHz = 1040.0f;
        break;

    default:
        toneHz = 560.0f;
        break;
    }

    targetToneHz.store(toneHz);
}



void RadioAudio::setActiveMissionVoiceFrequency(int frequencyKHz) {
    activeMissionVoiceFrequencyKHz.store(frequencyKHz);
}

bool RadioAudio::missionAudioReady() const {
    return activeMissionVoiceFrequencyKHz.load() == appliedMissionVoiceFrequencyKHz.load();
}




void RadioAudio::toggleMute() {
    muted.store(!muted.load());
}

bool RadioAudio::isMuted() const {
    return muted.load();
}

void RadioAudio::playIncomingMessage(TeleprinterSound sound) {
    if (!deviceReady || sound == TeleprinterSound::None) {
        return;
    }

    // Fall back to the routine sound if the unknown sound is missing.
    if (sound == TeleprinterSound::Unregistered &&
        unknownNotificationSamples.empty()) {

        sound = TeleprinterSound::Routine;
    }

    if (sound == TeleprinterSound::Routine &&
        notificationSamples.empty()) {

        return;
    }

    notificationRequested.store(sound);
}

double RadioAudio::teleprinterDuration(TeleprinterSound sound) const {
    if (sound == TeleprinterSound::None) {
        return 0.0;
    }

    if (sound == TeleprinterSound::Unregistered && !unknownNotificationSamples.empty()) {

        return static_cast<double>(unknownNotificationSamples.size()) / sampleRate;
    }

    if (!notificationSamples.empty()) {
        return static_cast<double>(notificationSamples.size()) / sampleRate;
    }

    return 4.0;
}


bool RadioAudio::beginCapture() {
    if (!deviceReady ||
        !missionAudioReady() ||
        activeMissionVoiceFrequencyKHz.load() == 0 ||
        capturing.load() ||
        captureRequested.load()) {
        return false;
    }

    captureComplete.store(false);
    capturedFrames.store(0);
    playedFrames.store(0);

    captureRequested.store(true);
    return true;
}

bool RadioAudio::captureFinished() const {
    return missionAudioReady() && captureComplete.load();
}

float RadioAudio::captureProgress() const {
    if (!missionAudioReady() || capturedSamples.empty()) {
        return 0.0f;
    }

    return std::clamp(
        static_cast<float>(capturedFrames.load()) /
        static_cast<float>(capturedSamples.size()),
        0.0f,
        1.0f
    );
}

void RadioAudio::toggleCapturePlayback() {

    if (!missionAudioReady() ||
        capturing.load() ||
        captureRequested.load()) {
        return;
    }

    if (playingCapture.load()) {
        stopPlaybackRequested.store(true);
    }
    else if (captureComplete.load()) {
        playbackRequested.store(true);
    }
}

bool RadioAudio::isPlayingCapture() const {
    return missionAudioReady() && playingCapture.load();
}

float RadioAudio::playbackProgress() const {
    if (!missionAudioReady() || capturedSamples.empty()) {
        return 0.0f;
    }

    return std::clamp(
        static_cast<float>(playedFrames.load()) /
        static_cast<float>(capturedSamples.size()),
        0.0f,
        1.0f
    );
}

bool RadioAudio::getCapturedWaveform(std::array<float, 64>& waveform) const {
    // Only read buffer after audio thread has finished writing recording.
    if (!captureFinished()) {
        return false;
    }

    const std::size_t sampleCount = capturedSamples.size();

    for (std::size_t i = 0; i < waveform.size(); ++i) {
        std::size_t begin =
            i * sampleCount / waveform.size();

        std::size_t end =
            (i + 1) * sampleCount / waveform.size();

        float peak = 0.0f;

        // Sample the captured audio at intervals.
        for (std::size_t j = begin; j < end; j += 8) {
            peak = (std::max)(peak, std::abs(capturedSamples[j]));
        }

        // Scale the waveform to fit the CRT.
        waveform[i] = std::clamp(
            peak * 3.0f,
            0.02f,
            1.0f
        );
    }

    return true;
}


void RadioAudio::dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
    (void)input;

    RadioAudio* audio = static_cast<RadioAudio*>(device->pUserData);

    audio->generateSamples(static_cast<float*>(output), frameCount);
}


void RadioAudio::generateSamples(float* output, ma_uint32 frameCount) {

    const int authorisedVoiceKHz = activeMissionVoiceFrequencyKHz.load();

    if (authorisedVoiceKHz != appliedMissionVoiceFrequencyKHz.load()) {
        activeVoiceSamples = nullptr;


        for (const VoiceClip& clip : voiceClips) {
            if (clip.frequencyKHz == authorisedVoiceKHz) {
                activeVoiceSamples = &clip.samples;
                break;
            }
        }


        voiceCursor = 0;
        voiceFilterState = 0.0f;
        smoothedVoiceLevel = 0.0f;


        captureRequested.store(false);
        playbackRequested.store(false);
        stopPlaybackRequested.store(false);


        capturing.store(false);
        playingCapture.store(false);
        captureComplete.store(false);

        captureCursor = 0;
        playbackCursor = 0;

        capturedFrames.store(0);
        playedFrames.store(0);

        appliedMissionVoiceFrequencyKHz.store(authorisedVoiceKHz);
    }


    const TeleprinterSound requestedSound = notificationRequested.exchange(TeleprinterSound::None);

    switch (requestedSound) {
    case TeleprinterSound::Routine:
        activeNotificationSamples = &notificationSamples;
        notificationCursor = 0;
        break;

    case TeleprinterSound::Unregistered:
        activeNotificationSamples = &unknownNotificationSamples;
        notificationCursor = 0;
        break;

    case TeleprinterSound::None:
        break;
    }


    // Process recording commands on audio thread.
    if (captureRequested.exchange(false)) {
        captureCursor = 0;
        playbackCursor = 0;

        capturedFrames.store(0);
        playedFrames.store(0);

        playingCapture.store(false);
        capturing.store(true);
    }

    if (stopPlaybackRequested.exchange(false)) {
        playingCapture.store(false);
    }

    if (playbackRequested.exchange(false) &&
        captureComplete.load() &&
        !capturing.load()) {

        playbackCursor = 0;
        playedFrames.store(0);

        playingCapture.store(true);
    }


    bool recordingNow = capturing.load();
    bool playingNow = playingCapture.load();


    int stationKHz = targetStationKHz.load();


    float strength = std::clamp(targetStrength.load(), 0.0f, 1.0f);

    float clarity = std::clamp(targetClarity.load(), 0.0f, 1.0f);

    float fineLock = std::clamp(targetFineLock.load(), 0.0f, 1.0f);

    float content = std::clamp(targetContent.load(), 0.0f, 1.0f);

    float gain = std::clamp(targetGain.load(), 0.0f, 2.0f);

    float targetMuteLevel = muted.load() ? 0.0f : 1.0f;

    float toneHz = targetToneHz.load();

    bool isVoiceStation =
        authorisedVoiceKHz != 0 &&
        stationKHz == authorisedVoiceKHz &&
        activeVoiceSamples != nullptr &&
        !activeVoiceSamples->empty();

    bool isToneStation = stationKHz != 0 && !isVoiceStation;

    float receptionLevel = strength * (0.15f + 0.85f * fineLock) * gain;


    // Convert signal clarity into an interference amount.
    // Above 90% clarity, interference is minimal.
    // Below approximately 62%, interference is severe.
    float interferenceAmount = std::clamp(
        (0.90f - clarity) / 0.28f,
        0.0f,
        1.0f
    );

    // Competing signals partly obscure the desired voice.
    float desiredVoiceLevel = isVoiceStation ? receptionLevel * (0.72f - 0.35f * interferenceAmount) : 0.0f;

    float desiredToneLevel = isToneStation ? receptionLevel * 0.18f : 0.0f;

    // Base radio static when no station is selected.
    float desiredNoise = 0.075f * gain;

    // When receiving a station, interference adds a much stronger layer of static that masks the speech.
    if (stationKHz != 0 && strength > 0.03f) {
        desiredNoise =
            (0.025f + interferenceAmount * 0.30f) *
            gain;
    }


    // At insufficient bandwidth, remove important high-frequency components of spoken message.
    float desiredCutoffHz = 3400.0f;

    if (content < 0.999f) {
        desiredCutoffHz = 350.0f + content * 600.0f;
    }

    for (ma_uint32 i = 0; i < frameCount; ++i) {
        smoothedVoiceLevel += (desiredVoiceLevel - smoothedVoiceLevel) * 0.001f;

        smoothedToneLevel += (desiredToneLevel - smoothedToneLevel) * 0.001f;

        smoothedNoise += (desiredNoise - smoothedNoise) * 0.001f;

        smoothedCutoffHz += (desiredCutoffHz - smoothedCutoffHz) * 0.0007f;

        randomState = randomState * 1664525u + 1013904223u;

        float noise = static_cast<float>(randomState >> 8) / 8388608.0f - 1.0f;

        float time = static_cast<float>(sampleCounter) / sampleRate;

        // -------------------------------------------------
        // Active mission voice transmission
        // -------------------------------------------------

        float voiceSample = 0.0f;

        if (activeVoiceSamples != nullptr && !activeVoiceSamples->empty()) {
            voiceSample = (*activeVoiceSamples)[voiceCursor];

            ++voiceCursor;

            if (voiceCursor >= activeVoiceSamples->size()) {
                voiceCursor = 0;
            }
        }

        float filterCoefficient = (2.0f * pi * smoothedCutoffHz) / (sampleRate + 2.0f * pi * smoothedCutoffHz);

        voiceFilterState += filterCoefficient * (voiceSample - voiceFilterState);

        float filteredVoice = voiceFilterState * smoothedVoiceLevel;

        // -------------------------------------------------
        // Other stations' temporary electronic test tones
        // -------------------------------------------------

        float pulseTime = std::fmod(time, 1.5f);

        float gate = (
            pulseTime < 0.30f ||
            (pulseTime >= 0.48f && pulseTime < 0.78f)
            ) ? 1.0f : 0.0f;

        smoothedGate += (gate - smoothedGate) * 0.002f;

        float wobble =
            (1.0f - fineLock) *
            24.0f *
            std::sin(2.0f * pi * 5.0f * time);

        phase += 2.0f * pi * (toneHz + wobble) / sampleRate;

        if (phase >= 2.0f * pi) {
            phase -= 2.0f * pi;
            phase -= 2.0f * pi;
        }

        float tone = std::sin(phase) + 0.25f * content * std::sin(phase * 3.0f);

        float toneOutput = tone * smoothedGate * smoothedToneLevel;

        // -------------------------------------------------
        // Final audio mix
        // -------------------------------------------------

        // Fade between muted and unmuted to avoid audio clicks.
        smoothedMuteLevel += (targetMuteLevel - smoothedMuteLevel) * 0.004f;

        float sample = filteredVoice + toneOutput + noise * smoothedNoise;

        sample = std::clamp(sample, -0.75f, 0.75f);


        // Record the received audio
        if (recordingNow &&
            captureCursor < capturedSamples.size()) {

            capturedSamples[captureCursor] = sample;
            ++captureCursor;

            // Stop once the recording buffer is full.
            if (captureCursor >= capturedSamples.size()) {
                recordingNow = false;

                capturedFrames.store(captureCursor);
                capturing.store(false);
                captureComplete.store(true);
            }
        }

        
        // Play a previously captured recording
        if (playingNow &&
            playbackCursor < capturedSamples.size()) {

            // Playback replaces live radio audio.
            sample = capturedSamples[playbackCursor];
            ++playbackCursor;

            if (playbackCursor >= capturedSamples.size()) {
                playingNow = false;

                playedFrames.store(playbackCursor);
                playingCapture.store(false);
            }
        }


        // --------------------------------------------------
        // Mix radio, background music and incoming alerts
        // --------------------------------------------------

        float leftSample = sample;
        float rightSample = sample;

        if (backgroundSamples.size() >= 2) {

            if (backgroundCursor + 1 >= backgroundSamples.size()) {
                backgroundCursor = 0;
            }

            constexpr float musicVolume = 0.13f;

            leftSample += backgroundSamples[backgroundCursor] * musicVolume;

            rightSample += backgroundSamples[backgroundCursor + 1] * musicVolume;

            backgroundCursor += 2;
        }

        if (activeNotificationSamples != nullptr && notificationCursor < activeNotificationSamples->size()) {

            constexpr float teleprinterVolume = 0.90f;

            float notification = (*activeNotificationSamples)[notificationCursor++] * teleprinterVolume;

            leftSample += notification;
            rightSample += notification;


            if (notificationCursor >= activeNotificationSamples->size()) {
                activeNotificationSamples = nullptr;
            }
        }

        leftSample = std::clamp(
            leftSample * smoothedMuteLevel,
            -0.85f,
            0.85f
        );

        rightSample = std::clamp(
            rightSample * smoothedMuteLevel,
            -0.85f,
            0.85f
        );

        output[i * 2] = leftSample;
        output[i * 2 + 1] = rightSample;

        ++sampleCounter;

    }

    // Publish progress once per audio callback.
    if (recordingNow) {
        capturedFrames.store(captureCursor);
    }


    if (playingNow) {
        playedFrames.store(playbackCursor);
    }


}
