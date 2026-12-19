#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec4 vColor;
layout(location = 1) in vec2 vUv;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PC {
    vec4 p; // x = mode (0 soft line, 1 radial blossom), y = intensity, z/w unused
} pc;

void main() {
    float edge;
    if (pc.p.x < 0.5) {
        // Soft glowing branch: vUv.x spans -1..1 across the ribbon width.
        edge = pow(max(0.0, 1.0 - abs(vUv.x)), 1.5);
    } else {
        // Radial blossom: vUv is the unit quad coordinate.
        float r = length(vUv);
        edge = pow(max(0.0, 1.0 - r), 1.4);
        // Petal-like star modulation for flowers.
        float a = atan(vUv.y, vUv.x);
        edge *= 0.62 + 0.38 * pow(0.5 + 0.5 * cos(a * 5.0 + vColor.a * 2.0), 2.0);
    }
    float aB = bandBass(), aM = bandMid(), aH = bandHigh(), aLv = bandLevel(), aBt = bandBeat();
    edge *= 0.90 + 0.12 * aB + 0.10 * aH;
    vec3 c = vColor.rgb * vColor.a * edge * pc.p.y * (0.94 + 0.08 * aB + 0.06 * aM + 0.05 * aLv + 0.05 * aBt);
    c += pal(0.95) * edge * edge * vColor.a * pc.p.y * (0.08 * aH + 0.10 * aBt);
    outColor = vec4(max(c, 0.0), 1.0);
}
