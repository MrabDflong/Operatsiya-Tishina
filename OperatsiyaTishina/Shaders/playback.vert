#version 430 core

layout(location = 0) in vec3 aPosition;
layout(location = 2) in vec2 aUV;

uniform mat4 uViewProjection;
uniform mat4 uMeshTransform;

out vec2 vUV;

void main() {
    vUV = aUV;

    gl_Position =
        uViewProjection *
        uMeshTransform *
        vec4(aPosition, 1.0);
}
