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
#include "DirectionFinder.h"
#include "RemoteBearingSystem.h"
#include "PlottingTool.h"
#include "MapDrawing.h"
#include "BearingNotebook.h"
#include "MissionCommunications.h"
#include "CommunicationsDisplay.h"
#include "PageSlide.h"
#include "MissionGridReport.h"
#include "MissionManager.h"
#include "NarrativeController.h"
#include "IntelligenceCapture.h"
#include "DrawingCompass.h"


#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <cstddef>
#include <vector>


// Correct locations:
// 01: 153443
// 02: 142466
// 03: 214464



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

        Shader bearingsShader("Shaders/playback.vert", "Shaders/bearings.frag");

        Shader pencilShader("Shaders/pencil.vert", "Shaders/pencil.frag");

        Shader notebookShader("Shaders/notebook.vert", "Shaders/notebook.frag");

        Shader communicationsShader("Shaders/communications.vert", "Shaders/communications.frag");
        CommunicationsDisplay communicationsDisplay;

        Model room("../Assets/Models/ListeningRoom_Instruments_Gone.glb");

        Model ruler("../Assets/Models/Plotting_Ruler.glb");

        Model protractor("../Assets/Models/Plotting_ProtractorBlack.glb");

        Model pencil("../Assets/Models/Draughting_Pencil.glb");

        Model compass("../Assets/Models/Drawing_Compass.glb");

        std::cout << "Compass drawable meshes: " << compass.meshCount() << '\n';

        std::cout << "Pencil drawable meshes: " << pencil.meshCount() << '\n';

        std::cout << "Ruler drawable meshes: " << ruler.meshCount() << '\n';

        std::cout << "Protractor drawable meshes: " << protractor.meshCount() << '\n';


        std::cout << "Room loaded successfully.\n";
        std::cout << "Drawable meshes: " << room.meshCount() << '\n';


        // --------------------------------------------------
        // Plotting map and instrument setup
        // --------------------------------------------------

        const auto mapAnchor = room.objectCentre("Plotting_Map");

        if (!mapAnchor) {
            throw std::runtime_error("Plotting_Map mesh was not found.");
        }

        const aiVector3D mapCentre = *mapAnchor;


        const aiVector3D mapEast(
            0.969650f,
            0.0f,
            0.244496f
        );

        const aiVector3D mapNorth(
            0.212799f,
            0.492424f,
            -0.843941f
        );

        const aiVector3D mapNormal(
            -0.120396f,
            0.870356f,
            0.477479f
        );


        const PlottingSurface mapSurface{
            mapCentre,
            mapEast,
            mapNorth,
            mapNormal,
            1.15200f,
            0.88560f
        };

        constexpr float instrumentScale = 0.7981f;


        const ToolFootprint rulerFootprint{
            -0.16008f,
             0.16008f,
            -0.01600f,
             0.01600f
        };


        const ToolFootprint protractorFootprint{
            -0.08500f,
             0.08500f,
            -0.08500f,
             0.01250f
        };


        PlottingTool rulerTool(
            ruler,
            mapSurface,
            rulerFootprint,
            instrumentScale,
            -0.31f,
            0.08f
        );

        rulerTool.setRotationPivot(
            0.0f,
            rulerFootprint.minZ
        );

        PlottingTool protractorTool(
            protractor,
            mapSurface,
            protractorFootprint,
            instrumentScale,
            0.30f,
            0.08f
        );

        // Pencil dimensions.
        const ToolFootprint pencilFootprint{
            -0.088f,
             0.088f,
            -0.00421f,
             0.00421f
        };

        PlottingTool pencilTool(
            pencil,
            mapSurface,
            pencilFootprint,
            instrumentScale,
            0.0f,
            -0.32f
        );

        constexpr float compassScale = 1.45f;

        DrawingCompass compassTool(
            compass,
            mapSurface,
            compassScale,
            0.16f,
            -0.08f
        );

        compassTool.setOpeningDegrees(42.0f);
        compassTool.setRotationRadians(0.0f);

        MapDrawing mapDrawing(mapSurface);


        PlottingTool* selectedTool = nullptr;

        bool compassMode = false;
        bool previousCompassPressed = false;

        enum class CompassDrag {
            None,
            Move,
            Draw
        };

        CompassDrag compassDrag = CompassDrag::None;

        float compassGrabEast = 0.0f;
        float compassGrabNorth = 0.0f;

        float compassPreviousAngle = 0.0f;
        float compassUnwrappedAngle = 0.0f;

        float compassArcMinimum = 0.0f;
        float compassArcMaximum = 0.0f;


        bool previousHomePressed = false;
        bool previousPageUpPressed = false;
        bool previousPageDownPressed = false;

        bool previousCentrePressed = false;

        std::array<bool, 4> previousViewKeys{};

        bool pencilMode = false;
        bool pencilStrokeActive = false;

        bool rulerStrokeActive = false;
        float rulerStrokeEdgeZ = 0.0f;

        bool previousRightPressed = false;

        bool previousPPressed = false;
        bool previousUndoPressed = false;
        bool previousClearPressed = false;

        constexpr float pi = 3.14159265359f;


        auto mapDot = [](const aiVector3D& a, const aiVector3D& b) {
            return a.x * b.x + a.y * b.y + a.z * b.z;
        };


        

        // Create camera controller.
        Camera camera;


        // Define main tuning view for Escape navigation.
        auto radioPanelCentre = room.objectCentre("Modular fascia", true);

        auto signalScreenCentre = room.objectCentre("Monitor_Signal");

        if (radioPanelCentre) {
            aiVector3D radioHome = *radioPanelCentre;

            if (signalScreenCentre) {
                radioHome = (*radioPanelCentre + *signalScreenCentre) * 0.5f;
            }

            camera.setRadioHome(radioHome);
        }


        Radio radio;
        SignalEnvironment signalEnvironment;

        MissionManager missionManager;

        NarrativeController narrativeController;

        RadioAudio radioAudio(missionManager.definitions());
        InterceptionSystem interception;

        DirectionFinder directionFinder;

        RemoteBearingSystem remoteBearingSystem;

        MissionCommunications missionCommunications;


        // Captured measurements displayed here.
        std::vector<IntelligenceCapture> intelligenceLog;

        BearingNotebook bearingNotebook;

        bearingNotebook.update(intelligenceLog, 0);

        // Notebook interface state.
        bool notebookOpen = false;
        std::size_t notebookPage = 0;

        PageSlide notebookSlide;

        std::string incomingNotice;
        double incomingNoticeUntil = 0.0;

        std::string lastWindowTitle;

        bool previousLPressed = false;
        bool previousOlderPressed = false;
        bool previousNewerPressed = false;


        // Mission location-report interface.
        MissionGridReport gridReport;

        bool previousGPressed = false;
        bool previousSubmitPressed = false;
        bool previousGridBackspace = false;

        std::array<bool, 10> previousGridDigits{};


        double lastGridOpenedAt = -1000.0;
        double lastNotebookOpenedAt = -1000.0;


        // Comms
        bool previousI = false;
        bool previousComma = false;
        bool previousPeriod = false;

        // Recorded waveform for playback CRT.
        std::array<float, 64> capturedWaveform{};

        bool waveformReady = false;


        auto applyMission = [&](double now) {
            const MissionDefinition* mission = missionManager.current();

            missionCommunications.setMission(mission);

            gridReport.setMission(mission, now);

            interception.setTargetFrequencyKHz(missionManager.activeVoiceFrequencyKHz());

            radioAudio.setActiveMissionVoiceFrequency(missionManager.activeVoiceFrequencyKHz());

            capturedWaveform.fill(0.0f);
            waveformReady = false;

            if (mission != nullptr) {
                narrativeController.onMissionStarted(mission->number, now);
            }
        };


        auto issueDirective = [&]() {
            if (auto directive = missionManager.createDirective()) {
                communicationsDisplay.receive(*directive);
            }
        };


        const double missionStartTime = glfwGetTime();

        applyMission(missionStartTime);
        issueDirective();


        bool previousTuneLeftPressed = false;
        bool previousTuneRightPressed = false;
        bool previousMouseLeftPressed = false;

        bool previousBandwidthUpPressed = false;
        bool previousBandwidthDownPressed = false;

        bool previousMutePressed = false;

        bool previousRecordPressed = false;
        bool previousPlaybackPressed = false;

        bool previousBearingPressed = false;


        double bearingSavedUntil = 0.0;

        double narrativeInterferenceStartedAt = -1000.0;

        constexpr double narrativeInterferenceDuration = 1.8;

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


            if (communicationsDisplay.canReceiveNarrative(currentTime) && missionManager.update(currentTime)) {
                applyMission(currentTime);

                issueDirective();
            }


            // Update camera movement, rotation and input.
            camera.update(window, deltaTime);


            // --------------------------------------------------
            // Mission position-report controls
            // --------------------------------------------------

            bool gPressed = glfwGetKey(window, GLFW_KEY_G) == GLFW_PRESS;

            if (gPressed && !previousGPressed) {
                if (gridReport.isOpen()) {
                    gridReport.toggle(currentTime);
                }
                else if (camera.isFocusedOn(FocusTarget::Map)) {

                    gridReport.toggle(currentTime);

                    lastGridOpenedAt = currentTime;

                    mapDrawing.endStroke();
                    pencilStrokeActive = false;
                    rulerStrokeActive = false;
                    pencilMode = false;

                    if (selectedTool != nullptr) {
                        selectedTool->stopDrag();
                    }
                }
            }

            previousGPressed = gPressed;

            if (gridReport.isOpen() && !camera.isFocusedOn(FocusTarget::Map)) {

                gridReport.toggle(currentTime);
            }

            for (int digit = 0; digit <= 9; ++digit) {
                bool pressed =
                    glfwGetKey(window, GLFW_KEY_0 + digit) == GLFW_PRESS ||
                    glfwGetKey(window, GLFW_KEY_KP_0 + digit) == GLFW_PRESS;

                if (gridReport.isOpen() && pressed && !previousGridDigits[digit]) {

                    gridReport.enterDigit(digit);
                }

                previousGridDigits[digit] = pressed;
            }

            bool gridBackspace = glfwGetKey(window, GLFW_KEY_BACKSPACE) == GLFW_PRESS;

            if (gridReport.isOpen() && gridBackspace && !previousGridBackspace) {

                gridReport.backspace();
            }

            previousGridBackspace = gridBackspace;


            bool gridSubmit =
                glfwGetKey(window, GLFW_KEY_ENTER) == GLFW_PRESS ||
                glfwGetKey(window, GLFW_KEY_KP_ENTER) == GLFW_PRESS;

            if (gridReport.isOpen() && gridSubmit && !previousSubmitPressed) {

                GridReportResult result = gridReport.submit(intelligenceLog, interception.isRecovered());

                IncomingCommunication reply;

                reply.sender = "HQ-04";
                reply.type = CommunicationType::PositionReport;


                switch (result) {
                case GridReportResult::Incomplete:
                    reply.text =
                        "INVALID REPORT FORMAT. "
                        "SIX GRID DIGITS REQUIRED.";
                    break;

                case GridReportResult::MissingInterception:
                    reply.text =
                        "REPORT REJECTED. "
                        "RECOVER A CLEAR VOICE RECORDING BEFORE SUBMISSION.";
                    break;

                case GridReportResult::MissingLocal:
                    reply.text =
                        "REPORT REJECTED. "
                        "RP-01 BEARING NOT RECORDED.";
                    break;

                case GridReportResult::MissingRemote:
                    reply.text =
                        "REPORT REJECTED. "
                        "AWAIT SUPPORTING INTELLIGENCE.";
                    break;

                case GridReportResult::Rejected:
                    reply.text =
                        "POSITION NOT CONFIRMED. "
                        "RECHECK YOUR BEARING PLOTS AND RESUBMIT.";
                    break;

                case GridReportResult::Accepted:
                    reply.text =
                        "COORDINATES CONFIRMED. "
                        "TRANSMITTER SOURCE LOCATED. MISSION " +
                        twoDigitNumber(missionManager.current()->number) +
                        " COMPLETE.";
                    break;

                case GridReportResult::AlreadyCompleted:
                    reply.text = missionManager.isCompleted()
                        ? "ALL ASSIGNMENTS COMPLETE. FURTHER REPORT NOT REQUIRED."
                        : "NO ACTIVE POSITION REPORT. AWAIT HQ-04 DIRECTIVE.";
                    break;
                }

                communicationsDisplay.receive(reply);

                gridReport.onHeadquartersReply(
                    currentTime,
                    result == GridReportResult::Accepted
                );

                if (result == GridReportResult::Accepted) {
                    missionManager.completeCurrentMission(currentTime);

                    applyMission(currentTime);
                }


                std::cout << "HEADQUARTERS: " << reply.text << '\n';
            }

            previousSubmitPressed = gridSubmit;


            bool gridSheetBlocking = gridReport.isOpen() /* || gridReport.visibility(currentTime) > 0.001f*/;



            bool iPressed = glfwGetKey(window, GLFW_KEY_I) == GLFW_PRESS;
            bool commaPressed = glfwGetKey(window, GLFW_KEY_COMMA) == GLFW_PRESS;
            bool periodPressed = glfwGetKey(window, GLFW_KEY_PERIOD) == GLFW_PRESS;

            if (iPressed && !previousI) {
                communicationsDisplay.toggleLog(currentTime);
            }

            if (commaPressed && !previousComma) communicationsDisplay.olderPage();
            if (periodPressed && !previousPeriod) communicationsDisplay.newerPage();

            previousI = iPressed;
            previousComma = commaPressed;
            previousPeriod = periodPressed;



            bool bearingButtonRequested = false;


            // --------------------------------------------------
            // Right-click: close, deselect, navigate back
            // --------------------------------------------------

            bool rightPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;

            if (rightPressed && !previousRightPressed) {

                bool leftPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

                bool toolDragging = selectedTool != nullptr && selectedTool->isDragging();

                bool toolRotating =
                    selectedTool != nullptr &&
                    (
                        glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_PAGE_UP) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS
                        );

                bool toolBusy = (leftPressed && (pencilStrokeActive || toolDragging)) || toolRotating;

                // Close bearing notebook.
                if (gridReport.isOpen() && (!notebookOpen || lastGridOpenedAt >= lastNotebookOpenedAt)) {

                    gridReport.toggle(currentTime);

                    std::cout << "Position report closed.\n";
                }
                else if (notebookOpen) {

                    notebookOpen = false;

                    notebookSlide.setOpen(false, currentTime);

                    std::cout << "Bearing notebook closed.\n";
                }
                else if (camera.isFocusedOn(FocusTarget::Map) && compassMode) {
                    compassMode = false;
                    compassDrag = CompassDrag::None;

                    mapDrawing.cancelArcPreview();

                    std::cout << "Drawing compass deselected.\n";
                }
                else if (camera.isFocusedOn(FocusTarget::Map) && (pencilMode || selectedTool != nullptr)) {
                    if (!toolBusy) {
                        if (pencilStrokeActive) {
                            mapDrawing.endStroke();
                            pencilStrokeActive = false;
                        }

                        rulerStrokeActive = false;
                        pencilMode = false;

                        if (selectedTool != nullptr) {
                            selectedTool->stopDrag();
                            selectedTool = nullptr;
                        }

                        std::cout << "Plotting instrument deselected.\n";
                    }
                }

                else {
                    // Right-click doesn't close game.
                    camera.goBack();
                }
            }

            previousRightPressed = rightPressed;




            // --------------------------------------------------
            // Quick navigation between equipment views
            // --------------------------------------------------

            const std::array<int, 4> viewKeys{
                GLFW_KEY_1,
                GLFW_KEY_2,
                GLFW_KEY_3,
                GLFW_KEY_4
            };

            const std::array<const char*, 4> viewObjects{
                "Monitor_Signal",
                "Monitor_Playback",
                "Monitor_Bearings",
                "Plotting_Map"
            };

            for (std::size_t i = 0; i < viewKeys.size(); ++i) {
                bool pressed = glfwGetKey(window, viewKeys[i]) == GLFW_PRESS;

                if (pressed && !previousViewKeys[i] && !notebookOpen && !gridSheetBlocking) {
                    auto centre = room.objectCentre(viewObjects[i]);

                    if (centre) {
                        FocusTarget target = i == 3 ? FocusTarget::Map : FocusTarget::Monitor;

                        if (camera.focusOn(*centre, target)) {
                            std::cout << "Switching view to: " << viewObjects[i] << '\n';
                        }
                    }
                }

                previousViewKeys[i] = pressed;
            }


            // --------------------------------------------------
            // Captured bearing notebook controls
            // --------------------------------------------------

            bool lPressed = glfwGetKey(window, GLFW_KEY_L) == GLFW_PRESS;

            bool olderPressed = glfwGetKey(window, GLFW_KEY_LEFT_BRACKET) == GLFW_PRESS;

            bool newerPressed = glfwGetKey(window, GLFW_KEY_RIGHT_BRACKET) == GLFW_PRESS;

            if (camera.isFocusedOn(FocusTarget::Map)) {
                // Open / close notebook with L.
                if (lPressed && !previousLPressed) {
                    notebookOpen = !notebookOpen;

                    notebookSlide.setOpen(notebookOpen, currentTime);

                    if (notebookOpen) {
                        lastNotebookOpenedAt = currentTime;

                        mapDrawing.endStroke();
                        pencilStrokeActive = false;
                        rulerStrokeActive = false;
                        pencilMode = false;

                        if (selectedTool != nullptr) {
                            selectedTool->stopDrag();
                        }

                        std::cout << "Bearing notebook opened.\n";
                    }
                    else {
                        std::cout << "Bearing notebook closed.\n";
                    }
                }

                if (notebookOpen) {
                    const auto& captures = intelligenceLog;

                    std::size_t maximumPage = captures.empty() ? 0 : (captures.size() - 1) / BearingNotebook::entriesPerPage;

                    bool pageChanged = false;

                    // [ moves towards older captures.
                    if (olderPressed && !previousOlderPressed &&
                        notebookPage < maximumPage) {

                        ++notebookPage;
                        pageChanged = true;
                    }

                    // ] moves towards newer captures.
                    if (newerPressed && !previousNewerPressed &&
                        notebookPage > 0) {

                        --notebookPage;
                        pageChanged = true;
                    }

                    if (pageChanged) {
                        bearingNotebook.update(captures, notebookPage);
                    }
                }
            }
            else {
                if (notebookOpen) {
                    notebookOpen = false;

                    notebookSlide.setOpen(false, currentTime);
                }
            }

            previousLPressed = lPressed;
            previousOlderPressed = olderPressed;
            previousNewerPressed = newerPressed;



            // --------------------------------------------------
            // Pencil drawing mode and editing controls
            // --------------------------------------------------

            bool pPressed = glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;

            bool controlPressed =
                glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;

            bool undoPressed = controlPressed && glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS;

            bool clearPressed = controlPressed && glfwGetKey(window, GLFW_KEY_BACKSPACE) == GLFW_PRESS;


            // --------------------------------------------------
            // Drawing compass mode
            // --------------------------------------------------

            bool compassPressed = glfwGetKey(window, GLFW_KEY_V) == GLFW_PRESS;

            bool canUseCompass =
                camera.isFocusedOn(FocusTarget::Map) &&
                !notebookOpen &&
                !gridSheetBlocking;

            if (canUseCompass && compassPressed && !previousCompassPressed && !pPressed) {

                compassMode = !compassMode;

                if (compassMode) {
                    mapDrawing.endStroke();

                    pencilStrokeActive = false;
                    rulerStrokeActive = false;
                    pencilMode = false;


                    if (selectedTool != nullptr) {
                        selectedTool->stopDrag();
                        selectedTool = nullptr;
                    }

                    std::cout
                        << "Compass mode enabled.\n"
                        << "Left-drag: position needle.\n"
                        << "Up/Down: adjust opening.\n"
                        << "Q/E: rotate.\n"
                        << "Shift+left-drag: draw arc.\n";
                }
                else {
                    compassDrag = CompassDrag::None;
                    mapDrawing.cancelArcPreview();

                    std::cout << "Compass mode disabled.\n";
                }
            }

            if (compassMode && (!canUseCompass || (pPressed && !previousPPressed))) {

                compassMode = false;
                compassDrag = CompassDrag::None;

                mapDrawing.cancelArcPreview();
            }

            if (compassMode && ((undoPressed && !previousUndoPressed) || (clearPressed && !previousClearPressed))) {

                compassDrag = CompassDrag::None;
                mapDrawing.cancelArcPreview();
            }

            previousCompassPressed = compassPressed;


            if (camera.isFocusedOn(FocusTarget::Map) && !gridSheetBlocking) {
                // P toggles moving pencil and drawing.
                if (pPressed && !previousPPressed && !notebookOpen) {
                    pencilMode = !pencilMode;

                    if (pencilMode) {
                        if (selectedTool != nullptr) {
                            selectedTool->stopDrag();
                        }

                        selectedTool = &pencilTool;

                        std::cout << "Pencil mode enabled. " << "Left-drag to draw; Ctrl+click to erase.\n";
                    }
                    else {
                        if (pencilStrokeActive) {
                            mapDrawing.endStroke();
                            pencilStrokeActive = false;
                        }

                        rulerStrokeActive = false;

                        std::cout << "Pencil mode disabled.\n";
                    }
                }

                // Undo the most recent drawing operation.
                if (undoPressed && !previousUndoPressed) {
                    mapDrawing.undo();
                    pencilStrokeActive = false;
                    rulerStrokeActive = false;

                    std::cout << "Last map edit undone.\n";
                }

                // Clear all pencil markings.
                if (clearPressed && !previousClearPressed) {
                    mapDrawing.clear();
                    pencilStrokeActive = false;

                    rulerStrokeActive = false;
                    

                    std::cout << "Map pencil markings cleared.\n";
                }
            }
            else if (pencilMode) {
                // Don't leave drawing mode enabled when exiting map focus.
                mapDrawing.endStroke();
                pencilStrokeActive = false;
                rulerStrokeActive = false;
                pencilMode = false;
            }

            previousPPressed = pPressed;
            previousUndoPressed = undoPressed;
            previousClearPressed = clearPressed;


            // --------------------------------------------------
            // Rotate and reset the selected plotting instrument
            // --------------------------------------------------

            bool homePressed = glfwGetKey(window, GLFW_KEY_HOME) == GLFW_PRESS;
            
            bool pageUpPressed = glfwGetKey(window, GLFW_KEY_PAGE_UP) == GLFW_PRESS;

            bool pageDownPressed = glfwGetKey(window, GLFW_KEY_PAGE_DOWN) == GLFW_PRESS;

            if (camera.isFocusedOn(FocusTarget::Map) && !gridSheetBlocking) {
                // Exact 90-degree rotation for ruler only.
                if (selectedTool != nullptr) {
                    if (pageUpPressed && !previousPageUpPressed) {
                        selectedTool->rotateQuarterTurn(1);
                    }

                    if (pageDownPressed && !previousPageDownPressed) {
                        selectedTool->rotateQuarterTurn(-1);
                    }
                }

                if (selectedTool != nullptr) {
                    bool fineRotation =
                        glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

                    float rotationSpeed =
                        (fineRotation ? 12.0f : 65.0f) *
                        (std::min)(deltaTime, 0.05f) *
                        pi / 180.0f;

                    // Q = anticlockwise.
                    if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
                        selectedTool->rotate(rotationSpeed);
                    }

                    // E = clockwise.
                    if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
                        selectedTool->rotate(-rotationSpeed);
                    }
                }

                // Reset on new Home key press.
                if (homePressed && !previousHomePressed) {
                    bool controlPressed =
                        glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;

                    if (controlPressed) {
                        rulerTool.resetOrientation();
                        protractorTool.resetOrientation();
                        pencilTool.resetOrientation();

                        std::cout << "All plotting tool orientations reset.\n";
                    }
                    else if (selectedTool != nullptr) {
                        selectedTool->resetOrientation();

                        std::cout << "Selected tool orientation reset.\n";
                    }
                }
            }

            // --------------------------------------------------
            // Drawing compass keyboard controls
            // --------------------------------------------------

            if (compassMode && canUseCompass && compassDrag == CompassDrag::None) {

                if (pageUpPressed && !previousPageUpPressed) {
                    compassTool.rotateQuarterTurn(1);
                }

                if (pageDownPressed && !previousPageDownPressed) {
                    compassTool.rotateQuarterTurn(-1);
                }

                bool fineAdjustment =
                    glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                    glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

                const float frameTime = (std::min)(deltaTime, 0.05f);

                const float openingSpeed = (fineAdjustment ? 8.0f : 45.0f) * frameTime;

                const float rotationSpeed = (fineAdjustment ? 12.0f : 65.0f) * frameTime * pi / 180.0f;

                if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
                    compassTool.setOpeningDegrees(compassTool.getOpeningDegrees() + openingSpeed);
                }

                if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
                    compassTool.setOpeningDegrees(compassTool.getOpeningDegrees() - openingSpeed);
                }

                if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) {
                    compassTool.setRotationRadians(compassTool.getRotationRadians() + rotationSpeed);
                }

                if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) {
                    compassTool.setRotationRadians(compassTool.getRotationRadians() - rotationSpeed);
                }

                if (homePressed && !previousHomePressed) {
                    compassTool.setRotationRadians(0.0f);
                }
            }


            previousHomePressed = homePressed;

            previousPageUpPressed = pageUpPressed;
            previousPageDownPressed = pageDownPressed;

            int frequencyBeforeInput = radio.getFrequencyKHz();

            bool tuneLeftPressed = glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS;

            bool tuneRightPressed = glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS;

            // Only allow tuning when focused on radio.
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
                // --------------------------------------------------
                // Convert mouse position into point on map
                // --------------------------------------------------

                auto mapPointUnderMouse = [&](double mouseX, double mouseY, aiVector3D& point) -> bool {
                        int windowWidth = 0;
                        int windowHeight = 0;

                        glfwGetWindowSize(
                            window,
                            &windowWidth,
                            &windowHeight
                        );

                        if (windowWidth <= 0 || windowHeight <= 0) {
                            return false;
                        }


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

                        
                        float denominator = mapDot(ray.direction, mapNormal);

                        if (std::abs(denominator) < 0.00001f) {
                            return false;
                        }

                        
                        float distance = mapDot(mapCentre - ray.origin, mapNormal) / denominator;

                        if (distance <= 0.0f) {
                            return false;
                        }

                        
                        point = ray.origin + ray.direction * distance;

                        return true;
                };



                // --------------------------------------------------
                // Position selected plotting instrument under mouse
                // --------------------------------------------------

                bool centrePressed = glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS;

                bool canPositionProtractor = selectedTool == &protractorTool && !protractorTool.isDragging();

                bool canPositionCompass = compassMode && compassDrag == CompassDrag::None;

                if (centrePressed && !previousCentrePressed && camera.isFocusedOn(FocusTarget::Map) && !notebookOpen && !gridSheetBlocking && !pencilMode && (canPositionProtractor || canPositionCompass)) {

                    double mouseX = 0.0;
                    double mouseY = 0.0;

                    glfwGetCursorPos(window, &mouseX, &mouseY);

                    aiVector3D hitOnMap;

                    if (mapPointUnderMouse(mouseX, mouseY, hitOnMap)) {
                        aiVector3D offset = hitOnMap - mapCentre;

                        float hitEast = mapDot(offset, mapEast);
                        float hitNorth = mapDot(offset, mapNorth);

                        if (std::abs(hitEast) <= mapSurface.width * 0.5f && std::abs(hitNorth) <= mapSurface.height * 0.5f) {

                            if (canPositionCompass) {
                                compassTool.setNeedlePosition(hitEast, hitNorth);

                                std::cout << "Compass needle positioned.\n";
                            }
                            else {
                                protractorTool.placeLocalPointAt(
                                    hitOnMap,
                                    0.0f,
                                    0.0f
                                );

                                std::cout << "Protractor centre positioned.\n";
                            }
                        }
                    }
                }

                previousCentrePressed = centrePressed;




                // Detect new left mouse click.
                bool mouseLeftPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;


                // --------------------------------------------------
                // Drawing compass mouse interaction
                // --------------------------------------------------

                const bool compassHandledMouse = compassMode;

                if (compassMode && camera.isFocusedOn(FocusTarget::Map) && !notebookOpen && notebookSlide.visibility(currentTime) <= 0.001f && !gridSheetBlocking) {

                    double compassMouseX = 0.0;
                    double compassMouseY = 0.0;

                    glfwGetCursorPos(
                        window,
                        &compassMouseX,
                        &compassMouseY
                    );

                    aiVector3D compassMapPoint;

                    bool hitMapPlane = mapPointUnderMouse(
                        compassMouseX,
                        compassMouseY,
                        compassMapPoint
                    );

                    bool shiftPressed =
                        glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                        glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

                    if (!mouseLeftPressed) {
                        if (compassDrag == CompassDrag::Draw) {
                            if (mapDrawing.commitArcPreview()) {
                                std::cout << "Compass arc drawn.\n";
                            }
                        }

                        compassDrag = CompassDrag::None;
                    }

                    else if (!previousMouseLeftPressed && hitMapPlane) {
                        aiVector3D offset = compassMapPoint - mapCentre;

                        float hitEast = mapDot(offset, mapEast);
                        float hitNorth = mapDot(offset, mapNorth);

                        bool insidePaper =
                            std::abs(hitEast) <= mapSurface.width * 0.5f &&
                            std::abs(hitNorth) <= mapSurface.height * 0.5f;

                        if (insidePaper) {
                            if (shiftPressed) {
                                aiVector3D needleOffset = compassMapPoint - compassTool.getNeedlePosition();

                                float deltaEast = mapDot(needleOffset, mapEast);

                                float deltaNorth = mapDot(needleOffset, mapNorth);

                                if (std::hypot(deltaEast, deltaNorth) > 0.01f) {
                                    float angle = std::atan2(deltaNorth, deltaEast);

                                    compassPreviousAngle = angle;

                                    compassUnwrappedAngle = compassTool.getRotationRadians();

                                    compassArcMinimum = compassUnwrappedAngle;
                                    compassArcMaximum = compassUnwrappedAngle;

                                    mapDrawing.cancelArcPreview();

                                    compassDrag = CompassDrag::Draw;
                                }
                            }
                            else {
                                int windowWidth = 0;
                                int windowHeight = 0;

                                glfwGetWindowSize(
                                    window,
                                    &windowWidth,
                                    &windowHeight
                                );

                                if (windowWidth > 0 && windowHeight > 0) {
                                    CameraRay ray = camera.getMouseRay(
                                        room.centre(),
                                        room.radius(),
                                        width,
                                        height,
                                        windowWidth,
                                        windowHeight,
                                        compassMouseX,
                                        compassMouseY
                                    );

                                    if (compass.pick(ray.origin, ray.direction)) {

                                        aiVector3D grabOffset = compassMapPoint - compassTool.getNeedlePosition();

                                        compassGrabEast = mapDot(grabOffset, mapEast);
                                        compassGrabNorth = mapDot(grabOffset, mapNorth);

                                        compassDrag = CompassDrag::Move;
                                    }
                                    else {
                                        PlottingTool* clickedTool = nullptr;

                                        if (rulerTool.contains(compassMapPoint)) {
                                            clickedTool = &rulerTool;
                                        }
                                        else if (protractorTool.contains(compassMapPoint)) {
                                            clickedTool = &protractorTool;
                                        }

                                        if (clickedTool != nullptr) {
                                            compassMode = false;
                                            compassDrag = CompassDrag::None;

                                            mapDrawing.cancelArcPreview();

                                            if (selectedTool != nullptr) {
                                                selectedTool->stopDrag();
                                            }

                                            selectedTool = clickedTool;

                                            selectedTool->beginDrag(compassMapPoint);

                                            if (selectedTool == &rulerTool) {
                                                std::cout << "Ruler selected.\n";
                                            }
                                            else if (selectedTool == &protractorTool) {
                                                std::cout << "Protractor selected.\n";
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                    else if (compassDrag == CompassDrag::Move && hitMapPlane) {
                        aiVector3D offset = compassMapPoint - mapCentre;

                        compassTool.setNeedlePosition(
                            mapDot(offset, mapEast) - compassGrabEast,
                            mapDot(offset, mapNorth) - compassGrabNorth
                        );
                    }

                    else if (compassDrag == CompassDrag::Draw && hitMapPlane) {
                        aiVector3D needleOffset = compassMapPoint - compassTool.getNeedlePosition();

                        float deltaEast = mapDot(needleOffset, mapEast);

                        float deltaNorth = mapDot(needleOffset, mapNorth);

                        if (std::hypot(deltaEast, deltaNorth) > 0.01f) {
                            float angle = std::atan2(deltaNorth, deltaEast);

                            float angleChange = std::remainder(angle - compassPreviousAngle, 2.0f * pi);

                            compassUnwrappedAngle += angleChange;
                            compassPreviousAngle = angle;

                            compassArcMinimum = (std::min)(compassArcMinimum, compassUnwrappedAngle);

                            compassArcMaximum = (std::max)(compassArcMaximum, compassUnwrappedAngle);

                            compassTool.setRotationRadians(compassUnwrappedAngle);

                            float sweep = compassArcMaximum - compassArcMinimum;

                            mapDrawing.previewArc(
                                compassTool.getNeedlePosition(),
                                compassTool.getRadius(),
                                compassArcMinimum,
                                sweep
                            );
                        }
                    }
                }
                else if (compassDrag != CompassDrag::None) {
                    compassDrag = CompassDrag::None;

                    mapDrawing.cancelArcPreview();
                }


                if (mouseLeftPressed && !previousMouseLeftPressed && !compassHandledMouse && !compassMode && !notebookOpen && notebookSlide.visibility(currentTime) <= 0.001f && !gridSheetBlocking) {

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

                        bool clickedCompass = false;

                        if (camera.isFocusedOn(FocusTarget::Map) && !pencilMode) {
                            clickedCompass = compass.pick(ray.origin, ray.direction).has_value();
                        }


                        // --------------------------------------------------
                        // Select a plotting instrument
                        // --------------------------------------------------

                        PlottingTool* clickedTool = nullptr;
                        aiVector3D clickedMapPoint;

                        if (camera.isFocusedOn(FocusTarget::Map) && mapPointUnderMouse(mouseX, mouseY, clickedMapPoint)) {

                            if (rulerTool.contains(clickedMapPoint)) {
                                clickedTool = &rulerTool;
                            }
                            else if (selectedTool != nullptr &&
                                selectedTool->contains(clickedMapPoint)) {

                                clickedTool = selectedTool;
                            }
                            else if (protractorTool.contains(clickedMapPoint)) {
                                clickedTool = &protractorTool;
                            }
                            else if (pencilTool.contains(clickedMapPoint)) {
                                clickedTool = &pencilTool;
                            }
                        }


                        if (clickedCompass) {
                            aiVector3D grabPoint;

                            if (mapPointUnderMouse(mouseX, mouseY, grabPoint)) {
                                if (selectedTool != nullptr) {
                                    selectedTool->stopDrag();
                                    selectedTool = nullptr;
                                }

                                mapDrawing.endStroke();
                                mapDrawing.cancelArcPreview();

                                pencilMode = false;
                                pencilStrokeActive = false;
                                rulerStrokeActive = false;

                                aiVector3D grabOffset =
                                    grabPoint - compassTool.getNeedlePosition();

                                compassGrabEast = mapDot(grabOffset, mapEast);
                                compassGrabNorth = mapDot(grabOffset, mapNorth);

                                compassMode = true;
                                compassDrag = CompassDrag::Move;

                                std::cout << "Drawing compass selected.\n";
                            }
                        }
                        else if (pencilMode && camera.isFocusedOn(FocusTarget::Map)) {
                            aiVector3D drawPoint;

                            if (mapPointUnderMouse(mouseX, mouseY, drawPoint)) {
                                bool erasing =
                                    glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                                    glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;

                                bool shiftPressed =
                                    glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                                    glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

                                rulerStrokeActive = false;

                                if (erasing) {
                                    // Ctrl + click takes priority over Shift.
                                    if (mapDrawing.eraseNearest(drawPoint)) {
                                        std::cout << "Pencil stroke erased.\n";
                                    }
                                }
                                else if (shiftPressed && rulerTool.findNearestLongEdge(drawPoint, rulerStrokeEdgeZ)) {

                                    aiVector3D snappedPoint = rulerTool.projectOntoLongEdge(drawPoint, rulerStrokeEdgeZ);

                                    pencilStrokeActive = mapDrawing.beginStroke(snappedPoint);

                                    rulerStrokeActive = pencilStrokeActive;

                                    if (rulerStrokeActive) {
                                        std::cout << "Straight-line drawing started.\n";
                                    }
                                }
                                else {
                                    aiVector3D protractorMark;

                                    if (shiftPressed && protractorTool.snapToGraduatedArc(drawPoint, protractorMark)) {

                                        if (mapDrawing.beginStroke(protractorMark)) {
                                            mapDrawing.endStroke();

                                            pencilStrokeActive = false;
                                            rulerStrokeActive = false;

                                            std::cout << "Protractor graduation marked.\n";
                                        }
                                    }
                                    else {
                                        pencilStrokeActive = mapDrawing.beginStroke(drawPoint);
                                    }
                                }
                            }
                        }
                        else if (clickedTool != nullptr) {

                            // Stop any previous dragging operation.
                            if (selectedTool != nullptr) {
                                selectedTool->stopDrag();
                            }

                            selectedTool = clickedTool;

                            if (selectedTool == &pencilTool) {
                                pencilMode = true;

                                pencilStrokeActive = false;
                                rulerStrokeActive = false;

                                std::cout << "Pencil mode enabled. Left-drag to draw.\n";
                            }
                            else {
                                selectedTool->beginDrag(clickedMapPoint);

                                if (selectedTool == &rulerTool) {
                                    std::cout << "Ruler selected. Drag to move; Q/E to rotate.\n";
                                }
                                else if (selectedTool == &protractorTool) {
                                    std::cout << "Protractor selected. Drag to move; Q/E to rotate.\n";
                                }
                            }
                        }
                        else if (selected) {
                            if (camera.isFocusedOn(FocusTarget::Map)) {
                                if (selectedTool != nullptr) {
                                    selectedTool->stopDrag();
                                }

                                selectedTool = nullptr;
                            }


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

                            bool isBearingButton =
                                name.rfind("Switch ", 0) == 0 &&
                                name.find("cap.002") != std::string::npos;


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
                                else if (isBearingButton) {
                                    bearingButtonRequested = true;

                                    std::cout << "Physical BEARING button pressed.\n";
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
                                name.find("monitor") != std::string::npos ||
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
                                isMuteButton ||
                                isBearingButton;

                            bool keepMonitorFocus =
                                (isBandwidthKnob || isPlayButton ||
                                    isRecordButton || isMuteButton ||
                                    isBearingButton) &&
                                camera.isFocusedOn(FocusTarget::Monitor);
                                camera.isFocusedOn(FocusTarget::Monitor);
  
                            bool keepRadioFocus = 
                                isRadio &&
                                !isMonitor &&
                                !isMap &&
                                camera.isFocusedOn(FocusTarget::Radio);

                            bool keepMapFocus =
                                isMap &&
                                camera.isFocusedOn(FocusTarget::Map);

                            // Only change view when clicking a different area.
                            if ((isMap || isMonitor || isRadio) && !keepMonitorFocus && !keepRadioFocus && !keepMapFocus) {

                                FocusTarget target = FocusTarget::Radio;

                                std::string anchorName;
                                bool includeNumberedVariants = false;

                                if (isMap) {
                                    target = FocusTarget::Map; 
                                    anchorName = "Plotting_Map";
                                }
                                else if (isMonitor) {
                                    target = FocusTarget::Monitor;

                                    const std::array<const char*, 3> monitorNames{
                                        "Monitor_Signal",
                                        "Monitor_Playback",
                                        "Monitor_Bearings"
                                    };

                                    float nearestDistanceSquared = 1.0e30f;

                                    for (const char* monitorName : monitorNames) {
                                        auto monitorCentre = room.objectCentre(monitorName);

                                        if (!monitorCentre) {
                                            continue;
                                        }

                                        aiVector3D difference = selected->position - *monitorCentre;

                                        float distanceSquared = mapDot(difference, difference);

                                        if (distanceSquared < nearestDistanceSquared) {
                                            nearestDistanceSquared = distanceSquared;
                                            anchorName = monitorName;
                                        }
                                    }

                                    // Fallback if no monitor centres were found.
                                    if (anchorName.empty()) {
                                        anchorName = "Monitor_Signal";
                                    }
                                }
                                else {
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

                        }
                        else {
                            if (camera.isFocusedOn(FocusTarget::Map)) {
                                if (selectedTool != nullptr) {
                                    selectedTool->stopDrag();
                                }

                                selectedTool = nullptr;
                            }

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



                // --------------------------------------------------
                // Drag ruler along the plotting map
                // --------------------------------------------------

                if (!mouseLeftPressed || !camera.isFocusedOn(FocusTarget::Map)) {

                    if (selectedTool != nullptr) {
                        selectedTool->stopDrag();
                    }
                }
                else if (selectedTool != nullptr && selectedTool->isDragging()) {

                    double mouseX = 0.0;
                    double mouseY = 0.0;

                    glfwGetCursorPos(
                        window,
                        &mouseX,
                        &mouseY
                    );

                    aiVector3D hitOnMap;

                    if (mapPointUnderMouse(mouseX, mouseY, hitOnMap)) {
                        selectedTool->dragTo(hitOnMap);
                    }
                }

                // --------------------------------------------------
                // Continue or finish the active pencil stroke
                // --------------------------------------------------


                if (!mouseLeftPressed || !camera.isFocusedOn(FocusTarget::Map)) {

                    if (pencilStrokeActive) {
                        mapDrawing.endStroke();

                        pencilStrokeActive = false;
                        rulerStrokeActive = false;
                    }
                }
                else if (pencilStrokeActive) {
                    double mouseX = 0.0;
                    double mouseY = 0.0;

                    glfwGetCursorPos(window, &mouseX, &mouseY);

                    aiVector3D hitOnMap;

                    if (mapPointUnderMouse(mouseX, mouseY, hitOnMap)) {
                        if (rulerStrokeActive) {

                            aiVector3D snappedPoint =
                                rulerTool.projectOntoLongEdge(
                                    hitOnMap,
                                    rulerStrokeEdgeZ
                                );


                            mapDrawing.setStraightStrokeEnd(snappedPoint);
                        }
                        else {

                            mapDrawing.addPoint(hitOnMap);
                        }
                    }
                }


                // --------------------------------------------------
                // Make the physical pencil follow the cursor
                // --------------------------------------------------

                if (pencilMode && !notebookOpen && camera.isFocusedOn(FocusTarget::Map)) {

                    double mouseX = 0.0;
                    double mouseY = 0.0;

                    glfwGetCursorPos(window, &mouseX, &mouseY);

                    aiVector3D hitOnMap;

                    if (mapPointUnderMouse(mouseX, mouseY, hitOnMap)) {
                        aiVector3D pencilPosition = hitOnMap;

                        if (pencilStrokeActive && rulerStrokeActive) {
                            pencilPosition =
                                rulerTool.projectOntoLongEdge(
                                    hitOnMap,
                                    rulerStrokeEdgeZ
                                );
                        }

                        pencilTool.placeLocalPointAt(
                            pencilPosition,
                            -0.088f,
                            0.0f
                        );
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

                directionFinder.update(
                    reading,
                    deltaTime,
                    static_cast<float>(currentTime)
                );

                // --------------------------------------------------
                // Capture a stable bearing
                // --------------------------------------------------

                bool bearingPressed = glfwGetKey(window, GLFW_KEY_B) == GLFW_PRESS;

                if ((bearingPressed && !previousBearingPressed) || bearingButtonRequested) {

                    const MissionDefinition* mission = missionManager.current();

                    if (mission == nullptr) {
                        std::cout << "No active assignment.\n";
                    }
                    else if (directionFinder.captureBearing(mission->number)) {

                        bearingSavedUntil = currentTime + 2.5;

                        const auto& capture = directionFinder.getLastCapture();

                        if (capture) {

                            intelligenceLog.emplace_back(*capture);

                            missionCommunications.onLocalBearingCaptured(*capture);

                            notebookPage = 0;

                            bearingNotebook.update(intelligenceLog, notebookPage);

                            std::cout
                                << "Bearing captured: " << std::fixed << std::setprecision(1)
                                << capture->bearingDegrees << " degrees clockwise from north.\n"
                                << "Transmission: " << capture->transmissionFrequencyKHz << " kHz\n"
                                << "Estimated uncertainty: +/- " << capture->uncertaintyDegrees << " degrees\n\n";
                        }
                    }
                    else {
                        std::cout << "Bearing not stable. Improve reception first.\n";
                    }
                }

                previousBearingPressed = bearingPressed;



                // --------------------------------------------------
                // Request remote direction-finding reports
                // Temp controls: H = RP-02, J = RP-03
                // --------------------------------------------------

                auto incomingMessage = missionCommunications.update(
                    deltaTime,
                    remoteBearingSystem
                );

                if (incomingMessage) {
                    communicationsDisplay.receive(*incomingMessage);
                }



                // --------------------------------------------------
                // Narrative communications
                // --------------------------------------------------

                auto narrativeMessage = narrativeController.update(
                    currentTime,
                    communicationsDisplay.canReceiveNarrative(currentTime)
                );

                if (narrativeMessage) {
                    communicationsDisplay.receive(*narrativeMessage);
                }


                // --------------------------------------------------
                // Mechanical teleprinter processing
                // --------------------------------------------------

                auto printUpdate = communicationsDisplay.updatePrinting(currentTime,
                    radioAudio.teleprinterDuration(TeleprinterSound::Routine),
                    radioAudio.teleprinterDuration(TeleprinterSound::Unregistered)
                );

                if (printUpdate.started) {
                    const bool unregistered = *printUpdate.started == CommunicationType::UnregisteredTransmission;

                    const TeleprinterSound sound = unregistered ? TeleprinterSound::Unregistered : TeleprinterSound::Routine;

                    radioAudio.playIncomingMessage(sound);

                    if (unregistered) {
                        narrativeInterferenceStartedAt = currentTime;
                    }
                }

                if (printUpdate.finished) {
                    const IncomingCommunication& message = *printUpdate.finished;

                    bool intelligenceAdded = false;

                    if (message.bearing) {
                        if (directionFinder.addRemoteBearing(*message.bearing)) {

                            intelligenceLog.emplace_back(*message.bearing);

                            intelligenceAdded = true;
                        }
                    }

                    if (message.distance) {
                        intelligenceLog.emplace_back(*message.distance);

                        intelligenceAdded = true;
                    }

                    if (intelligenceAdded) {
                        if (!notebookOpen) {
                            notebookPage = 0;
                        }

                        bearingNotebook.update(intelligenceLog, notebookPage);
                    }

                    std::cout << "Incoming: " << message.sender << " | " << message.text << '\n';
                }



				// --------------------------------------------------
                // Recording
                // --------------------------------------------------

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

                // Lower-right pilot: green when the bearing is stable.
                shader.setInt("uBearingStable", directionFinder.getReading().stable ? 1 : 0);

                // Calculate temporary narrative interference.
                const double interferenceAge = currentTime - narrativeInterferenceStartedAt;

                const double interferenceAttack = std::clamp(
                    interferenceAge / 0.15,
                    0.0,
                    1.0
                );

                const double interferenceRelease = std::clamp(
                    (narrativeInterferenceDuration - interferenceAge) /
                    (narrativeInterferenceDuration - 0.15),
                    0.0,
                    1.0
                );

                const double interferenceStrength = interferenceAttack * interferenceRelease;
                
                const int interferenceMilli = static_cast<int>(interferenceStrength * 1000.0);

                // Set up animated CRT shader.
                crtShader.use();
                crtShader.setMat4("uViewProjection", &viewProjection.a1);

                crtShader.setInt("uNarrativeInterferenceMilli", interferenceMilli);

                // Display actual frequency on signal CRT.
                crtShader.setInt(
                    "uFrequencyKHz",
                    radio.getFrequencyKHz()
                );

                // Convert signal values to integer thousandths.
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

                playbackShader.setInt(
                    "uNarrativeInterferenceMilli",
                    static_cast<int>(interferenceMilli * 0.45)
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


                // Configure lower-right bearings CRT


                bearingsShader.use();

                bearingsShader.setMat4("uViewProjection", &viewProjection.a1);

                bearingsShader.setInt("uNarrativeInterferenceMilli", static_cast<int>(interferenceMilli * 0.65));

                bearingsShader.setInt("uTimeMilli", static_cast<int>(glfwGetTime() * 1000.0));


                int savedMessageMilli = static_cast<int>(std::clamp(bearingSavedUntil - currentTime, 0.0, 2.5) * 1000.0);

                bearingsShader.setInt("uSavedMessageMilli", savedMessageMilli);


                bearingsShader.setInt("uSignalMilli", static_cast<int>(reading.strength * 1000.0f));

                const BearingReading& bearing = directionFinder.getReading();

                bearingsShader.setInt("uBearingVisible", bearing.hasSignal ? 1 : 0);

                
                bearingsShader.setInt("uBearingMilli", static_cast<int>(bearing.bearingDegrees * 1000.0f));

                bearingsShader.setInt("uBearingConfidenceMilli", static_cast<int>(bearing.confidence * 1000.0f));


                // ---------------------------------------------
                // Draw room with all three CRT shaders
                // ---------------------------------------------

                room.draw(
                    shader,
                    &crtShader,
                    &playbackShader,
                    &bearingsShader
                );

                // Render the player's graphite marks on the paper.
                pencilShader.use();

                pencilShader.setMat4(
                    "uViewProjection",
                    &viewProjection.a1
                );

                mapDrawing.draw(pencilShader);

                // Render the three independently movable instruments.
                shader.use();
                shader.setMat4("uViewProjection", &viewProjection.a1);

                rulerTool.draw(shader);
                protractorTool.draw(shader);
                pencilTool.draw(shader);
                compassTool.draw(shader);

                // Temp
                //compassTool.setOpeningDegrees(130.0f);
                //compassTool.setOpeningDegrees(60.0f);
                //compassTool.setRotationRadians(1.57079632679f);
                 
                const float notebookVisibility = notebookSlide.visibility(currentTime);

                if (notebookVisibility > 0.001f) {

                    GLint originalViewport[4] = {};

                    glGetIntegerv(GL_VIEWPORT, originalViewport);

                    const float hiddenFraction = 1.0f - notebookVisibility;

                    const int slidePixels = static_cast<int>(
                        std::round(
                            hiddenFraction *
                            static_cast<float>(originalViewport[2])
                        )
                    );

                    glViewport(
                        originalViewport[0] + slidePixels,
                        originalViewport[1],
                        originalViewport[2],
                        originalViewport[3]
                    );

                    bearingNotebook.draw(notebookShader);

                    glViewport(
                        originalViewport[0],
                        originalViewport[1],
                        originalViewport[2],
                        originalViewport[3]
                    );
                }

                communicationsDisplay.draw(
                    communicationsShader,
                    width,
                    height,
                    currentTime,
                    &gridReport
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

