#version 430 core

in vec3 vNormal;
in vec2 vUV;
in vec3 vWorldPosition;

uniform vec3 uDeskLightPosition;

uniform vec3 uLampLightPosition;
uniform int uLampLightEnabled;


uniform vec3 uCRTLightPosition;
uniform int uCRTLightEnabled;


uniform int uLampBulb;

uniform int uWindowGlass;
uniform int uExterior;

uniform vec3 uCameraPosition;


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

    if (uExterior == 1) {

        vec3 exteriorColour =
            texture(uBaseTexture, vUV).rgb;

        FragColor = vec4(exteriorColour, 1.0);

        return;
    }


    // Transparent window glass.
    if (uWindowGlass == 1) {

        vec4 glassColour = texture(uBaseTexture, vUV);

        vec3 glassNormal = normalize(vNormal);

        vec3 viewDirection = normalize(uCameraPosition - vWorldPosition);

        if (dot(glassNormal, viewDirection) < 0.0) {
            glassNormal = -glassNormal;
        }

        vec3 reflectionDirection = reflect(-viewDirection, glassNormal);

        vec3 mapLampDirection = normalize(uDeskLightPosition - vWorldPosition);

        float mapReflection = pow(max(dot(reflectionDirection, mapLampDirection), 0.0), 72.0);

        float deskReflection = 0.0;

        if (uLampLightEnabled == 1) {

            vec3 lampDirection = normalize(uLampLightPosition - vWorldPosition);

            deskReflection = pow(max(dot(reflectionDirection, lampDirection), 0.0), 72.0);
        }

        float reflectionAlpha = clamp(
            (mapReflection + deskReflection) * 0.18,
            0.0,
            0.22
        );

        vec3 reflectionColour = vec3(1.0, 0.88, 0.70);

        float combinedAlpha = reflectionAlpha + glassColour.a * (1.0 - reflectionAlpha);

        vec3 combinedColour = (
            reflectionColour * reflectionAlpha +
            glassColour.rgb * glassColour.a *
            (1.0 - reflectionAlpha)
        ) / max(combinedAlpha, 0.0001);

        FragColor = vec4(combinedColour, combinedAlpha);

        return;
    }

    if (uLampBulb == 1) {
        FragColor = vec4(1.0, 0.96, 0.85, 1.0);
        return;
    }

    // Lower-right CRT: bearing stability pilot.
    if (uBearingsPilot == 1) {
        vec3 pilotColour = (uBearingStable == 1) ? vec3(0.04, 1.0, 0.12) : vec3(1.0, 0.025, 0.015);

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

    vec3 ambientLight = vec3(0.18, 0.20, 0.22);

    vec3 lightDirection = normalize(vec3(-0.3, 1.0, 0.5));

    float diffuse = max(dot(normal, lightDirection), 0.0);

    vec3 directionalLight = vec3(0.25, 0.24, 0.22) * diffuse;

    vec3 toDeskLight = uDeskLightPosition - vWorldPosition;

    float lightDistance = length(toDeskLight);

    vec3 deskLightDirection = toDeskLight / max(lightDistance, 0.001);

    float deskDiffuse = max(dot(normal, deskLightDirection), 0.0);

    float attenuation =
        1.0 / (
            1.0 +
            1.5 * lightDistance +
            3.0 * lightDistance * lightDistance
        );

    vec3 deskLight =
        vec3(1.0, 0.88, 0.68) *
        deskDiffuse *
        attenuation *
        3.5;

    // --------------------------------------------------
    // Physical desk lamp
    // --------------------------------------------------

    vec3 lampLight = vec3(0.0);

    if (uLampLightEnabled == 1) {

        vec3 toLamp = uLampLightPosition - vWorldPosition;

        float lampDistance = length(toLamp);

        vec3 lampDirection = toLamp / max(lampDistance, 0.001);

        float lampDiffuse = max(dot(normal, lampDirection), 0.0);

        float lampAttenuation =
            1.0 / (
                1.0 +
                2.0 * lampDistance +
                4.0 * lampDistance * lampDistance
            );

        lampLight =
            vec3(1.0, 0.81, 0.55) *
            lampDiffuse *
            lampAttenuation *
            2.2;
    }


    // --------------------------------------------------
    // CRT phosphor illumination
    // --------------------------------------------------

    vec3 crtLight = vec3(0.0);

    if (uCRTLightEnabled == 1) {

        vec3 toCRT = uCRTLightPosition - vWorldPosition;

        float crtDistance = length(toCRT);

        vec3 crtDirection = toCRT / max(crtDistance, 0.001);

        float crtDiffuse = max(dot(normal, crtDirection), 0.0);

        float crtAttenuation =
            1.0 / (
                1.0 +
                4.0 * crtDistance +
                12.0 * crtDistance * crtDistance
            );

        crtLight =
            vec3(0.15, 1.0, 0.40) *
            crtDiffuse *
            crtAttenuation *
            0.45;
    }

    vec3 lighting =
        ambientLight +
        directionalLight +
        deskLight +
        lampLight +
        crtLight;

    vec3 surfaceColour = uBaseColour;

    if (uHasTexture != 0) {
        surfaceColour *= texture(uBaseTexture, vUV).rgb;
    }

    FragColor = vec4(clamp(surfaceColour * lighting, 0.0, 1.0), 1.0);
}
