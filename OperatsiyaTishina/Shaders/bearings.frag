
#version 430 core

in vec2 vUV;
out vec4 FragColor;

uniform int uTimeMilli;
uniform int uSignalMilli;

uniform int uNarrativeInterferenceMilli;

uniform int uBearingMilli;

uniform int uBearingConfidenceMilli;

uniform int uSavedMessageMilli;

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



int savedGlyphRow(int glyph, int row) {
    const int rows[77] = int[77](
        // B
        30, 17, 17, 30, 17, 17, 30,

        // E
        31, 16, 16, 30, 16, 16, 31,

        // A
        14, 17, 17, 31, 17, 17, 17,

        // R
        30, 17, 17, 30, 20, 18, 17,

        // I
        14, 4, 4, 4, 4, 4, 14,

        // N
        17, 25, 21, 19, 17, 17, 17,

        // G
        15, 16, 16, 23, 17, 17, 15,

        // Space
        0, 0, 0, 0, 0, 0, 0,

        // S
        15, 16, 16, 14, 1, 1, 30,

        // V
        17, 17, 17, 17, 17, 10, 4,

        // D
        30, 17, 17, 17, 17, 17, 30
    );

    return rows[glyph * 7 + row];
}


float bearingSavedText(vec2 uv) {
    const int letters[13] = int[13](
        0, 1, 2, 3, 4, 5, 6,
        7,
        8, 2, 9, 1, 10
    );

    // 13 characters, each six pixels wide including spacing.
    vec2 origin = vec2(0.246, 0.080);
    vec2 pixelSize = vec2(0.0065, 0.0105);

    vec2 local = (uv - origin) / pixelSize;

    if (local.x < 0.0 || local.x >= 78.0 || local.y < 0.0 || local.y >= 7.0) {
        return 0.0;
    }

    int pixelX = int(floor(local.x));

    int characterIndex = pixelX / 6;
    int column = pixelX % 6;

    if (column == 5) {
        return 0.0;
    }

    int row = int(floor(local.y));

    int glyph = letters[characterIndex];

    int bits = savedGlyphRow(glyph, row);

    return float((bits >> (4 - column)) & 1);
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


    FragColor = vec4(clamp(colour, 0.0, 1.0),1.0);


    // --------------------------------------------------
    // Bearing capture confirmation
    // --------------------------------------------------

    if (uSavedMessageMilli > 0) {
        float fade = smoothstep(
            0.0,
            350.0,
            float(uSavedMessageMilli)
        );


        float insidePanel =
            step(0.230, vUV.x) *
            step(vUV.x, 0.770) *
            step(0.065, vUV.y) *
            step(vUV.y, 0.170);

        vec3 panelColour = vec3(
            0.005,
            0.028,
            0.013
        );

        FragColor.rgb = mix(
            FragColor.rgb,
            panelColour,
            insidePanel * fade * 0.85
        );

        float textInk = bearingSavedText(vUV);

        vec3 messageColour = vec3(
            0.08,
            0.93,
            0.34
        );

        FragColor.rgb += messageColour * textInk * fade;

        FragColor.rgb = clamp(FragColor.rgb, 0.0, 1.0);
    }


    FragColor.rgb = applyNarrativeInterference(
        FragColor.rgb,
        uv,
        time
    );


}
