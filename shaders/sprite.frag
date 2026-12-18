#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vLocal;
layout(location = 1) in vec4 vColor;
layout(location = 2) flat in int vShape;
layout(location = 3) in float vGlow;
layout(location = 0) out vec4 outColor;

void main() {
    vec2 q = vLocal;
    float mask = 0.0;
    if (vShape == 0) {
        // Two-lobed petal / leaf
        float r = length(q);
        float a = atan(q.y, q.x);
        float rr = 0.70 + 0.24 * cos(2.0 * a + 0.35);
        mask = smoothstep(rr, rr - 0.14, r);
        // central cut for a more ornamental silhouette
        mask *= smoothstep(0.04, 0.11, abs(q.x - 0.10 * sin(q.y * 3.0)));
    } else if (vShape == 1) {
        // Five-point star
        float a = atan(q.y, q.x);
        float rr = 0.34 + 0.46 * pow(abs(cos(a * 2.5 + 0.15)), 5.0);
        mask = smoothstep(rr, rr - 0.10, length(q));
    } else if (vShape == 2) {
        // Ring / oroboros pearl
        float r = length(q);
        mask = smoothstep(0.11, 0.04, abs(r - 0.62));
    } else if (vShape == 3) {
        // Cut-out bokeh diamond
        float r = length(q);
        float a = atan(q.y, q.x);
        float rr = 0.64 + 0.08 * cos(a * 4.0);
        mask = smoothstep(rr, rr - 0.08, r);
        mask *= smoothstep(0.06, 0.14, r) + 0.25;
    } else {
        // Clover / flower of four petals
        float a = atan(q.y, q.x);
        float rr = 0.30 + 0.44 * pow(abs(cos(a * 2.0)), 0.75);
        mask = smoothstep(rr, rr - 0.10, length(q));
        mask *= smoothstep(0.05, 0.12, abs(length(q) - 0.24));
    }
    // 1-bit masked transparency: discard below threshold, keep the crisp ornamental cut-out.
    if (mask < 0.42) discard;
    float edge = smoothstep(0.42, 0.82, mask);
    vec3 c = vColor.rgb * vGlow * (0.80 + 0.70 * edge);
    c += vec3(1.0, 0.95, 0.88) * pow(edge, 3.0) * 0.10 * vGlow;
    outColor = vec4(max(c, 0.0), 1.0);
}
