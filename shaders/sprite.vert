#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) out vec2 vLocal;
layout(location = 1) out vec4 vColor;
layout(location = 2) flat out int vShape;
layout(location = 3) out float vGlow;

layout(push_constant) uniform PC {
    vec4 p; // x = variant, y = size scale, z = brightness, w = unused
} pc;

void main() {
    int variant = int(pc.p.x + 0.5);
    float fi = float(gl_InstanceIndex);
    float T = u.camRight.w;
    float aspect = u.fx2.y;
    float aB = bandBass(), aM = bandMid(), aH = bandHigh(), aLv = bandLevel(), aBt = bandBeat();
    float h1 = hash11(fi * 1.37 + 0.7);
    float h2 = hash11(fi * 2.71 + 3.1);
    float h3 = hash11(fi * 4.13 + 7.7);
    float h4 = hash11(fi * 5.77 + 1.2);
    float h5 = hash11(fi * 7.11 + 4.4);

    vec3 pos;
    float size;
    float hue;
    float glow = 1.0;
    int shape = int(floor(h5 * 4.0));
    float tripletBoost = 0.0;

    if (variant == 0) {
        // Helical particle spiral coiling around the view axis.
        float dir = (h1 < 0.5) ? 1.0 : -1.0;
        float a = h1 * MD_TAU * 2.0 + T * (0.35 + 0.35 * h2 + 0.55 * aM) * dir;
        float rad = (0.80 + 0.42 * h2 + 0.10 * sin(a * 2.0 + T * 0.8 + h3 * 6.0)) * (1.0 + 0.34 * aB);
        float zc = -3.15 + 1.45 * (1.0 + 0.28 * aH) * cos(a * 0.5 + 0.4 + h4 * 0.8);
        pos = vec3(cos(a) * rad, sin(a) * rad * 0.86 + 0.12 * sin(T * 0.4 + h5 * 4.0) + 0.10 * aM, zc);
        size = (0.026 + 0.060 * h4 * h4) * (1.0 + 0.35 * aH);
        hue = h3 * 0.85 + 0.08 * sin(T * 0.4 + a);
        if (h5 > 0.72) shape = 0;
    } else if (variant == 1) {
        // Twin vector-field vortices with a bridge stream.
        float side2 = step(0.5, h1) * 2.0 - 1.0;
        vec2 center = vec2(side2 * 0.92, 0.04 * sin(T * 0.4 + side2));
        float r = (0.15 + 0.74 * pow(h2, 0.78)) * (1.0 + 0.22 * aB);
        float theta = h3 * MD_TAU + T * (0.55 + 0.65 / (0.45 + r) + 0.60 * aM) * side2 + r * 2.8;
        r *= 1.0 - 0.22 * sin(T * 0.42 + h3 * MD_TAU) + 0.07 * sin(T * 0.8 + fi);
        float zb = -3.45 + (h4 - 0.5) * 1.75 * (1.0 + 0.45 * aH);
        pos = vec3(center.x + cos(theta) * r, center.y + sin(theta) * r * 0.82, zb);
        if (h4 > 0.88) {
            float u = fract(h3 + T * 0.075);
            pos = vec3(mix(-0.88, 0.88, u), 0.28 * sin(u * MD_TAU + T * 0.5) * sin(u * MD_PI), -3.28 + 0.32 * sin(u * MD_TAU * 1.5 + T * 0.7));
        }
        size = 0.019 + 0.044 * h4 * h4;
        hue = fract(h3 * 0.5 + (side2 > 0.0 ? 0.10 : 0.42) + T * 0.025);
        if (shape == 2) shape = 1;
    } else if (variant == 2) {
        // Ambient Particle Field: near and mid-field dust drifting around the viewer.
        float spanX = 6.2 * (1.0 + 0.14 * aB), spanY = 3.4 * (1.0 + 0.16 * aM), spanZ = 6.8;
        float px = fract(h1 * 7.13 + 0.055 * T * (0.4 + h3 + 0.5 * aM) + 0.45 * sin(T * 0.13 + h3 * 6.0) + 0.1) * spanX - spanX * 0.5;
        float py = fract(h2 + 0.022 * T * (0.3 + h3 + 0.4 * aB) + 0.03 * sin(T * 0.21 + h1 * 6.0)) * spanY - spanY * 0.5;
        float pz = -1.7 - fract(h3 + 0.012 * T * (0.2 + h2 + 0.5 * aH)) * spanZ;
        pos = vec3(px, py, pz);
        size = (0.010 + 0.030 * h4 * h4) * (-pz * 0.50) * (1.0 + 0.55 * aH);
        hue = fract(h1 + 0.018 * T);
        glow = 0.55 + 0.8 * h5;
        if (shape == 3) shape = 0;
    } else if (variant == 3) {
        // Mandala orbit around the lotus rosette.
        float ringIdx = floor(h1 * 4.0);
        float rr = (0.72 + 0.33 * ringIdx + 0.18 * sin(T * 0.3 + h2 * 6.0)) * (1.0 + 0.26 * aB);
        float theta = h2 * MD_TAU + T * (0.12 + 0.06 * ringIdx + 0.32 * aM) * (h3 > 0.5 ? 1.0 : -1.0);
        float z = -3.35 + 0.22 * (1.0 + 0.5 * aH) * sin(theta * 3.0 + h3 * 6.0);
        pos = vec3(cos(theta) * rr, sin(theta) * rr, z);
        size = (0.030 + 0.055 * h4 * h4) * (1.0 + 0.35 * aH);
        hue = 0.16 + 0.58 * ringIdx / 3.0 + 0.10 * sin(T * 0.4 + h2 * 6.0);
        if (shape >= 2) shape = 0;
    } else if (variant == 4) {
        // Large elemental orbs / bokeh fireflies spanning the near and mid field.
        pos = vec3((h1 - 0.5) * aspect * 2.6 * (1.0 + 0.10 * aB), (h2 - 0.5) * 2.2 * (1.0 + 0.12 * aM) + 0.08 * sin(T * 0.3 + h3 * 6.0),
                   -2.5 - 2.3 * h3 * (1.0 + 0.16 * aH));
        pos.x += 0.10 * sin(T * (0.21 + 0.35 * aM) + h4 * 6.0);
        pos.y += 0.06 * cos(T * (0.17 + 0.30 * aB) + h1 * 6.0);
        size = (0.055 + 0.13 * h4 * h4) * (1.0 + 0.55 * aH);
        hue = fract(h5 + 0.08 * sin(T * 0.2 + h1 * 5.0));
        glow = 0.6 + 0.5 * h5;
        shape = (h5 > 0.35) ? 3 : 2;
    } else {
        // Sparkling tendril trail weaving through the helix layers.
        float u = fract(h1 + T * 0.032 * (0.6 + 0.5 * h2 + 0.6 * aM));
        float a = u * MD_TAU * 1.5 + T * (0.36 + 0.45 * aB);
        pos = vec3(cos(a) * (1.35 + 0.32 * sin(u * 9.0 + h2 * 6.0)) * (1.0 + 0.22 * aB),
                   0.62 * (1.0 + 0.25 * aM) * sin(a * 2.0 + h3 * 6.0 + 0.5) + 0.1 * sin(a * 0.5),
                   -3.15 + 1.25 * (1.0 + 0.35 * aH) * sin(a + 0.7 + h4 * 0.4));
        size = (0.018 + 0.038 * h4 * h4) * (1.0 + 0.40 * aH);
        hue = h2 + 0.22 * sin(T * 0.2 + u * 4.0);
        shape = (h5 > 0.55) ? 1 : 4;
    }

    // Billboard in camera space (face-local for cubemap capture, per-eye for stereo).
    const vec2 quad[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0),
                                 vec2(-1.0, 1.0), vec2(1.0, -1.0), vec2(1.0, 1.0));
    vec2 corner = quad[gl_VertexIndex];
    // High frequencies expand sparkle size; bass/mid tune orbit radius and hue above.
    hue = fract(hue + 0.16 * aM - 0.08 * aB + 0.06 * aH);
    float sz = size * pc.p.y * 1.22 * (1.0 + 0.30 * aH);
    vec3 wp = pos + (u.camRight.xyz * corner.x + u.camUp.xyz * corner.y) * sz;
    gl_Position = u.viewProj * vec4(wp, 1.0);
    vLocal = corner;
    vShape = shape;

    float beat = u.fx.z;
    float pulse = 1.0 + (0.20 + tripletBoost) * sin(T * 2.6 + h2 * 6.0 + h5 * 3.0) * (0.45 + 0.55 * beat);
    vec3 col = palCyc(hue);
    col = mix(col, pal(0.97), 0.07 * h4);
    vColor = vec4(col, 1.0);
    vGlow = glow * pc.p.z * pulse * (0.52 + 0.24 * u.signals.x + 0.20 * u.energies.w + 0.12 * u.motion.z)
          * (0.86 + 0.10 * aLv + 0.12 * aBt + 0.06 * aB + 0.08 * aH);
}
