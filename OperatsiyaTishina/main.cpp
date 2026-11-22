#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

// Read a shader from an external file.
std::string readShaderFile(const std::string& path) {
    std::ifstream file(path);

    if (!file.is_open()) {
        throw std::runtime_error("Cannot open shader: " + path);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// Compile a shader and report errors.
GLuint compileShader(GLenum type, const std::string& source) {
    GLuint shader = glCreateShader(type);
    const char* code = source.c_str();

    glShaderSource(shader, 1, &code, nullptr);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        glDeleteShader(shader);
        throw std::runtime_error(std::string("Shader error: ") + log);
    }

    return shader;
}

// Combine the vertex and fragment shaders into a programme.
GLuint createShaderProgram() {
    std::string vertexSource = readShaderFile("Shaders/basic.vert");
    std::string fragmentSource = readShaderFile("Shaders/basic.frag");

    GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = 0;

    try {
        fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
    }
    catch (...) {
        glDeleteShader(vertex);
        throw;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        glDeleteProgram(program);
        throw std::runtime_error(std::string("Link error: ") + log);
    }

    return program;
}


bool inspectRoom() {
    const std::string modelPath = "../Assets/Models/ListeningRoom_Test.glb";

    std::cout << "Working directory: "
        << std::filesystem::current_path() << '\n';

    if (!std::filesystem::exists(modelPath)) {
        std::cerr << "Model file not found: " << modelPath << '\n';
        return false;
    }

    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        modelPath,
        aiProcess_Triangulate |
        aiProcess_GenSmoothNormals |
        aiProcess_JoinIdenticalVertices
    );

    if (!scene || !scene->mRootNode ||
        (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {
        std::cerr << "Assimp error: "
            << importer.GetErrorString() << '\n';
        return false;
    }

    std::cout << "Listening room loaded successfully!\n";
    std::cout << "Meshes: " << scene->mNumMeshes << '\n';
    std::cout << "Materials: " << scene->mNumMaterials << '\n';
    std::cout << "Textures: " << scene->mNumTextures << '\n';
    std::cout << "Root node: "
        << scene->mRootNode->mName.C_Str() << '\n';

    return true;
}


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
        return 1;
    }

    // Activate the OpenGL context.
    glfwMakeContextCurrent(window);

    // Load OpenGL function pointers using GLAD.
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to initialise GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // Enable depth testing for 3D rendering.
    glEnable(GL_DEPTH_TEST);

    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << '\n';

    if (!inspectRoom()) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    GLuint shaderProgram = 0;
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;

    try {
        shaderProgram = createShaderProgram();

        // Four vertices defining a rectangle.
        float vertices[] = {
            -0.6f, -0.4f, 0.0f, // Bottom-left
             0.6f, -0.4f, 0.0f, // Bottom-right
             0.6f,  0.4f, 0.0f, // Top-right
            -0.6f,  0.4f, 0.0f  // Top-left
        };

        // Two triangles using the vertices above.
        unsigned int indices[] = {
            0, 1, 2,
            2, 3, 0
        };

        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glGenBuffers(1, &EBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(vertices),
            vertices, GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices),
            indices, GL_STATIC_DRAW);

        // Position attribute: three floats per vertex.
        glVertexAttribPointer( 0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*) 0 );
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);

        // Enable vertical synchronisation.
        glfwSwapInterval(1);

        // Main game loop.
        while (!glfwWindowShouldClose(window)) {
            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
                glfwSetWindowShouldClose(window, true);
            }

            // Handle window resizing.
            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            glViewport(0, 0, width, height);

            // Clear screen.
            glClearColor(0.03f, 0.04f, 0.03f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            glUseProgram(shaderProgram);
            glBindVertexArray(VAO);
            glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, nullptr);

            glfwSwapBuffers(window);
            glfwPollEvents();
        }
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
    }

    glDeleteBuffers(1, &EBO);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO);
    glDeleteProgram(shaderProgram);

    // Clean up.
    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
