#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <assimp/matrix4x4.h>
#include <assimp/vector3.h>

#include "Shader.h"
#include "Model.h"
#include "Camera.h"
#include "Radio.h"
#include "Signal.h"
#include "RadioAudio.h"
#include "InterceptionSystem.h"

#include <array>
#include <iostream>
#include <iomanip>





int main() {
    if (!glfwInit()) {
        std::cerr << "Failed to initialise GLFW.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1280, 720, "Operatsiya Tishina", nullptr, nullptr);

    if (!window) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialise GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glEnable(GL_DEPTH_TEST);
    glfwSwapInterval(1);

    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << '\n';

    int result = 0;

    try {
        Shader shader("Shaders/scene.vert", "Shaders/scene.frag");

        // Specialised fragment shader for signal CRT.
        Shader crtShader("Shaders/scene.vert", "Shaders/crt.frag");

        Shader playbackShader("Shaders/playback.vert", "Shaders/playback.frag");

        Model room("../Assets/Models/ListeningRoom_UVFixed.glb");

        std::cout << "Room loaded successfully.\n";
        std::cout << "Drawable meshes: " << room.meshCount() << '\n';

        // Create camera controller.
        Camera camera;
        Radio radio;
        SignalEnvironment signalEnvironment;
        
        RadioAudio radioAudio;
        InterceptionSystem interception;

        // Recorded waveform for playback CRT.
        std::array<float, 64> capturedWaveform{};

        bool waveformReady = false;

        // Track key presses to avoid repeated tuning every frame.
        bool previousTuneLeftPressed = false;
        bool previousTuneRightPressed = false;
        bool previousMouseLeftPressed = false;

        bool previousBandwidthUpPressed = false;
        bool previousBandwidthDownPressed = false;

        bool previousMutePressed = false;

        bool previousRecordPressed = false;
        bool previousPlaybackPressed = false;

        // Track mouse dragging on the radio's tuning knob.
        bool draggingTuningKnob = false;
        double lastDragMouseX = 0.0;
        double accumulatedDragX = 0.0;

        // Gain knob dragging.
        bool draggingGainKnob = false;
        double lastGainDragMouseX = 0.0;
        double accumulatedGainDragX = 0.0;

        // Fine-tuning knob dragging.
        bool draggingFineTuneKnob = false;
        double lastFineDragMouseX = 0.0;
        double accumulatedFineDragX = 0.0;

        // Bandwidth knob dragging.
        bool bandwidthDragging = false;
        double bandwidthDragStartX = 0.0;
        int bandwidthDragStartKHz = 160;


        // Allow GLFW to access camera for scrolling.
        glfwSetWindowUserPointer(window, &camera);

        glfwSetScrollCallback(window,
            [](GLFWwindow* callbackWindow, double xOffset, double yOffset) {
                Camera* camera = static_cast<Camera*>(
                    glfwGetWindowUserPointer(callbackWindow)
                    );

                if (camera != nullptr) {
                    camera->onScroll(yOffset);
                }
            }
        );


        double previousTime = glfwGetTime();

        // Start a new recording. Shared by R key and physical RECORD button.
        auto startRecording = [&]() {
            if (interception.begin(radioAudio)) {
                capturedWaveform.fill(0.0f);
                waveformReady = false;
            }
        };

        // Start or stop playback. Shared by P key and physical PLAY button.
        auto togglePlayback = [&]() {
            if (!radioAudio.captureFinished()) {
                std::cout << "No completed recording available.\n";
                return;
            }

            radioAudio.toggleCapturePlayback();

            std::cout << "Playback toggled.\n";
        };

        // Mute
        auto toggleRadioMute = [&]() {
            radioAudio.toggleMute();

            bool nowMuted = radioAudio.isMuted();

            std::cout << (nowMuted ? "Radio muted.\n" : "Radio unmuted.\n");

            glfwSetWindowTitle(
                window,
                nowMuted
                ? "Operatsiya Tishina [MUTED]"
                : "Operatsiya Tishina"
            );
        };

        while (!glfwWindowShouldClose(window)) {
            double currentTime = glfwGetTime();
            float deltaTime = static_cast<float>(currentTime - previousTime);

            previousTime = currentTime;

            // Update camera movement, rotation and input.
            camera.update(window, deltaTime);

            // Remember frequency before processing input.
            int frequencyBeforeInput = radio.getFrequencyKHz();

            // Read tuning keys.
            bool tuneLeftPressed = glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS;

            bool tuneRightPressed = glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS;

            // Only allow tuning when focused on the radio.
            if (camera.isFocusedOn(FocusTarget::Radio)) {
                if (tuneLeftPressed && !previousTuneLeftPressed) {
                    radio.tune(-1);
                }

                if (tuneRightPressed && !previousTuneRightPressed) {
                    radio.tune(1);
                }
            }

            previousTuneLeftPressed = tuneLeftPressed;
            previousTuneRightPressed = tuneRightPressed;

            // Up arrow widens filter. Down arrow narrows filter.
            bool bandwidthUpPressed = glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS;

            bool bandwidthDownPressed = glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS;

            // Mute
            bool mutePressed = glfwGetKey(window, GLFW_KEY_M) == GLFW_PRESS;

            if (mutePressed && !previousMutePressed) {
				toggleRadioMute();
            }

            previousMutePressed = mutePressed;


            // --------------------------------------------------
            // Recording and playback keyboard controls
            // --------------------------------------------------

            bool canOperateRecorder =
                camera.isFocusedOn(FocusTarget::Radio) ||
                camera.isFocusedOn(FocusTarget::Monitor);

            // R = Start new recording.
            bool recordPressed = glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;

            if (recordPressed && !previousRecordPressed && canOperateRecorder) {

                startRecording();
            }

            previousRecordPressed = recordPressed;

            // P = Start / stop playback.
            bool playbackPressed = glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;

            if (playbackPressed && !previousPlaybackPressed && canOperateRecorder) {

                togglePlayback();
            }

            previousPlaybackPressed = playbackPressed;


            // Allow bandwidth adjustment from both radio and monitor views.
            if (camera.isFocusedOn(FocusTarget::Radio) || camera.isFocusedOn(FocusTarget::Monitor)) {

                int previousBandwidth = radio.getBandwidthKHz();

                if (bandwidthUpPressed && !previousBandwidthUpPressed) {
                    radio.adjustBandwidth(1);
                }

                if (bandwidthDownPressed && !previousBandwidthDownPressed) {
                    radio.adjustBandwidth(-1);
                }

                if (radio.getBandwidthKHz() != previousBandwidth) {
                    SignalReading reading = signalEnvironment.sample(
                        radio.getFrequencyKHz(),
                        radio.getBandwidthKHz()
                    );

                    std::cout << "Receiver bandwidth: "
                        << radio.getBandwidthKHz()
                        << " kHz | Clarity: "
                        << std::fixed << std::setprecision(0)
                        << reading.clarity * 100.0f
                        << "% | Content: "
                        << reading.contentRetention * 100.0f
                        << "% | Usable quality: "
                        << reading.usableQuality * 100.0f
                        << "%\n";
                }
            }

            previousBandwidthUpPressed = bandwidthUpPressed;
            previousBandwidthDownPressed = bandwidthDownPressed;


            int width, height;
            glfwGetFramebufferSize(window, &width, &height);

            if (width > 0 && height > 0) {
                // Detect a new left mouse click.
                bool mouseLeftPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

                if (mouseLeftPressed && !previousMouseLeftPressed) {
                    double mouseX = 0.0;
                    double mouseY = 0.0;

                    glfwGetCursorPos(window, &mouseX, &mouseY);

                    int windowWidth = 0;
                    int windowHeight = 0;
                    glfwGetWindowSize(window, &windowWidth, &windowHeight);

                    if (windowWidth > 0 && windowHeight > 0) {
                        CameraRay ray = camera.getMouseRay(
                            room.centre(),
                            room.radius(),
                            width,
                            height,
                            windowWidth,
                            windowHeight,
                            mouseX,
                            mouseY
                        );

                        auto selected = room.pick(ray.origin, ray.direction);

                        if (selected) {
                            const std::string& name = selected->name;

                            std::cout << "Clicked: " << name << '\n';


                            // PLAY: Switch cap.008.
                            bool isPlayButton =
                                name.rfind("Switch ", 0) == 0 &&
                                name.find("cap.008") != std::string::npos;

                            // RECORD: Switch cap.009.
                            bool isRecordButton =
                                name.rfind("Switch ", 0) == 0 &&
                                name.find("cap.009") != std::string::npos;

                            // MUTE: Switch cap.003.
                            bool isMuteButton =
                                name.rfind("Switch ", 0) == 0 &&
                                name.find("cap.003") != std::string::npos;


                            bool canClickRecorder =
                                camera.isFocusedOn(FocusTarget::Radio) ||
                                camera.isFocusedOn(FocusTarget::Monitor);

                            if (canClickRecorder) {
                                if (isRecordButton) {
                                    startRecording();

                                    std::cout << "Physical RECORD button pressed.\n";
                                }
                                else if (isPlayButton) {
                                    togglePlayback();

                                    std::cout << "Physical PLAY button pressed.\n";
                                }
                                else if (isMuteButton) {
                                    toggleRadioMute();

                                    std::cout << "Physical MUTE button pressed.\n";
                                }
                            }

                            // Gain control: right-hand knob above the main tuning dial.
                            bool isGainKnob =
                                name.rfind("Beat_Frequency", 0) == 0 ||
                                (name.rfind("Grip ", 0) == 0 && name.find(".005") != std::string::npos);

                            // Fine-tuning control: left-hand knob above the main dial.
                            bool isFineTuneKnob =
                                name.rfind("Fine_Tune", 0) == 0 ||
                                (name.rfind("Grip ", 0) == 0 &&
                                    name.find(".004") != std::string::npos);

                            // Start dragging if tuning knob is selected while camera is focused on radio.
                            bool isTuningKnob =
                                name.rfind("Tune ", 0) == 0 ||
                                (name.rfind("Grip ", 0) == 0 &&
                                    name.find(".006") != std::string::npos);


                            // Bandwidth knob: Grip index.011 and inset cap.011.
                            bool isBandwidthKnob =
                                name.rfind("Grip ", 0) == 0 &&
                                (name.find("index.011") != std::string::npos ||
                                    name.find("inset cap.011") != std::string::npos);

                            if (isTuningKnob && camera.isFocusedOn(FocusTarget::Radio)) {
                                draggingTuningKnob = true;
                                lastDragMouseX = mouseX;
                                accumulatedDragX = 0.0;

                                std::cout << "Tuning knob selected.\n";
                            }

                            if (isGainKnob && camera.isFocusedOn(FocusTarget::Radio)) {
                                draggingGainKnob = true;
                                draggingTuningKnob = false;

                                lastGainDragMouseX = mouseX;
                                accumulatedGainDragX = 0.0;

                                std::cout << "Gain knob selected.\n";
                            }

                            if (isFineTuneKnob && camera.isFocusedOn(FocusTarget::Radio)) {
                                draggingFineTuneKnob = true;

                                // Only operate one knob at a time.
                                draggingTuningKnob = false;
                                draggingGainKnob = false;
                                bandwidthDragging = false;
                                lastFineDragMouseX = mouseX;
                                accumulatedFineDragX = 0.0;

                                std::cout << "Fine-tuning knob selected.\n";
                            }

                            // Bandwidth knob click handling.
                            if (isBandwidthKnob && (camera.isFocusedOn(FocusTarget::Radio) || camera.isFocusedOn(FocusTarget::Monitor))) {

                                bandwidthDragging = true;

                                // Only operate one knob at a time.
                                draggingTuningKnob = false;
                                draggingGainKnob = false;
                                draggingFineTuneKnob = false;

                                // Remember horizontal mouse position.
                                bandwidthDragStartX = mouseX;
                                bandwidthDragStartKHz = radio.getBandwidthKHz();

                                std::cout << "Bandwidth knob selected.\n";
                            }


                            // Categorise interactive objects by their Blender names.
                            bool isMap =
                                name.find("Plotting") != std::string::npos ||
                                name.find("Map") != std::string::npos ||
                                name.find("Set square") != std::string::npos;

                            bool isMonitor =
                                name.find("Monitor") != std::string::npos ||
                                name.find("CRT") != std::string::npos;

                            bool isRadio =
                                name.find("Radio") != std::string::npos ||
                                name.find("Receiver") != std::string::npos ||
                                name.find("Modular") != std::string::npos ||
                                isTuningKnob ||
                                isGainKnob ||
                                isFineTuneKnob ||
                                isBandwidthKnob ||
                                isPlayButton ||
                                isRecordButton ||
                                isMuteButton;

                            // Keep the current monitor view when operating its bandwidth knob.
                            bool keepMonitorFocus = (isBandwidthKnob || isPlayButton || isRecordButton || isMuteButton) && camera.isFocusedOn(FocusTarget::Monitor);

                            if ((isMap || isMonitor || isRadio) && !keepMonitorFocus) {
                                FocusTarget target = FocusTarget::Radio;
                                std::string anchorName;
                                bool includeNumberedVariants = false;

                                if (isMap) {
                                    target = FocusTarget::Map; 
                                    anchorName = "Plotting_Map";
                                } else if (isMonitor) {
                                    target = FocusTarget::Monitor;

                                    // Each monitor receives its own fixed viewpoint.
                                    if (name.find("Monitor_Bearings") != std::string::npos) {
                                        anchorName = "Monitor_Bearings";
                                    } else if (name.find("Monitor_Playback") != std::string::npos) {
                                        anchorName = "Monitor_Playback";
                                    } else {
                                        anchorName = "Monitor_Signal";
                                    }
                                } else {
                                    target = FocusTarget::Radio;

                                    // Use front panels as a shared reference for radio.
                                    anchorName = "Modular fascia";
                                    includeNumberedVariants = true;
                                }

                                auto anchor = room.objectCentre(
                                    anchorName,
                                    includeNumberedVariants
                                );

                                // Alternative radio anchor, if present in model.
                                if (!anchor && isRadio) {
                                    anchor = room.objectCentre("Radio_Main");
                                }

                                if (anchor) {
                                    aiVector3D viewTarget = *anchor;

                                    // When focusing on radio, frame both tuning controls and signal monitor.
                                    if (target == FocusTarget::Radio) {
                                        auto monitorCentre = room.objectCentre("Monitor_Signal");

                                        if (monitorCentre) {
                                            viewTarget = (*anchor + *monitorCentre) * 0.5f;
                                        }
                                    }

                                    if (camera.focusOn(viewTarget, target)) {
                                        std::cout << "Focusing on: " << anchorName << '\n';
                                    }
                                }
                            }

                        } else {
                            std::cout << "Clicked: nothing\n";
                        }
                    }
                }

                // Stop dragging when button is released or player leaves focused radio view.
                // The three main radio knobs require Radio focus.
                if (!mouseLeftPressed || !camera.isFocusedOn(FocusTarget::Radio)) {
                    draggingTuningKnob = false;
                    accumulatedDragX = 0.0;

                    draggingGainKnob = false;
                    accumulatedGainDragX = 0.0;

                    draggingFineTuneKnob = false;
                    accumulatedFineDragX = 0.0;
                }

                // Bandwidth can be adjusted from either Radio or Monitor focus.
                bool canUseBandwidth =
                    camera.isFocusedOn(FocusTarget::Radio) ||
                    camera.isFocusedOn(FocusTarget::Monitor);

                if (!mouseLeftPressed || !canUseBandwidth) {
                    bandwidthDragging = false;
                }

                // Adjust radio frequency while dragging knob.
                if (mouseLeftPressed && draggingTuningKnob) {
                    double currentMouseX = 0.0;
                    double currentMouseY = 0.0;

                    glfwGetCursorPos(
                        window,
                        &currentMouseX,
                        &currentMouseY
                    );

                    // Calculate horizontal mouse movement.
                    double movementX = currentMouseX - lastDragMouseX;
                    lastDragMouseX = currentMouseX;

                    accumulatedDragX += movementX;

                    // Each 12 pixels corresponds to one tuning step.
                    constexpr double pixelsPerStep = 12.0;

                    int steps = static_cast<int>(accumulatedDragX / pixelsPerStep);

                    if (steps != 0) {
                        radio.tune(steps);

                        accumulatedDragX -= static_cast<double>(steps) * pixelsPerStep;
                    }
                }


                // Adjust gain while dragging the gain control.
                if (mouseLeftPressed && draggingGainKnob) {
                    double currentMouseX = 0.0;
                    double currentMouseY = 0.0;

                    glfwGetCursorPos(
                        window,
                        &currentMouseX,
                        &currentMouseY
                    );

                    double movementX = currentMouseX - lastGainDragMouseX;

                    lastGainDragMouseX = currentMouseX;
                    accumulatedGainDragX += movementX;

                    constexpr double pixelsPerGainStep = 12.0;

                    int steps = static_cast<int>(accumulatedGainDragX / pixelsPerGainStep);

                    if (steps != 0) {
                        int previousGain = radio.getGainPercent();

                        radio.adjustGain(steps);

                        accumulatedGainDragX -= static_cast<double>(steps) * pixelsPerGainStep;

                        if (radio.getGainPercent() != previousGain) {
                            std::cout << "Radio gain: " << radio.getGainPercent() << "%\n";
                        }
                    }
                }


                // Adjust fine tuning while dragging left-hand knob.
                if (mouseLeftPressed && draggingFineTuneKnob) {
                    double currentMouseX = 0.0;
                    double currentMouseY = 0.0;

                    glfwGetCursorPos(
                        window,
                        &currentMouseX,
                        &currentMouseY
                    );

                    double movementX = currentMouseX - lastFineDragMouseX;

                    lastFineDragMouseX = currentMouseX;
                    accumulatedFineDragX += movementX;

                    constexpr double pixelsPerFineStep = 12.0;

                    int steps = static_cast<int>(accumulatedFineDragX / pixelsPerFineStep);

                    if (steps != 0) {
                        int previousFrequency = radio.getFrequencyKHz();

                        // Each step changes frequency by 1 kHz.
                        radio.fineTune(steps);

                        accumulatedFineDragX -= static_cast<double>(steps) * pixelsPerFineStep;

                        if (radio.getFrequencyKHz() != previousFrequency) {
                            std::cout << "Fine tuning: "
                                << radio.getFineOffsetKHz()
                                << " kHz offset\n";
                        }
                    }
                }

                if (bandwidthDragging) {
                    bool leftHeld = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

                    if (!leftHeld) {
                        bandwidthDragging = false;
                    }
                    else {
                        double mouseX = 0.0;
                        double mouseY = 0.0;

                        glfwGetCursorPos(window, &mouseX, &mouseY);

                        constexpr double pixelsPerStep = 12.0;
                        constexpr int kHzPerStep = 20;

                        int steps = static_cast<int>((mouseX - bandwidthDragStartX) / pixelsPerStep);

                        int targetBandwidth = std::clamp(
                            bandwidthDragStartKHz + steps * kHzPerStep,
                            20,
                            200
                        );

                        int deltaSteps = (targetBandwidth - radio.getBandwidthKHz()) / kHzPerStep;

                        if (deltaSteps != 0) {
                            radio.adjustBandwidth(deltaSteps);

                            std::cout << "Receiver bandwidth: "
                                << radio.getBandwidthKHz()
                                << " kHz\n";
                        }
                    }
                }


                previousMouseLeftPressed = mouseLeftPressed;

                // Sample signal whenever radio frequency changes.
                if (radio.getFrequencyKHz() != frequencyBeforeInput) {
                    SignalReading reading = signalEnvironment.sample(
                        radio.getFrequencyKHz(),
                        radio.getBandwidthKHz()
                    );

                    std::cout << std::fixed
                        << std::setprecision(3)
                        << "Frequency: "
                        << radio.getFrequencyKHz() / 1000.0
                        << " MHz";

                    std::cout << std::setprecision(0)
                        << " | Signal: "
                        << reading.strength * 100.0f
                        << "%"
                        << " | Clarity: "
                        << reading.clarity * 100.0f
                        << "%\n";
                }

                glViewport(0, 0, width, height);


                glClearColor(0.03f, 0.04f, 0.03f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                aiMatrix4x4 viewProjection = camera.getViewProjection(
                    room.centre(),
                    room.radius(),
                    width,
                    height
                );

                // Convert radio frequency into a physical knob angle. Every 25 kHz step corresponds to 10 degrees of rotation.
                constexpr float initialFrequencyKHz = 6400.0f;
                constexpr float tuningStepKHz = 25.0f;
                constexpr float degreesPerStep = 10.0f;

                float tuningSteps = (radio.getCoarseFrequencyKHz() - initialFrequencyKHz) / tuningStepKHz;

                // Negative angle makes increasing frequency rotate clockwise.
                room.setTuningRotation(-tuningSteps * degreesPerStep);

                // Gain ranges from 0% to 200%. At 100%, knob uses its original orientation.
                constexpr float defaultGain = 100.0f;
                constexpr float degreesPerGainPercent = 1.35f;

                float gainOffset = static_cast<float>(radio.getGainPercent()) - defaultGain;

                // Increasing gain rotates the knob clockwise.
                room.setGainRotation(-gainOffset * degreesPerGainPercent);

                // Fine-tuning knob: 10 degrees per 1 kHz adjustment. Zero offset retains its original Blender orientation.
                constexpr float degreesPerFineKHz = 10.0f;

                room.setFineTuneRotation(-static_cast<float>(radio.getFineOffsetKHz()) * degreesPerFineKHz);


                //Bandwidth
                // Centre knob between its minimum and maximum bandwidth.
                constexpr float bandwidthCentreKHz = 110.0f;
                constexpr float bandwidthStepKHz = 20.0f;
                constexpr float degreesPerBandwidthStep = 12.0f;

                float bandwidthSteps = (static_cast<float>(radio.getBandwidthKHz()) - bandwidthCentreKHz) / bandwidthStepKHz;

                // Both extremes are equally far from the original orientation.
                room.setBandwidthRotation( -bandwidthSteps * degreesPerBandwidthStep);


                // Sample radio's current frequency every frame.
                SignalReading reading = signalEnvironment.sample(
                    radio.getFrequencyKHz(),
                    radio.getBandwidthKHz()
                );

                // Keep audio synchronised with receiver.
                radioAudio.update(
                    reading,
                    radio.getGainPercent()
                );

                // Check whether recording meets mission requirements.
                interception.update(
                    deltaTime,
                    reading,
                    radioAudio
                );

                // Once recording finishes, obtain waveform.
                if (!waveformReady && radioAudio.captureFinished() && interception.getState() != InterceptionState::Recording) {

                    waveformReady = radioAudio.getCapturedWaveform(capturedWaveform);
                }

                // Only indicate success when a real transmission is detected and receiver is precisely aligned.
                bool perfectlyTuned = reading.strength > 0.1f && reading.fineLock >= 0.999f;

                // Set up ordinary room shader.
                shader.use();
                shader.setMat4("uViewProjection", &viewProjection.a1);

                // Lower-left CRT: frequency-lock indicator.
                shader.setInt("uPilotGreen", perfectlyTuned ? 1 : 0);

                // Upper-right CRT: recording-status indicator.
                shader.setInt("uRecordState", static_cast<int>(interception.getState()));

                // Time used to flash recording light.
                shader.setInt("uRecordTimeMilli", static_cast<int>(glfwGetTime() * 1000.0));

                // Set up animated CRT shader.
                crtShader.use();
                crtShader.setMat4("uViewProjection", &viewProjection.a1);

                // Convert signal values to integer thousandths. Existing Shader class already supports setInt().
                crtShader.setInt(
                    "uSignalMilli",
                    static_cast<int>(reading.strength * 1000.0f)
                );

                crtShader.setInt(
                    "uClarityMilli",
                    static_cast<int>(reading.clarity * 1000.0f)
                );

                crtShader.setInt(
                    "uContentMilli",
                    static_cast<int>(reading.contentRetention * 1000.0f)
                );

                crtShader.setInt(
                    "uFineLockMilli",
                    static_cast<int>(reading.fineLock * 1000.0f)
                );

                crtShader.setInt(
                    "uGainMilli",
                    radio.getGainPercent() * 10
                );

                // GLFW supplies elapsed time in seconds.
                crtShader.setInt(
                    "uTimeMilli",
                    static_cast<int>(glfwGetTime() * 1000.0)
                );


                // --------------------------------------------------
                // Configure recording/playback CRT
                // --------------------------------------------------

                playbackShader.use();

                playbackShader.setMat4(
                    "uViewProjection",
                    &viewProjection.a1
                );

                // Send recording state: idle, recording, recovered or failed.
                playbackShader.setInt(
                    "uRecordState",
                    static_cast<int>(interception.getState())
                );

                // Recording progress, from 0 to 1000.
                playbackShader.setInt(
                    "uRecordProgressMilli",
                    static_cast<int>(
                        interception.getProgress(radioAudio) * 1000.0f
                        )
                );

                // Playback progress, from 0 to 1000.
                playbackShader.setInt(
                    "uPlaybackProgressMilli",
                    static_cast<int>(
                        radioAudio.playbackProgress() * 1000.0f
                        )
                );

                playbackShader.setInt(
                    "uPlaying",
                    radioAudio.isPlayingCapture() ? 1 : 0
                );

                playbackShader.setInt(
                    "uTimeMilli",
                    static_cast<int>(glfwGetTime() * 1000.0)
                );

                // --------------------------------------------------
                // Upload 64 waveform samples to the playback shader
                // --------------------------------------------------

                // The playback shader is currently active.
                GLint activeProgram = 0;

                glGetIntegerv(GL_CURRENT_PROGRAM, &activeProgram);

                GLint waveformLocation = glGetUniformLocation(
                    static_cast<GLuint>(activeProgram),
                    "uWaveform[0]"
                );

                if (waveformLocation >= 0) {
                    glUniform1fv(
                        waveformLocation,
                        static_cast<GLsizei>(capturedWaveform.size()),
                        capturedWaveform.data()
                    );
                }

                // --------------------------------------------------
                // Render room with three shader choices
                // --------------------------------------------------

                room.draw(
                    shader,
                    &crtShader,
                    &playbackShader
                );

                glfwSwapBuffers(window);

            }

            glfwPollEvents();
        }
    }
    catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        result = 1;
    }

    // Remove callbacks and pointers before destroying window.
    glfwSetScrollCallback(window, nullptr);
    glfwSetWindowUserPointer(window, nullptr);

    glfwDestroyWindow(window);
    glfwTerminate();

    return result;
}

