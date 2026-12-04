
#version 430 core

in vec2 vUV;
out vec4 FragColor;

uniform int uTimeMilli;
uniform int uSignalMilli;

uniform int uBearingMilli;

uniform int uBearingConfidenceMilli;

uniform int uBearingVisible;

const float PI = 3.14159265359;
const float TWO_PI = 6.28318530718;


float randomValue(vec2 position) {
    return fract(sin(dot(position, vec2(127.1, 311.7))) * 43758.5453);
}

float distanceToSegment(vec2 point, vec2 start, vec2 end) {
    vec2 segment = end - start;

    float t = clamp(
        dot(point - start, segment) /
        dot(segment, segment),
        0.0,
        1.0
    );

    return length(point - (start + t * segment));
}

void main() {
    float time = float(uTimeMilli) / 1000.0;

    float signalStrength = clamp(
        float(uSignalMilli) / 1000.0,
        0.0,
        1.0
    );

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
    // Circular radar coordinates
    // ---------------------------------------------

    vec2 p = (uv - vec2(0.5)) * 2.0;

    p.y = -p.y;

    // Preserve the radar's aspect correction.
    p.x *= 1.15;

    float radius = length(p);

    float insideCircle = 1.0 - smoothstep(
        0.86,
        0.90,
        radius
    );

    // ---------------------------------------------
    // Concentric radar rings
    // ---------------------------------------------

    float rings = 0.0;

    for (int i = 1; i <= 4; ++i) {
        float ringRadius = float(i) * 0.205;

        float distanceToRing = abs(
            radius - ringRadius
        );

        rings += 1.0 - smoothstep(
            0.002,
            0.010,
            distanceToRing
        );
    }

    // ---------------------------------------------
    // Horizontal and vertical reference lines
    // ---------------------------------------------

    float horizontal = 1.0 - smoothstep(
        0.002,
        0.008,
        abs(p.y)
    );

    float vertical = 1.0 - smoothstep(
        0.002,
        0.008,
        abs(p.x)
    );

    float crosshair = max(horizontal, vertical);

    // ---------------------------------------------
    // Compass tick marks
    // ---------------------------------------------

    float angle = atan(p.x, p.y);

    float tickPattern = abs(
        sin(angle * 12.0)
    );

    float ticks = 1.0 - smoothstep(
        0.0,
        0.055,
        tickPattern
    );

    float tickRegion = smoothstep(0.77, 0.79, radius) * (1.0 - smoothstep(0.84, 0.86, radius));

    // ---------------------------------------------
    // Animated radar sweep
    // ---------------------------------------------

    float sweepSpeed = 0.95;

    float sweepAngle = mod(
        time * sweepSpeed,
        TWO_PI
    );

    float angleBehindSweep = mod(
        sweepAngle - angle + TWO_PI,
        TWO_PI
    );

    // Bright leading edge.
    float sweepCore = exp(
        -angleBehindSweep *
        angleBehindSweep *
        1600.0
    );

    // Fading sweep trail.
    float sweepTrail = exp(
        -angleBehindSweep * 5.0
    );

    float sweepRegion =
        insideCircle *
        smoothstep(0.025, 0.09, radius);

    // ---------------------------------------------
    // Receiver activity indicator
    // ---------------------------------------------

    float centreGlow = exp(
        -radius * radius * 180.0
    );

    float activityBrightness = 0.15 + 0.85 * signalStrength;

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
    // Radar graphics and background brightness
    // ---------------------------------------------

    float radarBrightness =
        0.012 +
        insideCircle * 0.018 +
        rings * insideCircle * 0.21 +
        crosshair * insideCircle * 0.14 +
        ticks * tickRegion * 0.32 +
        sweepCore * sweepRegion * 0.70 +
        sweepTrail * sweepRegion * 0.18 +
        centreGlow * activityBrightness * 0.70 +
        staticNoise * 0.025;


    vec3 phosphor = vec3(0.08, 0.95, 0.38);

    
    vec3 colour =
        vec3(0.002, 0.012, 0.006) +
        phosphor *
        max(radarBrightness, 0.0) *
        scanlines *
        vignette;

    // ---------------------------------------------
    // Directional transmitter indication
    // ---------------------------------------------

    if (uBearingVisible == 1) {
        float bearingDegrees = float(uBearingMilli) / 1000.0;

        float bearingRadians = radians(bearingDegrees);

        float confidence = clamp(
            float(uBearingConfidenceMilli) / 1000.0,
            0.0,
            1.0
        );

        float angularError = abs(
            atan(
                sin(angle - bearingRadians),
                cos(angle - bearingRadians)
            )
        );


        float angularWidth = mix(
            0.30,
            0.035,
            confidence
        );

        float directionPeak = exp(
            -pow(angularError / angularWidth, 2.0)
        );


        float outerReturn = exp(
            -pow((radius - 0.73) / 0.045, 2.0)
        );


        float lineRegion =
            smoothstep(0.12, 0.22, radius) *
            (1.0 - smoothstep(0.69, 0.79, radius));

        float directionLine = exp(
            -pow(
                angularError / (angularWidth * 0.60),
                2.0
            )
        ) * lineRegion;

        float indicationBrightness =
            directionPeak *
            outerReturn *
            (0.25 + confidence * 0.85) +
            directionLine *
            confidence *
            0.13;

        colour +=
            phosphor *
            indicationBrightness *
            scanlines *
            vignette *
            insideCircle;
    }

    
    // ---------------------------------------------
    // North compass label
    // ---------------------------------------------

    vec2 letterPosition = p - vec2(0.0, 0.93);


    float leftStroke = distanceToSegment(
        letterPosition,
        vec2(-0.035, -0.05),
        vec2(-0.035, 0.05)
    );


    float rightStroke = distanceToSegment(
        letterPosition,
        vec2(0.035, -0.05),
        vec2(0.035, 0.05)
    );


    float diagonalStroke = distanceToSegment(
        letterPosition,
        vec2(-0.035, 0.05),
        vec2(0.035, -0.05)
    );


    float letterDistance = min(
        leftStroke,
        min(rightStroke, diagonalStroke)
    );


    float northLabel = 1.0 - smoothstep(
        0.003,
        0.009,
        letterDistance
    );


    colour +=
        phosphor *
        northLabel *
        0.90 *
        scanlines *
        vignette;


    FragColor = vec4(
        clamp(colour, 0.0, 1.0),
        1.0
    );

}
