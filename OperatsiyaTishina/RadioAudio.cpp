#include "RadioAudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <utility>
#include <chrono>
#include <string>

#include <string_view>

namespace {
    constexpr float pi = 3.14159265358979323846f;
    constexpr float sampleRate = 48000.0f;

    // Experimental audio threading switch. So far, single-threaded (true) seems much better for latency.
    constexpr bool singleThreadedAudio = true;

    std::vector<float> decodeMonoAudio(irrklang::ISoundEngine* engine, const char* path) {
        if (!engine) {
            return {};
        }

        auto* source = engine->addSoundSourceFromFile(
            path,
            irrklang::ESM_NO_STREAMING,
            false
        );

        if (!source) {
            return {};
        }

        source->setForcedStreamingThreshold(-1);

        const void* data = source->getSampleData();
        const auto format = source->getAudioFormat();

        if (!data || format.FrameCount <= 0 || format.ChannelCount <= 0 || format.SampleRate <= 0 || (format.SampleFormat != irrklang::ESF_S16 && format.SampleFormat != irrklang::ESF_U8)) {

            engine->removeSoundSource(source);
            return {};
        }

        const std::size_t frameCount = static_cast<std::size_t>(format.FrameCount);

        const int channels = format.ChannelCount;
        const int originalSampleRate = format.SampleRate;

        std::vector<float> monoSamples(frameCount);

        // Convert PCM samples to floating point and mix to mono.
        for (std::size_t i = 0; i < frameCount; ++i) {

            float sample = 0.0f;

            for (int channel = 0; channel < channels; ++channel) {

                const std::size_t index = i * channels + channel;

                if (format.SampleFormat == irrklang::ESF_S16) {
                    const auto* pcm = static_cast<const irrklang::ik_s16*>(data);

                    sample += pcm[index] / 32768.0f;
                }
                else {
                    const auto* pcm = static_cast<const irrklang::ik_u8*>(data);

                    sample += (static_cast<float>(pcm[index]) - 128.0f) / 128.0f;
                }
            }

            monoSamples[i] = sample / channels;
        }

        engine->removeSoundSource(source);

        if (originalSampleRate == static_cast<int>(sampleRate)) {
            return monoSamples;
        }

        const double ratio = static_cast<double>(originalSampleRate) / sampleRate;

        const std::size_t outputFrames = static_cast<std::size_t>(std::llround(frameCount / ratio));

        std::vector<float> resampled(outputFrames);

        for (std::size_t i = 0; i < outputFrames; ++i) {

            const double position = i * ratio;

            const std::size_t first = (std::min)(static_cast<std::size_t>(position), frameCount - 1);

            const std::size_t second = (std::min)(first + 1, frameCount - 1);

            const float fraction = static_cast<float>(position - static_cast<std::size_t>(position));

            resampled[i] = monoSamples[first] + (monoSamples[second] - monoSamples[first]) * fraction;
        }

        return resampled;
    }

    constexpr std::array<float, 6> voiceCutoffs{
        350.0f,
        500.0f,
        650.0f,
        800.0f,
        950.0f,
        3400.0f
    };

    constexpr std::array<float, 4> toneFrequencies{
        560.0f,
        730.0f,
        880.0f,
        1040.0f
    };

    irrklang::ISoundSource* createBufferedSource(irrklang::ISoundEngine* engine, const std::vector<float>& samples, const char* name) {
        if (!engine || samples.empty()) {
            return nullptr;
        }

        std::vector<irrklang::ik_s16> pcm(samples.size());

        for (std::size_t i = 0; i < samples.size(); ++i) {
            pcm[i] = static_cast<irrklang::ik_s16>(
                std::lround(std::clamp(samples[i], -1.0f, 1.0f) * 32767.0f)
            );
        }

        irrklang::SAudioStreamFormat format{};

        format.ChannelCount = 1;
        format.FrameCount = static_cast<irrklang::ik_s32>(pcm.size());

        format.SampleRate = 48000;
        format.SampleFormat = irrklang::ESF_S16;

        auto* source = engine->addSoundSourceFromPCMData(
            pcm.data(),
            static_cast<irrklang::ik_s32>(pcm.size() * sizeof(irrklang::ik_s16)),
            name,
            format,
            true
        );

        if (source) {
            source->setStreamMode(irrklang::ESM_NO_STREAMING);

            source->setForcedStreamingThreshold(-1);
        }

        return source;
    }

    irrklang::ISound* startSilentLoop(irrklang::ISoundEngine* engine, irrklang::ISoundSource* source,bool paused) {
        if (!source) {
            return nullptr;
        }

        auto* sound = engine->play2D(
            source,
            true,
            true,
            true
        );

        if (sound) {
            sound->setVolume(0.0f);
            sound->setIsPaused(paused);
        }

        return sound;
    }

    void stopSound(irrklang::ISound*& sound) {
        if (sound) {
            sound->stop();
            sound->drop();

            sound = nullptr;
        }
    }

    void setLayerVolume(irrklang::ISound* sound, float volume, float& previous) {
        volume = std::clamp(volume, 0.0f, 1.0f);

        if (sound && volume != previous) {
            sound->setVolume(volume);

            previous = volume;
        }
    }

    std::vector<float> makeRadioNoise() {
        std::vector<float> samples(static_cast<std::size_t>(sampleRate) * 4);

        std::uint32_t state = 123456789u;

        for (float& sample : samples) {
            state = state * 1664525u + 1013904223u;

            sample = static_cast<float>(state >> 8) / 8388608.0f - 1.0f;
        }

        return samples;
    }

    std::vector<float> makeRadioTone(float frequency) {
        std::vector<float> samples(static_cast<std::size_t>(sampleRate * 1.5f));

        float gate = 0.0f;

        for (std::size_t i = 0; i < samples.size(); ++i) {
            const float time = static_cast<float>(i) / sampleRate;

            const float desiredGate = (time < 0.30f || (time >= 0.48f && time < 0.78f)) ? 1.0f : 0.0f;

            gate += (desiredGate - gate) * 0.002f;

            const float phase = 2.0f * pi * frequency * time;

            samples[i] = (
                std::sin(phase) + 0.25f * 
                std::sin(phase * 3.0f)) * gate / 1.25f;
        }

        return samples;
    }

    std::vector<float> filterVoice(const std::vector<float>& input, float cutoff) {
        std::vector<float> result(input.size());

        const float coefficient = (2.0f * pi * cutoff) / (sampleRate + 2.0f * pi * cutoff);

        float state = 0.0f;

        // Warm up filter before processing loop.
        const std::size_t warmup = (std::min)(input.size(), std::size_t{ 4096 });

        for (std::size_t i = input.size() - warmup; i < input.size(); ++i) {
            state += coefficient * (input[i] - state);
        }

        for (std::size_t i = 0; i < input.size(); ++i) {
            state += coefficient * (input[i] - state);

            result[i] = state;
        }

        return result;
    }
}


// Provide existing radio mixer to irrKlang.
class RadioAudio::LiveAudioStream : public irrklang::IAudioStream {
public:
    explicit LiveAudioStream(RadioAudio& audio) : audio(audio) {}

    irrklang::SAudioStreamFormat getFormat() override {
        irrklang::SAudioStreamFormat format{};

        format.ChannelCount = 2;
        format.FrameCount = -1;
        format.SampleRate = RadioAudio::captureSampleRate;
        format.SampleFormat = irrklang::ESF_S16;

        return format;
    }

    bool setPosition(irrklang::ik_s32 position) override {
        return position == 0;
    }

    bool getIsSeekingSupported() override {
        return false;
    }

    irrklang::ik_s32 readFrames(void* target, irrklang::ik_s32 frameCount) override {

        if (!target || frameCount <= 0) {
            return 0;
        }

        auto* output = static_cast<irrklang::ik_s16*>(target);

        constexpr std::uint32_t chunkSize = 2048;

        std::array<float, chunkSize * 2> buffer{};

        std::uint32_t remaining = static_cast<std::uint32_t>(frameCount);

        std::uint32_t written = 0;

        while (remaining > 0) {
            const std::uint32_t frames = (std::min)(remaining, chunkSize);

            // Use existing procedural audio generator.
            audio.generateSamples(buffer.data(), frames);

            // Convert floating-point samples to signed 16-bit PCM.
            for (std::uint32_t i = 0; i < frames * 2; ++i) {
                const float sample = std::clamp(
                    buffer[i],
                    -1.0f,
                    1.0f
                );

                output[written * 2 + i] = static_cast<irrklang::ik_s16>(std::lround(sample * 32767.0f));
            }

            written += frames;
            remaining -= frames;
        }

        return frameCount;
    }

private:
    RadioAudio& audio;
};


// Allow irrKlang to recognise virtual radio stream.
class RadioAudio::LiveAudioStreamLoader : public irrklang::IAudioStreamLoader {
public:
    explicit LiveAudioStreamLoader(RadioAudio& audio) : audio(audio) {}

    bool isALoadableFileExtension(const irrklang::ik_c8* fileName) override {

        return fileName && std::string_view(fileName) == "radio-mix.live";
    }

    irrklang::IAudioStream* createAudioStream(irrklang::IFileReader* file) override {

        return new LiveAudioStream(audio);
    }

private:
    RadioAudio& audio;
};


RadioAudio::RadioAudio(const std::vector<MissionDefinition>& missions) {

    // Allocate enough space for 18 seconds of audio.
    capturedSamples.resize(
        static_cast<std::size_t>(captureSampleRate) *
        captureDurationSeconds,
        0.0f
    );

    const int engineOptions = singleThreadedAudio ? (irrklang::ESEO_DEFAULT_OPTIONS & ~irrklang::ESEO_MULTI_THREADED) : irrklang::ESEO_DEFAULT_OPTIONS;

    audioEngine = irrklang::createIrrKlangDevice(irrklang::ESOD_DIRECT_SOUND_8, engineOptions);

    if (!audioEngine) {
        std::cerr << "Warning: Could not initialise irrKlang.\n";
        return;
    }

    // Load voice recordings.
    for (const MissionDefinition& mission : missions) {
        loadVoice(mission.target.frequencyKHz, mission.voicePath.c_str());
    }

    // Ensure every mission has required voice recording.
    if (voiceClips.size() != missions.size()) {
        std::cerr << "Error: Essential mission audio is missing.\n";

        return;
    }

    // Load teleprinter recordings.
    loadNotification("../Assets/Audio/Incoming_Teleprinter_RTTY.wav", notificationSamples);

    loadNotification("../Assets/Audio/Teleprinter_Unknown.wav", unknownNotificationSamples);

    nativeRadioReady = initialiseNativeRadio();

    if (!nativeRadioReady) {
        stopNativeRadio();

        std::cerr
            << "Warning: Native radio layers unavailable; "
            << "using procedural radio.\n";
    }

    // Register procedural stream for recording and background music.
    auto* loader = new LiveAudioStreamLoader(*this);

    audioEngine->registerAudioStreamLoader(loader);

    loader->drop();

    // Identify virtual sound source.
    char dummy = 0;

    auto* source = audioEngine->addSoundSourceFromMemory(
        &dummy,
        1,
        "radio-mix.live",
        true
    );

    if (!source) {
        std::cerr << "Warning: Could not create radio audio stream.\n";

        stopNativeRadio();

        audioEngine->drop();
        audioEngine = nullptr;

        return;
    }

    source->setStreamMode(irrklang::ESM_STREAMING);

    liveSound = audioEngine->play2D(
        source,
        false,
        false,
        true
    );

    if (!liveSound) {
        std::cerr << "Warning: Could not start radio audio stream.\n";

        stopNativeRadio();

        audioEngine->drop();
        audioEngine = nullptr;

        return;
    }

    routineNotificationSource = createBufferedSource(
        audioEngine,
        notificationSamples,
        "routine-notification"
    );

    unknownNotificationSource = createBufferedSource(
        audioEngine,
        unknownNotificationSamples,
        "unknown-notification"
    );

    loadBackgroundMusic("../Assets/Audio/Sector_04_The_Late_Watch_Chamber.wav");

    deviceReady = true;


    std::cout << "Radio audio initialised using irrKlang (" << (nativeRadioReady ? "native radio layers" : "procedural fallback") << ").\n";
}

RadioAudio::~RadioAudio() {
    deviceReady = false;

    clearNativeCapturePlayback();

    stopSound(backgroundSound);

    stopSound(notificationSound);
    stopSound(liveSound);

    stopNativeRadio();

    if (audioEngine) {
        audioEngine->drop();

        audioEngine = nullptr;
    }
}

void RadioAudio::setPaused(bool paused) {
    this->paused = paused;

    if (!deviceReady || !audioEngine) {
        return;
    }

    audioEngine->setAllSoundsPaused(paused);
}

bool RadioAudio::isReady() const {
    return deviceReady;
}

void RadioAudio::loadVoice(int frequencyKHz, const char* path) {

    VoiceClip clip{frequencyKHz, decodeMonoAudio(audioEngine, path)};

    if (clip.samples.empty()) {
        std::cerr << "Warning: Could not decode voice recording: "
            << path << '\n';

        return;
    }

    std::cout << "Voice recording loaded for " << frequencyKHz << " kHz: " << static_cast<float>(clip.samples.size()) / sampleRate << " seconds.\n";

    voiceClips.push_back(std::move(clip));
}

void RadioAudio::loadNotification(const char* path, std::vector<float>& samples) {
    samples = decodeMonoAudio(audioEngine, path);

    if (samples.empty()) {
        std::cerr << "Warning: Could not decode teleprinter sound: " << path << '\n';

        return;
    }

    std::cout << "Teleprinter sound loaded: " << path << " | " << samples.size() / sampleRate << " seconds.\n";
}


void RadioAudio::loadBackgroundMusic(const char* path) {
    if (!audioEngine) {
        return;
    }

    auto* source = audioEngine->getSoundSource(path, false);

    if (!source) {
        source = audioEngine->addSoundSourceFromFile(
            path,
            irrklang::ESM_NO_STREAMING,
            false
        );
    }

    if (!source) {
        std::cerr << "Warning: Background music not found: " << path << '\n';

        return;
    }

    source->setForcedStreamingThreshold(-1);
    source->setStreamMode(irrklang::ESM_NO_STREAMING);

    backgroundSound = audioEngine->play2D(
        source,
        true,  // Loop
        true,  // Start paused
        true   // Track sound
    );

    if (!backgroundSound) {
        std::cerr << "Warning: Background music not found: " << path << '\n';

        return;
    }

    backgroundSound->setVolume(0.13f);

    backgroundSound->setIsPaused(paused);

    std::cout << "Background music loaded: " << backgroundSound->getPlayLength() / 1000.0f << " seconds.\n";
}


bool RadioAudio::initialiseNativeRadio() {
    static_assert(voiceVariantCount == voiceCutoffs.size());
    static_assert(toneCount == toneFrequencies.size());

    // Radio static.
    auto* noiseSource = createBufferedSource(
        audioEngine,
        makeRadioNoise(),
        "radio-native-noise"
    );

    nativeNoiseSound = startSilentLoop(
        audioEngine,
        noiseSource,
        paused
    );

    if (!nativeNoiseSound) {
        return false;
    }

    // Station test tones.
    for (std::size_t i = 0; i < toneFrequencies.size(); ++i) {
        const std::string name = "radio-native-tone-" + std::to_string(i);

        auto* source = createBufferedSource(
            audioEngine,
            makeRadioTone(toneFrequencies[i]),
            name.c_str()
        );

        nativeToneSounds[i] = startSilentLoop(
            audioEngine,
            source,
            paused
        );

        if (!nativeToneSounds[i]) {
            return false;
        }
    }

    // Preprocess voice transmissions.
    for (const VoiceClip& clip : voiceClips) {
        NativeVoiceClip nativeClip;

        nativeClip.frequencyKHz = clip.frequencyKHz;

        for (std::size_t i = 0; i < voiceCutoffs.size(); ++i) {
            const std::string name =
                "radio-native-voice-" +
                std::to_string(clip.frequencyKHz) +
                "-" +
                std::to_string(i);

            nativeClip.sources[i] = createBufferedSource(
                audioEngine,
                filterVoice(clip.samples, voiceCutoffs[i]),
                name.c_str()
            );

            if (!nativeClip.sources[i]) {
                return false;
            }
        }

        nativeVoiceClips.push_back(nativeClip);
    }

    return true;
}

void RadioAudio::stopNativeRadio() {
    stopSound(nativeNoiseSound);

    for (auto*& sound : nativeToneSounds) {
        stopSound(sound);
    }

    for (auto*& sound : nativeVoiceSounds) {
        stopSound(sound);
    }
}

void RadioAudio::startNativeVoice(int frequencyKHz) {
    nativeVoiceVolumes.fill(0.0f);

    for (auto*& sound : nativeVoiceSounds) {
        stopSound(sound);
    }

    if (frequencyKHz == 0) {
        return;
    }

    for (const NativeVoiceClip& clip : nativeVoiceClips) {
        if (clip.frequencyKHz != frequencyKHz) {
            continue;
        }

        // Start each variant paused and silent.
        for (std::size_t i = 0; i < clip.sources.size(); ++i) {
            nativeVoiceSounds[i] = startSilentLoop(
                audioEngine,
                clip.sources[i],
                true
            );

            if (!nativeVoiceSounds[i]) {
                std::cerr 
                    << "Warning: Could not start native voice variant "
                    << i << " at "
                    << frequencyKHz << " kHz.\n";
            }
        }

        for (auto* sound : nativeVoiceSounds) {
            if (sound) {
                sound->setIsPaused(paused);
            }
        }

        break;
    }
}


void RadioAudio::updateNativeRadio() {
    if (!deviceReady || !nativeRadioReady) {
        return;
    }

    const int stationKHz = targetStationKHz.load();

    const int authorisedKHz = activeMissionVoiceFrequencyKHz.load();

    const float strength = std::clamp(targetStrength.load(), 0.0f, 1.0f);

    const float clarity = std::clamp(targetClarity.load(), 0.0f, 1.0f);

    const float fineLock = std::clamp(targetFineLock.load(), 0.0f, 1.0f);

    const float content = std::clamp(targetContent.load(), 0.0f, 1.0f);

    const float gain = std::clamp(targetGain.load(), 0.0f, 2.0f);

    const float toneHz = targetToneHz.load();

    // Existing reception calculations.
    const float receptionLevel = strength * (0.15f + 0.85f * fineLock) * gain;

    const float interference = std::clamp((0.90f - clarity) / 0.28f, 0.0f, 1.0f);

    bool voiceAvailable = false;

    for (const auto* sound : nativeVoiceSounds) {
        if (sound) {
            voiceAvailable = true;

            break;
        }
    }

    const bool isVoiceStation =
        authorisedKHz != 0 &&
        stationKHz == authorisedKHz &&
        voiceAvailable;

    const bool isToneStation = stationKHz != 0 && !isVoiceStation;

    const bool suppressRadio = playingCapture.load();


    // -------------------------------------------------
    // Radio static
    // -------------------------------------------------

    float noiseLevel = 0.075f * gain;

    if (stationKHz != 0 && strength > 0.03f) {
        noiseLevel = (0.025f + interference * 0.30f) * gain;
    }

    if (nativeNoiseSound) {
        setLayerVolume(
            nativeNoiseSound,
            suppressRadio ? 0.0f : noiseLevel,
            nativeNoiseVolume
        );
    }


    // -------------------------------------------------
    // Voice transmission
    // -------------------------------------------------

    std::size_t variant = voiceVariantCount - 1;

    if (content < 0.999f) {
        const float cutoff = 350.0f + content * 600.0f;

        variant = static_cast<std::size_t>(std::lround((cutoff - 350.0f) / 150.0f));
    }

    const float voiceLevel = isVoiceStation && !suppressRadio ? receptionLevel * (0.72f - 0.35f * interference) : 0.0f;

    // Select closest available filter variant.
    std::size_t selected = voiceVariantCount;

    for (std::size_t i = 0; i < nativeVoiceSounds.size(); ++i) {
        if (!nativeVoiceSounds[i]) {
            continue;
        }

        if (selected == voiceVariantCount || std::abs(voiceCutoffs[i] - voiceCutoffs[variant]) <
            std::abs(voiceCutoffs[selected] - voiceCutoffs[variant])) {
            selected = i;
        }
    }

    for (std::size_t i = 0; i < nativeVoiceSounds.size(); ++i) {
        if (nativeVoiceSounds[i]) {
            setLayerVolume(
                nativeVoiceSounds[i],
                i == selected ? voiceLevel : 0.0f,
                nativeVoiceVolumes[i]
            );
        }
    }

    // -------------------------------------------------
    // Other stations' test tones
    // -------------------------------------------------

    const float seconds = static_cast<float>(
        std::fmod(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(), 0.2)
    );

    const float wobble = (1.0f - fineLock) * 24.0f * std::sin(2.0f * pi * 5.0f * seconds);

    for (std::size_t i = 0; i < nativeToneSounds.size(); ++i) {
        auto* sound = nativeToneSounds[i];

        if (!sound) {
            continue;
        }

        const bool selectedTone = isToneStation && toneHz == toneFrequencies[i];

        const float volume = selectedTone && !suppressRadio ? receptionLevel * 0.18f * 1.25f : 0.0f;

        setLayerVolume(
            sound,
            volume,
            nativeToneVolumes[i]
        );

        if (selectedTone && !suppressRadio) {
            const float speed =
                (toneHz + wobble) / toneHz;

            if (
                std::abs(speed - nativeToneSpeeds[i])
        > 0.0001f
                ) {
                if (sound->setPlaybackSpeed(speed)) {
                    nativeToneSpeeds[i] = speed;
                }
            }
        }
    }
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

    updateNativeRadio();

    updateEngine();
}


void RadioAudio::updateEngine() {
    if (singleThreadedAudio && audioEngine) {
        audioEngine->update();
    }

    updateNativeCapturePlayback();
}

void RadioAudio::resetForOperation() {

    if (!deviceReady || !audioEngine) {
        return;
    }

    // Pause audio whilst resetting operation.
    setPaused(true);

    // Request reset of procedural recording state.
    operationResetRequested.store(true);

    // Stop any outstanding teleprinter transmission.
    stopSound(notificationSound);

    // Remove previous operation's recording.
    clearNativeCapturePlayback();

    // Remove previous mission's active voice.
    setActiveMissionVoiceFrequency(0);

    captureRequested.store(false);
    playbackRequested.store(false);
    stopPlaybackRequested.store(false);

    capturing.store(false);
    captureComplete.store(false);
    playingCapture.store(false);

    capturedFrames.store(0);
    playedFrames.store(0);

    update(SignalReading{}, 0);

    muted.store(false);
    audioEngine->setSoundVolume(1.0f);

    if (backgroundSound) {
        if (!backgroundSound->setPlayPosition(0)) {

            stopSound(backgroundSound);

            loadBackgroundMusic("../Assets/Audio/Sector_04_The_Late_Watch_Chamber.wav");
        }
    }

    setPaused(false);

    updateEngine();
}


void RadioAudio::setActiveMissionVoiceFrequency(int frequencyKHz) {
    const int previous = activeMissionVoiceFrequencyKHz.exchange(frequencyKHz);

    if (deviceReady && nativeRadioReady && previous != frequencyKHz) {
        clearNativeCapturePlayback();

        startNativeVoice(frequencyKHz);

        updateNativeRadio();
    }
}

bool RadioAudio::missionAudioReady() const {
    return !operationResetRequested.load() && activeMissionVoiceFrequencyKHz.load() == appliedMissionVoiceFrequencyKHz.load();
}




void RadioAudio::toggleMute() {
    bool nowMuted = !muted.load();

    muted.store(nowMuted);

    if (audioEngine) {
        audioEngine->setSoundVolume(nowMuted ? 0.0f : 1.0f);
    }
}

bool RadioAudio::isMuted() const {
    return muted.load();
}

void RadioAudio::playIncomingMessage(TeleprinterSound sound) {
    if (!deviceReady || sound == TeleprinterSound::None) {
        return;
    }

    irrklang::ISoundSource* source = routineNotificationSource;

    if (sound == TeleprinterSound::Unregistered && unknownNotificationSource) {

        source = unknownNotificationSource;
    }

    if (!source) {
        return;
    }

    stopSound(notificationSound);

    notificationSound = audioEngine->play2D(
        source,
        false,
        true,
        true
    );

    if (notificationSound) {
        notificationSound->setVolume(0.90f);
        notificationSound->setIsPaused(false);

        updateEngine();
    }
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

    if (nativeRadioReady) {
        clearNativeCapturePlayback();
        updateNativeRadio();
    }

    captureComplete.store(false);
    capturedFrames.store(0);
    playedFrames.store(0);

    // Synchronise.
    if (nativeRadioReady) {
        captureVoiceStartFrame.store(0);

        for (auto* sound : nativeVoiceSounds) {
            if (!sound) {
                continue;
            }

            const auto position = sound->getPlayPosition();

            if (position != static_cast<irrklang::ik_u32>(-1)) {
                captureVoiceStartFrame.store(static_cast<std::size_t>(position) * captureSampleRate / 1000);

                break;
            }
        }
    }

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

void RadioAudio::clearNativeCapturePlayback() {
    stopSound(capturePlaybackSound);

    if (capturePlaybackSource && audioEngine) {
        audioEngine->removeSoundSource(capturePlaybackSource);
    }

    capturePlaybackSource = nullptr;

    playingCapture.store(false);
}

void RadioAudio::updateNativeCapturePlayback() {
    if (!capturePlaybackSound) {
        return;
    }

    if (capturePlaybackSound->isFinished()) {
        playedFrames.store(capturedSamples.size());

        stopSound(capturePlaybackSound);

        playingCapture.store(false);

        updateNativeRadio();

        return;
    }

    const auto position = capturePlaybackSound->getPlayPosition();

    if (position != static_cast<irrklang::ik_u32>(-1)) {
        const std::size_t frames = static_cast<std::size_t>(position) * captureSampleRate / 1000;

        playedFrames.store((std::min)(frames, capturedSamples.size()));
    }
}

void RadioAudio::toggleCapturePlayback() {

    if (!missionAudioReady() || capturing.load() || captureRequested.load()) {
        return;
    }

    // Retain procedural playback as a fallback.
    if (!nativeRadioReady) {
        if (playingCapture.load()) {
            stopPlaybackRequested.store(true);
        }
        else if (captureComplete.load()) {
            playbackRequested.store(true);
        }

        return;
    }

    // Stop existing playback.
    if (playingCapture.load()) {
        stopSound(capturePlaybackSound);

        playingCapture.store(false);

        updateNativeRadio();
        updateEngine();

        return;
    }

    if (!captureComplete.load()) {
        return;
    }

    // Create buffered sound from completed recording.
    if (!capturePlaybackSource) {
        capturePlaybackSource = createBufferedSource(
            audioEngine,
            capturedSamples,
            "radio-captured-playback"
        );
    }

    if (!capturePlaybackSource) {
        std::cerr << "Warning: Could not create capture playback source.\n";
        return;
    }

    capturePlaybackSound = audioEngine->play2D(
        capturePlaybackSource,
        false,
        true,
        true
    );

    if (!capturePlaybackSound) {
        std::cerr << "Warning: Could not start capture playback.\n";
        return;
    }

    playedFrames.store(0);
    playingCapture.store(true);

    // Silence live receiver.
    updateNativeRadio();

    capturePlaybackSound->setVolume(1.0f);
    capturePlaybackSound->setIsPaused(paused);

    updateEngine();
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


void RadioAudio::generateSamples(float* output, std::uint32_t frameCount) {

    const int authorisedVoiceKHz = activeMissionVoiceFrequencyKHz.load();

    const bool resettingOperation = operationResetRequested.load();

    if (resettingOperation || authorisedVoiceKHz != appliedMissionVoiceFrequencyKHz.load()) { 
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

        if (resettingOperation) {
            operationResetRequested.store(false);
        }
    }


    // Process recording commands on audio thread.
    if (captureRequested.exchange(false)) {
        if (nativeRadioReady && activeVoiceSamples && !activeVoiceSamples->empty()) {
            voiceCursor = captureVoiceStartFrame.load() % activeVoiceSamples->size();

            voiceFilterState = 0.0f;
        }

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

    // Only fallback mixer handles procedural playback.
    bool playingNow = !nativeRadioReady && playingCapture.load();


    int stationKHz = targetStationKHz.load();


    float strength = std::clamp(targetStrength.load(), 0.0f, 1.0f);

    float clarity = std::clamp(targetClarity.load(), 0.0f, 1.0f);

    float fineLock = std::clamp(targetFineLock.load(), 0.0f, 1.0f);

    float content = std::clamp(targetContent.load(), 0.0f, 1.0f);

    float gain = std::clamp(targetGain.load(), 0.0f, 2.0f);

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


    float desiredCutoffHz = 3400.0f;

    if (content < 0.999f) {
        desiredCutoffHz = 350.0f + content * 600.0f;
    }

    if (nativeRadioReady && !recordingNow) {

        smoothedVoiceLevel = desiredVoiceLevel;
        smoothedToneLevel = desiredToneLevel;
        smoothedNoise = desiredNoise;
        smoothedCutoffHz = desiredCutoffHz;

        // Preserve recording system's sample clock.
        sampleCounter += frameCount;

        // Supply silence to procedural stream.
        std::fill_n(
            output,
            static_cast<std::size_t>(frameCount) * 2,
            0.0f
        );

        return;
    }

    for (std::uint32_t i = 0; i < frameCount; ++i) {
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
        }

        float tone = std::sin(phase) + 0.25f * content * std::sin(phase * 3.0f);

        float toneOutput = tone * smoothedGate * smoothedToneLevel;

        // -------------------------------------------------
        // Final audio mix
        // -------------------------------------------------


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

        
        // Native irrKlang layers now produce audible live radio.
        if (nativeRadioReady) {
            sample = 0.0f;
        }

        // Play a previously captured recording
        if (playingNow && playbackCursor < capturedSamples.size()) {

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


        leftSample = std::clamp(
            leftSample,
            -0.85f,
            0.85f
        );

        rightSample = std::clamp(
            rightSample,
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
