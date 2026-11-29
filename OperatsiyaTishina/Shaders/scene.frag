#version 430 core

in vec3 vNormal;
in vec2 vUV;

uniform vec3 uBaseColour;
uniform sampler2D uBaseTexture;
uniform int uHasTexture;

// Identify pilot light and control its status.
uniform int uPilotLight;
uniform int uPilotGreen;

out vec4 FragColor;

void main() {

    // Radio pilot light has its own status colour.
    if (uPilotLight == 1) {
        vec3 pilotColour;

        if (uPilotGreen == 1) {
            // Bright green: exact frequency alignment.
            pilotColour = vec3(0.04, 1.0, 0.12);
        } else {
            // Red: receiver is not precisely aligned.
            pilotColour = vec3(1.0, 0.025, 0.015);
        }

        FragColor = vec4(pilotColour, 1.0);
        return;
    }

    vec3 normal = normalize(vNormal);
    vec3 lightDirection = normalize(vec3(-0.3, 1.0, 0.5));

    float diffuse = max(dot(normal, lightDirection), 0.0);
    float brightness = 0.45 + diffuse * 0.55;

    // Start with the material colour.
    vec3 surfaceColour = uBaseColour;

    // Multiply by the image texture when available.
    if (uHasTexture != 0) {
        surfaceColour *= texture(uBaseTexture, vUV).rgb;
    }

    FragColor = vec4(surfaceColour * brightness, 1.0);
}
