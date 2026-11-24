#pragma once

#include <glad/glad.h>
#include <assimp/scene.h>

// Decode an Assimp embedded image and create an OpenGL texture.
GLuint loadEmbeddedTexture(const aiTexture& texture);
