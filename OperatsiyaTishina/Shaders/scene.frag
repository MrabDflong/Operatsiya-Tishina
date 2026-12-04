#version 430 core

in vec3 vNormal;
in vec2 vUV;

uniform vec3 uBaseColour;
uniform sampler2D uBaseTexture;
uniform int uHasTexture;

// Identify pilot light and control its status.
uniform int uPilotLight;
uniform int uPilotGreen;

// Recording CRT's physical pilot light.
uniform int uPlaybackPilot;
uniform int uRecordState;
uniform int uRecordTimeMilli;

// Lower-right direction-finding pilot.
uniform int uBearingsPilot;
uniform int uBearingStable;

out vec4 FragColor;

void main() {

    // Lower-right CRT: bearing stability pilot.
    if (uBearingsPilot == 1) {
        vec3 pilotColour =
            (uBearingStable == 1)
                ? vec3(0.04, 1.0, 0.12)
                : vec3(1.0, 0.025, 0.015);

        FragColor = vec4(pilotColour, 1.0);
        return;
    }

    if (uPlaybackPilot == 1) {
        // Default: solid red when idle.
        vec3 pilotColour = vec3(1.0, 0.025, 0.015);

        if (uRecordState == 1) {
            // Recording: alternate red and black every 0.4 seconds.
            float seconds = float(uRecordTimeMilli) / 1000.0;
            float flashPhase = mod(seconds, 0.8);

            if (flashPhase < 0.4) {
                pilotColour = vec3(1.0, 0.025, 0.015);
            }
            else {
                pilotColour = vec3(0.0);
            }
        }
        else if (uRecordState == 2) {
            // Successful recording: green.
            pilotColour = vec3(0.04, 1.0, 0.12);
        }
        else if (uRecordState == 3) {
            // Poor-quality recording: amber.
            pilotColour = vec3(1.0, 0.35, 0.015);
        }

        FragColor = vec4(pilotColour, 1.0);
        return;
    }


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
