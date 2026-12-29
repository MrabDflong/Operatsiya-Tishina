#pragma once

#include <irrKlang.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <iostream>
#include <string_view>
#include <thread>

namespace RadioStreamTest {

    struct StreamState {
        std::atomic<float> frequency{ 440.0f };
        std::atomic<unsigned long long> generatedFrames{ 0 };
    };

    // Generate audio samples whenever irrKlang requests them.
    class TestStream : public irrklang::IAudioStream {
    public:
        explicit TestStream(StreamState& state) : state(state) {}

        irrklang::SAudioStreamFormat getFormat() override {
            irrklang::SAudioStreamFormat format{};

            format.ChannelCount = 2;
            format.FrameCount = -1;
            format.SampleRate = 48000;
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

            constexpr double twoPi = 6.283185307179586;

            const double phaseStep = twoPi * state.frequency.load() / 48000.0;

            for (irrklang::ik_s32 i = 0; i < frameCount; ++i) {

                auto sample = static_cast<irrklang::ik_s16>(std::sin(phase) * 2000.0);

                output[i * 2] = sample;
                output[i * 2 + 1] = sample;

                phase += phaseStep;

                if (phase >= twoPi) {
                    phase -= twoPi;
                }
            }

            state.generatedFrames.fetch_add(frameCount);

            return frameCount;
        }

    private:
        StreamState& state;
        double phase = 0.0;
    };


    // Register custom stream format with irrKlang.
    class TestStreamLoader : public irrklang::IAudioStreamLoader {
    public:
        explicit TestStreamLoader(StreamState& state) : state(state) {}

        bool isALoadableFileExtension(const irrklang::ik_c8* fileName) override {
            return fileName && std::string_view(fileName) == "radio-test.live";
        }

        irrklang::IAudioStream* createAudioStream(irrklang::IFileReader* file) override {
            return new TestStream(state);
        }

    private:
        StreamState& state;
    };


    inline bool run() {
        StreamState state;

        auto* engine = irrklang::createIrrKlangDevice();

        if (!engine) {
            return false;
        }

        auto* loader = new TestStreamLoader(state);

        engine->registerAudioStreamLoader(loader);

        loader->drop();

        // Dummy data identifies virtual sound source.
        char dummy = 0;

        auto* source = engine->addSoundSourceFromMemory(
            &dummy,
            1,
            "radio-test.live",
            true
        );

        if (!source) {
            std::cerr << "Custom audio source failed.\n";
            engine->drop();
            return false;
        }

        source->setStreamMode(irrklang::ESM_STREAMING);

        auto* sound = engine->play2D(
            source,
            false,
            false,
            true
        );

        if (!sound) {
            std::cerr << "Custom stream playback failed.\n";
            engine->drop();
            return false;
        }

        std::cout << "Playing 440 Hz test tone.\n";

        std::this_thread::sleep_for(std::chrono::seconds(2));

        const auto firstCount =
            state.generatedFrames.load();

        std::cout << "Generated frames: " << firstCount << '\n';

        state.frequency.store(660.0f);

        std::cout << "Changing frequency to 660 Hz.\n";

        std::this_thread::sleep_for(std::chrono::seconds(2));

        const auto secondCount = state.generatedFrames.load();

        std::cout << "Generated frames: " << secondCount << '\n';

        bool passed = !sound->isFinished() && firstCount > 0 && secondCount > firstCount;

        sound->stop();
        sound->drop();

        engine->drop();

        return passed;
    }
}