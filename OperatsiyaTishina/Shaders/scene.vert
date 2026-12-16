#version 430 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;

uniform mat4 uViewProjection;
uniform mat4 uMeshTransform;

out vec3 vNormal;
out vec2 vUV;
out vec3 vWorldPosition;

void main() {
    vNormal = mat3(uMeshTransform) * aNormal;
    vUV = aUV;

    vec4 worldPosition = uMeshTransform * vec4(aPosition, 1.0);

    vWorldPosition = worldPosition.xyz;

    gl_Position = uViewProjection * worldPosition;



}
