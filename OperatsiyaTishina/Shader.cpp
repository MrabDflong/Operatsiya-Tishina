#include "Shader.h"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
    // Read GLSL source code from a file.
    std::string readShaderFile(const std::string& path) {
        std::ifstream file(path);

        if (!file.is_open()) {
            throw std::runtime_error("Cannot open shader: " + path);
        }

        std::stringstream buffer;
        buffer << file.rdbuf();

        return buffer.str();
    }

    // Compile an individual shader.
    GLuint compileShader(GLenum type, const std::string& source) {
        GLuint shader = glCreateShader(type);
        const char* code = source.c_str();

        glShaderSource(shader, 1, &code, nullptr);
        glCompileShader(shader);

        GLint success = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

        if (!success) {
            char log[1024] = {};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);

            glDeleteShader(shader);
            throw std::runtime_error(std::string("Shader error: ") + log);
        }

        return shader;
    }
}

// Constructor: load, compile and link shaders.
Shader::Shader(const std::string& vertexPath, const std::string& fragmentPath) {
    std::string vertexSource = readShaderFile(vertexPath);
    std::string fragmentSource = readShaderFile(fragmentPath);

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

    if (program == 0) {
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        throw std::runtime_error("Failed to create shader programme.");
    }

    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    // Individual shaders are no longer needed after linking.
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success) {
        char log[1024] = {};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);

        glDeleteProgram(program);
        throw std::runtime_error(std::string("Link error: ") + log);
    }

    programID = program;
}

// Destructor: release OpenGL programme.
Shader::~Shader() {
    if (programID != 0) {
        glDeleteProgram(programID);
    }
}

// Activate shader programme.
void Shader::use() const {
    glUseProgram(programID);
}

GLint Shader::getUniformLocation(const std::string& name) const {
    const auto existing = uniformCache.find(name);

    if (existing != uniformCache.end()) {
        return existing->second;
    }

    const GLint location = glGetUniformLocation(programID, name.c_str());

    uniformCache.emplace(name, location);

    return location;
}


void Shader::setMat4(const std::string& name, const float* values) const {
    const GLint location = getUniformLocation(name);

    if (location >= 0) {
        glUniformMatrix4fv(location, 1, GL_TRUE, values);
    }
}

void Shader::setVec3(const std::string& name, float x, float y, float z) const {
    const GLint location = getUniformLocation(name);

    if (location >= 0) {
        glUniform3f(location, x, y, z);
    }
}

void Shader::setInt(const std::string& name, int value) const {
    const GLint location = getUniformLocation(name);

    if (location >= 0) {
        glUniform1i(location, value);
    }
}

