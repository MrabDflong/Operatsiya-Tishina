#version 430 core

in vec2 vUV;

out vec4 FragColor;

uniform sampler2D uNotebook;

void main() {
    FragColor = vec4(
        texture(uNotebook, vUV).rgb,
        1.0
    );
}