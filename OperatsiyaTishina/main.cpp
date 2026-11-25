#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <assimp/matrix4x4.h>
#include <assimp/vector3.h>

#include "Shader.h"
#include "Model.h"
#include "Camera.h"
#include "Radio.h"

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

        Model room("../Assets/Models/ListeningRoom_UVFixed.glb");

        std::cout << "Room loaded successfully.\n";
        std::cout << "Drawable meshes: " << room.meshCount() << '\n';

        // Create camera controller.
        Camera camera;
        Radio radio;

        // Track key presses to avoid repeated tuning every frame.
        bool previousLeftPressed = false;
        bool previousRightPressed = false;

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

        //bool previousLeftPressed = false;

        double previousTime = glfwGetTime();

        while (!glfwWindowShouldClose(window)) {
            double currentTime = glfwGetTime();
            float deltaTime = static_cast<float>(currentTime - previousTime);

            previousTime = currentTime;

            // Update camera movement, rotation and input.
            camera.update(window, deltaTime);

            // Read tuning keys.
            bool leftPressed = glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS;

            bool rightPressed = glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS;

            // Only allow tuning when focused on the radio.
            if (camera.isFocusedOn(FocusTarget::Radio)) {
                int previousFrequency = radio.getFrequencyKHz();

                if (leftPressed && !previousLeftPressed) {
                    radio.tune(-1);
                }

                if (rightPressed && !previousRightPressed) {
                    radio.tune(1);
                }

                // Print only when frequency actually changes.
                if (radio.getFrequencyKHz() != previousFrequency) {
                    std::cout << "Radio frequency: "
                        << std::fixed << std::setprecision(3)
                        << radio.getFrequencyKHz() / 1000.0
                        << " MHz\n";
                }
            }

            previousLeftPressed = leftPressed;
            previousRightPressed = rightPressed;


            int width, height;
            glfwGetFramebufferSize(window, &width, &height);

            if (width > 0 && height > 0) {
                // Detect a new left mouse click.
                bool leftPressed = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;

                if (leftPressed && !previousLeftPressed) {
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
                                name.find("Modular") != std::string::npos;

                            if (isMap || isMonitor || isRadio) {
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
                                    if (camera.focusOn(*anchor, target)) {
                                        std::cout << "Focusing on: " << anchorName << '\n';
                                    }
                                }
                                else {
                                    std::cout << "No focus anchor found: " << anchorName << '\n';
                                }
                            }

                        } else {
                            std::cout << "Clicked: nothing\n";
                        }
                    }
                }

                previousLeftPressed = leftPressed;

                glViewport(0, 0, width, height);


                glClearColor(0.03f, 0.04f, 0.03f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                aiMatrix4x4 viewProjection = camera.getViewProjection(
                    room.centre(),
                    room.radius(),
                    width,
                    height
                );

                shader.use();
                shader.setMat4("uViewProjection", &viewProjection.a1);

                room.draw(shader);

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

