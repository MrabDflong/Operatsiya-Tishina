#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <assimp/matrix4x4.h>
#include <assimp/vector3.h>

#include "Shader.h"
#include "Model.h"

#include <algorithm>
#include <cmath>
#include <iostream>




namespace {

    void scrollCallback(GLFWwindow* window, double xOffset, double yOffset) {
        float* zoom = static_cast<float*>(glfwGetWindowUserPointer(window));

        if (zoom != nullptr) {
            *zoom -= static_cast<float>(yOffset) * 0.1f;
            *zoom = std::clamp(*zoom, 0.3f, 3.0f);
        }
    }

    float dot(const aiVector3D& a, const aiVector3D& b) {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    aiMatrix4x4 makeViewProjection(
        const aiVector3D& centre,
        float radius,
        int width,
        int height,
        float orbitAngle,
        float pitchAngle,
        float zoom

    ) {

        // Perspective projection.
        constexpr float pi = 3.14159265359f;
        const float fov = 55.0f * pi / 180.0f;
        const float aspect = static_cast<float>(width) / height;
        const float f = 1.0f / std::tan(fov * 0.5f);

        const float nearPlane = 0.1f;
        const float farPlane = std::max(100.0f, radius * 10.0f);

        aiMatrix4x4 projection(
            f / aspect, 0, 0, 0,
            0, f, 0, 0,
            0, 0, -(farPlane + nearPlane) / (farPlane - nearPlane),
            -(2.0f * farPlane * nearPlane) / (farPlane - nearPlane),
            0, 0, -1, 0
        );

        // Place camera outside the room, looking at its centre.
        float distance = std::max(radius * 1.9f, 2.0f) * zoom;

        aiVector3D eye(
            centre.x + std::sin(orbitAngle) * std::cos(pitchAngle) * distance,
            centre.y + std::sin(pitchAngle) * distance,
            centre.z + std::cos(orbitAngle) * std::cos(pitchAngle) * distance
        );

        aiVector3D forward = centre - eye;
        forward.Normalize();

        aiVector3D right = forward ^ aiVector3D(0.0f, 1.0f, 0.0f);
        right.Normalize();

        aiVector3D up = right ^ forward;
        up.Normalize();

        aiMatrix4x4 view(
            right.x, right.y, right.z, -dot(right, eye),
            up.x, up.y, up.z, -dot(up, eye),
            -forward.x, -forward.y, -forward.z, dot(forward, eye),
            0, 0, 0, 1
        );

        return projection * view;
    }
}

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

        float orbitAngle = 0.0f;
        float pitchAngle = 0.25f;
        float zoom = 1.0f;

        // Connect the scroll callback to our zoom variable.
        glfwSetWindowUserPointer(window, &zoom);
        glfwSetScrollCallback(window, scrollCallback);

        double previousTime = glfwGetTime();

        while (!glfwWindowShouldClose(window)) {
            double currentTime = glfwGetTime();
            float deltaTime = static_cast<float>(currentTime - previousTime);

            previousTime = currentTime;

            // Rotate the camera around the room.
            if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS) {
                orbitAngle -= deltaTime;
            }

            if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS) {
                orbitAngle += deltaTime;
            }

            if (glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS) {
                pitchAngle += deltaTime;
            }

            if (glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS) {
                pitchAngle -= deltaTime;
            }

            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                glfwSetWindowShouldClose(window, true);
            }

            pitchAngle = std::clamp(pitchAngle, -1.5f, 1.5f);

            int width, height;
            glfwGetFramebufferSize(window, &width, &height);

            if (width > 0 && height > 0) {
                glViewport(0, 0, width, height);

                glClearColor(0.03f, 0.04f, 0.03f, 1.0f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                aiMatrix4x4 viewProjection = makeViewProjection(
                    room.centre(),
                    room.radius(),
                    width,
                    height,
                    orbitAngle,
                    pitchAngle,
                    zoom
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

    glfwDestroyWindow(window);
    glfwTerminate();

    return result;
}

