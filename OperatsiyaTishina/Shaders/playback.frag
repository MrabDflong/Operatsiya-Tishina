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


uniform float uWaveform[64];

void main() {
    vec2 uv = vUV;

    float time = float(uTimeMilli) / 1000.0;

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
    // CRT background and grid
    // ---------------------------------------------

    vec3 colour = vec3(0.004, 0.014, 0.008);

    vec2 gridPos = fract(uv * vec2(16.0, 10.0));

    vec2 gridDistance = min(gridPos, vec2(1.0) - gridPos);

    float gridX = 1.0 - smoothstep(
        0.0,
        0.025,
        gridDistance.x
    );

    float gridY = 1.0 - smoothstep(
        0.0,
        0.025,
        gridDistance.y
    );

    float grid = max(gridX, gridY);

    colour += vec3(0.010, 0.055, 0.025) * grid;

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
        // Animated placeholder during recording.
        amplitude = 0.07 + 0.06 * abs(sin(uv.x * 110.0 + time * 6.0));
    }

    float distanceFromCentre = abs(uv.y - 0.52);

    float wave = 1.0 - smoothstep(
        amplitude * 0.30,
        amplitude * 0.30 + 0.009,
        distanceFromCentre
    );

    float waveformBrightness = uRecordState == 0 ? 0.15 : 0.85;

    colour +=
        vec3(0.06, 0.85, 0.23) *
        wave *
        waveformBrightness;

    // ---------------------------------------------
    // Recording / playback progress bar
    // ---------------------------------------------

    float insideBar =
        step(0.08, uv.x) *
        step(uv.x, 0.92) *
        step(0.075, uv.y) *
        step(uv.y, 0.125);

    // Background of the progress track.
    colour += vec3(0.02, 0.11, 0.05) * insideBar;

    float filled =
        insideBar *
        step(uv.x, 0.08 + progress * 0.84);

    vec3 progressColour =
        uRecordState == 1
            ? vec3(0.75, 0.12, 0.07)
            : vec3(0.10, 0.75, 0.28);

    colour += progressColour * filled;

    // ---------------------------------------------
    // Moving playback cursor
    // ---------------------------------------------

    // Moving playback cursor.
    if (uPlaying == 1) {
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
            vec3(0.20, 0.90, 0.40) *
            cursor *
            cursorArea;
    }


    // Scanlines.
    float scanlines = 0.94 + 0.06 * sin(uv.y * 900.0);

    colour *= scanlines;

    FragColor = vec4(
        clamp(colour, 0.0, 1.0),
        1.0
    );
}
