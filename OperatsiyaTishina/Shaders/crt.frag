#version 430 core

in vec2 vUV;

out vec4 FragColor;

// Values supplied by C++ radio simulation.
uniform int uSignalMilli;
uniform int uClarityMilli;
uniform int uFineLockMilli;
uniform int uContentMilli;
uniform int uGainMilli;
uniform int uTimeMilli;

uniform int uNarrativeInterferenceMilli;

uniform int uFrequencyKHz;

const float PI = 3.14159265359;

// Deterministic pseudo-random value from a 2D position.
float randomValue(vec2 position) {
    return fract(sin(dot(position, vec2(127.1, 311.7))) * 43758.5453);
}


// Draw an illuminated CRT segment between two points.
float readoutLine(vec2 p, vec2 a, vec2 b, float thickness) {
    vec2 ab = b - a;

    float t = clamp(
        dot(p - a, ab) / dot(ab, ab),
        0.0,
        1.0
    );

    float distanceToLine = length(p - (a + ab * t));

    return 1.0 - smoothstep(
        thickness,
        thickness + 0.035,
        distanceToLine
    );
}

// Seven-segment numeral, local coordinates from 0 to 1.
float readoutDigit(vec2 p, int digit) {
    if (p.x < -0.15 || p.x > 1.15 ||
        p.y < -0.15 || p.y > 1.15) {
        return 0.0;
    }

    // Segment bits: top, upper-right, lower-right,
    // bottom, lower-left, upper-left, middle.
    const int masks[10] = int[10](
        63, 6, 91, 79, 102,
        109, 125, 7, 127, 111
    );

    int mask = masks[clamp(digit, 0, 9)];

    float ink = 0.0;

    if ((mask & 1) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.16, 0.90), vec2(0.84, 0.90), 0.075
        ));
    }

    if ((mask & 2) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.85, 0.85), vec2(0.85, 0.53), 0.075
        ));
    }

    if ((mask & 4) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.85, 0.47), vec2(0.85, 0.15), 0.075
        ));
    }

    if ((mask & 8) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.16, 0.10), vec2(0.84, 0.10), 0.075
        ));
    }

    if ((mask & 16) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.15, 0.47), vec2(0.15, 0.15), 0.075
        ));
    }

    if ((mask & 32) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.15, 0.85), vec2(0.15, 0.53), 0.075
        ));
    }

    if ((mask & 64) != 0) {
        ink = max(ink, readoutLine(
            p, vec2(0.16, 0.50), vec2(0.84, 0.50), 0.075
        ));
    }

    return ink;
}

// Simple stroke lettering for M, H and Z.
// 0 = M, 1 = H, 2 = Z.
float readoutLetter(vec2 p, int letter) {
    if (p.x < -0.15 || p.x > 1.15 ||
        p.y < -0.15 || p.y > 1.15) {
        return 0.0;
    }

    float ink = 0.0;

    if (letter == 0) {
        // M
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.12), vec2(0.12, 0.88), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.88), vec2(0.50, 0.52), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.50, 0.52), vec2(0.88, 0.88), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.88, 0.88), vec2(0.88, 0.12), 0.075
        ));
    }
    else if (letter == 1) {
        // H
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.12), vec2(0.12, 0.88), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.88, 0.12), vec2(0.88, 0.88), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.50), vec2(0.88, 0.50), 0.075
        ));
    }
    else {
        // Z
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.88), vec2(0.88, 0.88), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.88, 0.88), vec2(0.12, 0.12), 0.075
        ));
        ink = max(ink, readoutLine(
            p, vec2(0.12, 0.12), vec2(0.88, 0.12), 0.075
        ));
    }

    return ink;
}


float frequencyReadout(vec2 uv, int frequencyKHz) {
    // Only calculate characters in screen region.
    if (uv.x < 0.025 || uv.x > 0.395 || uv.y < 0.880 || uv.y > 0.970) {
        return 0.0;
    }

    int khz = clamp(frequencyKHz, 0, 99999);

    int wholeMHz = khz / 1000;
    int fraction = khz % 1000;

    vec2 digitSize = vec2(0.028, 0.060);

    float ink = 0.0;

    ink = max(ink, readoutDigit(
        (uv - vec2(0.040, 0.893)) / digitSize,
        wholeMHz / 10
    ));

    ink = max(ink, readoutDigit(
        (uv - vec2(0.076, 0.893)) / digitSize,
        wholeMHz % 10
    ));

    // Decimal point.
    ink = max(ink,
        1.0 - smoothstep(
            0.0020,
            0.0035,
            length(uv - vec2(0.121, 0.900))
        )
    );

    ink = max(ink, readoutDigit(
        (uv - vec2(0.138, 0.893)) / digitSize,
        fraction / 100
    ));

    ink = max(ink, readoutDigit(
        (uv - vec2(0.174, 0.893)) / digitSize,
        (fraction / 10) % 10
    ));

    ink = max(ink, readoutDigit(
        (uv - vec2(0.210, 0.893)) / digitSize,
        fraction % 10
    ));

    // MHZ unit lettering.
    vec2 letterSize = vec2(0.026, 0.052);

    ink = max(ink, readoutLetter(
        (uv - vec2(0.278, 0.897)) / letterSize, 0
    ));

    ink = max(ink, readoutLetter(
        (uv - vec2(0.312, 0.897)) / letterSize, 1
    ));

    ink = max(ink, readoutLetter(
        (uv - vec2(0.346, 0.897)) / letterSize, 2
    ));

    return ink;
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
    float strength = clamp(float(uSignalMilli) / 1000.0, 0.0, 1.0);

    float clarity = clamp(float(uClarityMilli) / 1000.0, 0.0, 1.0);

    float fineLock = clamp(float(uFineLockMilli) / 1000.0, 0.0, 1.0);

    // How much of transmission survives bandwidth filtering.
    float contentRetention = clamp(float(uContentMilli) / 1000.0, 0.0, 1.0);

    float time = float(uTimeMilli) / 1000.0;

    float gain = clamp(float(uGainMilli) / 1000.0, 0.0, 2.0);

    // Slight CRT-style curvature.
    vec2 centred = vUV * 2.0 - 1.0;

    vec2 uv = vUV + centred * 0.025 * dot(centred, centred);

    // Keep the image within the curved screen.
    if (uv.x < 0.0 || uv.x > 1.0 ||
        uv.y < 0.0 || uv.y > 1.0) {
        FragColor = vec4(0.002, 0.008, 0.004, 1.0);
        return;
    }

    // Main transmission waveform.
    // Broad waveform component survives narrow filtering.
    float lowFrequency = sin(uv.x * 36.0 - time * 3.0) * 0.65;

    // Narrow filtering progressively removes finer details.
    float middleFrequency =
        sin(uv.x * 112.0 + time * 6.0) *
        0.25 * contentRetention;

    float highFrequency =
        sin(uv.x * 210.0 - time * 2.0) *
        0.10 * contentRetention * contentRetention;

    float carrier = lowFrequency + middleFrequency + highFrequency;

    // Changing electrical interference.
    float noise = randomValue(vec2(
        floor(uv.x * 500.0),
        floor(time * 28.0)
    )) * 2.0 - 1.0;

    // Noise is more visible when clarity is low.
    // Fine mistuning matters when a signal is detectable.
    float detectableSignal = smoothstep(0.08, 0.25, strength);

    float detuning = (1.0 - fineLock) * detectableSignal;

    // Add extra noise when the receiver is slightly mistuned.
    float interference =
        noise *
        (
            0.025 +
            (1.0 - clarity) * 0.17 +
            detuning * 0.070
        ) *
        gain;

    // Mistuning introduces moving distortion.
    float frequencyDrift = (
            sin(uv.x * 27.0 + time * 11.0) * 0.024 +
            sin(uv.x * 89.0 - time * 17.0) * 0.018
        ) * detuning * gain;

    // The simulated signal determines waveform amplitude.
    float waveformY =
        0.5 +
        carrier * strength * gain * 0.20 +
        interference +
        frequencyDrift;

    // Distance from current pixel to waveform.
    float distanceToTrace = abs(uv.y - waveformY);

    // Bright, thin phosphor trace.
    float core = 1.0 - smoothstep(0.0, 0.0045, distanceToTrace);

    // Softer glow surrounding trace.
    float glow = exp(-distanceToTrace * 70.0);

    // Amount of useful information removed by filtering.
    float informationLoss = (1.0 - contentRetention) * detectableSignal;

    // Divide the waveform into short sections.
    float section = floor(uv.x * 36.0);

    // Some sections become faint when content is missing.
    float missingSection = step(
        0.52,
        randomValue(vec2(section, floor(time * 2.0)))
    );

    // Preserve the normal trace when information is complete.
    float traceVisibility = clamp(
        1.0 - informationLoss * missingSection * 1.85,
        0.10,
        1.0
    );

    // Dim oscilloscope-style measurement grid.
    float gridX = 1.0 - smoothstep(
        0.0, 0.025,
        abs(sin(uv.x * PI * 10.0))
    );

    float gridY = 1.0 - smoothstep(
        0.0, 0.025,
        abs(sin(uv.y * PI * 8.0))
    );

    float grid = max(gridX, gridY);

    // Animated background static.
    float staticNoise = randomValue(
        floor(uv * vec2(400.0, 220.0)) +
        floor(time * 15.0)
    ) - 0.5;

    // Horizontal CRT scanlines.
    float scanlines = 0.90 + 0.10 * sin(uv.y * 950.0);

    // Screen edges appear slightly darker.
    vec2 edgePosition = uv * 2.0 - 1.0;

    float vignette = clamp(
        1.0 - dot(edgePosition, edgePosition) * 0.28,
        0.40,
        1.0
    );

    float brightness =
        0.012 +
        grid * 0.045 +
        core *
            (0.05 + strength * gain * 0.85) *
            traceVisibility +
        glow *
            (0.04 + strength * gain * 0.14) *
            traceVisibility +
        staticNoise * 0.025 * gain;

    vec3 phosphor = vec3(0.08, 0.95, 0.38);

    vec3 colour =
        vec3(0.002, 0.012, 0.006) +
        phosphor *
        max(brightness, 0.0) *
        scanlines *
        vignette;


    float frequencyInk = frequencyReadout(
        vec2(uv.x, 1.0 - uv.y),
        uFrequencyKHz
    );

    colour +=
        vec3(0.08, 1.0, 0.38) *
        frequencyInk *
        scanlines *
        vignette;


    colour = applyNarrativeInterference(colour, uv, time);

    FragColor = vec4(clamp(colour, 0.0, 1.0), 1.0);
}
