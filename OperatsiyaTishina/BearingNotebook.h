#pragma once

#include "IntelligenceCapture.h"

#include <glad/glad.h>

#include <cstddef>
#include <vector>

class Shader;

class BearingNotebook {
public:
    BearingNotebook();
    ~BearingNotebook();

    BearingNotebook(const BearingNotebook&) = delete;
    BearingNotebook& operator=(const BearingNotebook&) = delete;

    void update(const std::vector<IntelligenceCapture>& captures, std::size_t page);

    void draw(const Shader& shader) const;

    static constexpr std::size_t entriesPerPage = 8;

private:
    GLuint texture = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
};