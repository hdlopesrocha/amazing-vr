#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(set = 1, binding = 0) uniform sampler2D uPattern;
layout(location = 0) in vec2 vUv;
layout(location = 1) in vec3 vWorld;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PC {
    vec4 p; // x = layer id, y = brightness, z = time, w = unused
} pc;

void main() {
    float aB = bandBass(), aM = bandMid(), aH = bandHigh(), aLv = bandLevel(), aBt = bandBeat();
    // Bass scrolls the pattern and thickens the 1-bit mask; high adds a fast weave ripple.
    vec2 uv = vUv + vec2(0.30 * aLv + 0.16 * aM + 0.04 * sin(vUv.y * 26.0 + pc.p.z * 5.0) * aH, 0.0);
    // Pattern-brush data: RGB = XYZ (three colour coordinates, channels are data not colour).
    vec3 data = texture(uPattern, uv).rgb;
    data = pow(data, vec3(1.15));
    float m = max(data.r, max(data.g, data.b));
    // 1-bit masked alpha derived from max(R,G,B), threshold animated by beat and audio bands.
    float threshold = 0.22 + 0.03 * sin(pc.p.z * (1.7 + 1.6 * aH) + pc.p.x * 1.3)
                    - 0.065 * aB + 0.045 * aH;
    if (m < threshold) discard;

    // Automatic Color Story remapping: channel data selects palette positions.
    vec3 w3 = data * data;
    vec3 c = pal(0.05) * w3.r + pal(0.34) * w3.g + pal(0.64) * w3.b;
    float w = w3.r + w3.g + w3.b;
    c /= max(w, 0.22);
    // Keep the hue pure and luminous for additive composition.
    c = mix(c, pal(0.94), smoothstep(0.84, 1.0, m) * 0.20);
    float weave = 0.80 + 0.20 * sin(vUv.y * 9.0 + pc.p.z * (2.0 + 2.2 * aH) + pc.p.x * 2.1 + 3.0 * aM);
    c *= (0.50 + 0.95 * m) * weave;
    c *= pc.p.y * (0.92 + 0.26 * u.fx.z + 0.16 * u.energies.w) * (0.92 + 0.14 * aM + 0.08 * aLv + 0.05 * aBt);
    c *= 1.0 + vec3(0.06, 0.02, 0.10) * aH;
    c += pal(0.95) * smoothstep(0.90, 1.0, m) * (0.18 + 0.16 * aH + 0.10 * aB) * pc.p.y;
    outColor = vec4(max(c, 0.0), 1.0);
}
