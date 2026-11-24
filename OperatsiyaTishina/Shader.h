#pragma once

#include <glad/glad.h>
#include <string>

class Shader {
public:
    Shader(const std::string& vertexPath, const std::string& fragmentPath);
    ~Shader();

    // Prevent accidental copying of OpenGL resources.
    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;

    // Activate this shader programme.
    void use() const;

    void setMat4(const std::string& name, const float* values) const;
    void setVec3(const std::string& name, float x, float y, float z) const;
    void setInt(const std::string& name, int value) const;

private:
    GLuint programID = 0;
};
