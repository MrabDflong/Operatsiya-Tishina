#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <iostream>

int main() {
    // Initialise GLFW.
    if (!glfwInit()) {
        std::cerr << "Failed to initialise GLFW.\n";
        return -1;
    }

    // Request OpenGL 4.3 Core Profile.
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Create the application window.
    GLFWwindow* window = glfwCreateWindow(
        1280,
        720,
        "Operatsiya Tishina",
        nullptr,
        nullptr
    );

    if (!window) {
        std::cerr << "Failed to create GLFW window.\n";
        glfwTerminate();
        return -1;
    }

    // Activate the OpenGL context.
    glfwMakeContextCurrent(window);

    // Load OpenGL function pointers using GLAD.
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialise GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << '\n';

    // Enable vertical synchronisation.
    glfwSwapInterval(1);

    // Main game loop.
    while (!glfwWindowShouldClose(window)) {
        // Handle window resizing.
        int width, height;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);

        // Clear screen.
        glClearColor(0.03f, 0.04f, 0.03f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Display frame.
        glfwSwapBuffers(window);

        // Process input and window events.
        glfwPollEvents();

        // Close when Escape is pressed.
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, true);
        }
    }

    // Clean up.
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
