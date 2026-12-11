
#version 430 core

in vec2 vUV;
out vec4 FragColor;

// 0 = Idle
// 1 = Recording
// 2 = Recovered
// 3 = Failed
uniform int uRecordState;

uniform int uRecordProgressMilli;
uniform int uPlaybackProgressMilli;
uniform int uPlaying;
uniform int uTimeMilli;

uniform int uNarrativeInterferenceMilli;

uniform float uWaveform[64];

const float PI = 3.14159265359;

// Same random function as crt.frag.
float randomValue(vec2 position) {
    return fract(sin(dot(position, vec2(127.1, 311.7))) * 43758.5453);
}


vec3 applyNarrativeInterference(vec3 colour, vec2 uv, float time) {
    float intensity = clamp(
        float(uNarrativeInterferenceMilli) / 1000.0,
        0.0,
        1.0
    );

    if (intensity <= 0.0) {
        return colour;
    }

    float bandPositionA = fract(time * 0.65);
    float bandPositionB = fract(time * 0.38 + 0.42);

    float bandA = 1.0 - smoothstep(
        0.015,
        0.065,
        abs(uv.y - bandPositionA)
    );

    float bandB = 1.0 - smoothstep(
        0.005,
        0.030,
        abs(uv.y - bandPositionB)
    );

    float bands = max(bandA, bandB * 0.65);

    float noise = randomValue(
        floor(uv * vec2(320.0, 180.0)) +
        floor(time * 12.0)
    );

    vec3 phosphorNoise = vec3(0.08, 0.85, 0.32);

    colour *= 1.0 - intensity * bands * 0.35;

    colour += phosphorNoise * intensity * (bands * 0.12 + noise * 0.045);

    return clamp(colour, 0.0, 1.0);
}



void main() {
    float time = float(uTimeMilli) / 1000.0;

    // ---------------------------------------------
    // CRT curvature: identical to crt.frag
    // ---------------------------------------------

    vec2 centred = vUV * 2.0 - 1.0;

    vec2 uv = vUV + centred * 0.025 * dot(centred, centred);

    // Keep the image within the curved screen.
    if (uv.x < 0.0 || uv.x > 1.0 ||
        uv.y < 0.0 || uv.y > 1.0) {
        FragColor = vec4(0.002, 0.008, 0.004, 1.0);
        return;
    }

    // ---------------------------------------------
    // Recording and playback progress
    // ---------------------------------------------

    float recordProgress = clamp(
        float(uRecordProgressMilli) / 1000.0,
        0.0,
        1.0
    );

    float playbackProgress = clamp(
        float(uPlaybackProgressMilli) / 1000.0,
        0.0,
        1.0
    );

    float progress = uPlaying == 1 ? playbackProgress : recordProgress;

    // ---------------------------------------------
    // CRT grid: same as crt.frag
    // ---------------------------------------------

    float gridX = 1.0 - smoothstep(
        0.0, 0.025,
        abs(sin(uv.x * PI * 10.0))
    );

    float gridY = 1.0 - smoothstep(
        0.0, 0.025,
        abs(sin(uv.y * PI * 8.0))
    );

    float grid = max(gridX, gridY);

    // ---------------------------------------------
    // Recorded waveform
    // ---------------------------------------------

    int sampleIndex = clamp(
        int(floor(uv.x * 64.0)),
        0,
        63
    );

    float amplitude = uWaveform[sampleIndex];

    if (uRecordState == 0) {
        amplitude = 0.015;
    }
    else if (uRecordState == 1) {
        amplitude =
            0.07 +
            0.06 * abs(sin(uv.x * 110.0 + time * 6.0));
    }

    float distanceFromTrace = abs(uv.y - 0.52);

    float wave = 1.0 - smoothstep(
        amplitude * 0.30,
        amplitude * 0.30 + 0.009,
        distanceFromTrace
    );

    float waveformBrightness = uRecordState == 0 ? 0.15 : 0.85;

    // ---------------------------------------------
    // CRT static: identical to crt.frag
    // ---------------------------------------------

    float staticNoise = randomValue(
        floor(uv * vec2(400.0, 220.0)) +
        floor(time * 15.0)
    ) - 0.5;

    // ---------------------------------------------
    // CRT scanlines: identical to crt.frag
    // ---------------------------------------------

    float scanlines = 0.90 + 0.10 * sin(uv.y * 950.0);

    // ---------------------------------------------
    // CRT vignette: identical to crt.frag
    // ---------------------------------------------

    vec2 edgePosition = uv * 2.0 - 1.0;

    float vignette = clamp(
        1.0 - dot(edgePosition, edgePosition) * 0.28,
        0.40,
        1.0
    );

    // ---------------------------------------------
    // CRT brightness and phosphor
    // ---------------------------------------------

    float brightness =
        0.012 +
        grid * 0.045 +
        wave * waveformBrightness +
        staticNoise * 0.025;

    // Identical phosphor colour to crt.frag.
    vec3 phosphor = vec3(0.08, 0.95, 0.38);

    vec3 colour =
        vec3(0.002, 0.012, 0.006) +
        phosphor *
        max(brightness, 0.0) *
        scanlines *
        vignette;

    // ---------------------------------------------
    // Recording / playback progress bar
    // ---------------------------------------------

    float insideBar =
        step(0.08, uv.x) *
        step(uv.x, 0.92) *
        step(0.075, uv.y) *
        step(uv.y, 0.125);

    // Dark green progress track.
    colour +=
        phosphor *
        0.08 *
        insideBar *
        scanlines *
        vignette;

    float filled =
        insideBar *
        step(uv.x, 0.08 + progress * 0.84);

    // Red while recording, green otherwise.
    vec3 progressColour = uRecordState == 1 ? vec3(0.75, 0.12, 0.07) : phosphor;

    colour +=
        progressColour *
        0.75 *
        filled *
        scanlines *
        vignette;

    // ---------------------------------------------
    // Moving playback cursor
    // ---------------------------------------------

    if (uPlaying == 1) {
        // Move across the full waveform width.
        float cursorX = mix(
            0.01,
            0.99,
            playbackProgress
        );

        float cursor = 1.0 - smoothstep(
            0.0,
            0.004,
            abs(uv.x - cursorX)
        );

        float cursorArea =
            step(0.20, uv.y) *
            step(uv.y, 0.85);

        colour +=
            phosphor *
            cursor *
            cursorArea *
            scanlines *
            vignette;
    }

    colour = applyNarrativeInterference(colour, uv, time);

    FragColor = vec4(
        clamp(colour, 0.0, 1.0),
        1.0
    );
}
