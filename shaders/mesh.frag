#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(set = 1, binding = 0) uniform sampler2D uTex0; // reaction-diffusion field (Turing Bloom)

layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vColor;
layout(location = 4) in vec4 vParams;
layout(location = 0) out vec4 outColor;

layout(push_constant) uniform PC {
    vec4 p; // x = mesh mode (0 = palette petal, 1 = RD petal), y = time, z = extra glow, w = unused
} pc;

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(vec3(0.0) - vWorld);
    float ndv = abs(dot(N, V));
    float aB = bandBass(), aM = bandMid(), aH = bandHigh(), aLv = bandLevel(), aBt = bandBeat();
    vec3 col;
    if (pc.p.x > 0.5) {
        // --- Turing Bloom petal: Gray-Scott field sampled in petal-local coordinates ---
        vec2 rdUv = vUv * vec2(0.92, 1.82) + vec2(vParams.y, vParams.z * 1.7)
                  + vec2(0.055 * aM, 0.075 * aH) * (0.6 + 0.4 * sin(pc.p.y * 0.9));
        float B = texture(uTex0, rdUv).g;
        B = clamp(B * (0.90 + 0.16 * aB + 0.10 * aM) + 0.05 * aH, 0.0, 1.2);
        float bx = texture(uTex0, rdUv + vec2(0.012, 0.0)).g - texture(uTex0, rdUv - vec2(0.012, 0.0)).g;
        float by = texture(uTex0, rdUv + vec2(0.0, 0.012)).g - texture(uTex0, rdUv - vec2(0.0, 0.012)).g;
        float relief = (bx * 0.65 + by * 0.85) * (1.0 + 0.35 * aH);
        // B spans 0..1 (rescaled inhibitor): map it across the whole palette with embossed ridges.
        float t = clamp(0.06 + B * 0.86 + relief * 0.55, 0.0, 1.0);
        vec3 pcol = pal(t);
        pcol = mix(pcol, pal(0.98), smoothstep(0.70, 1.0, B) * 0.30);
        pcol = mix(pcol, pal(0.16), smoothstep(0.22, 0.02, B) * 0.55);
        float ndl = abs(dot(N, normalize(vec3(0.35, 0.65, 0.62))));
        float rim = pow(1.0 - ndv, 2.1);
        col = pcol * (0.40 + 0.72 * ndl) * (1.02 + 0.70 * B + relief * 1.15);
        col += pcol * rim * 0.62;
        col += pal(0.98) * smoothstep(0.60, 0.85, B) * 0.10;
        col += pal(0.92) * max(relief, 0.0) * 0.95 * (1.0 + 0.35 * aH);
        col *= 0.94 + 0.10 * aB + 0.06 * aLv + 0.04 * aBt;
        // Dark glassy membrane where activator dominates.
        col = mix(col, pcol * 0.36 + pal(0.14) * 0.10, smoothstep(0.55, 0.18, B) * 0.45);
        // Translucent cup edge and glowing tip.
        col += mix(pal(0.62), pal(0.98), 0.5) * smoothstep(0.88, 1.0, vUv.y) * 0.38;
        float side = abs(vUv.x - 0.5) * 2.0;
        col += pcol * pow(side, 3.0) * 0.34 * rim;
        col *= 1.0 + 0.25 * vColor.w * (0.5 + 0.5 * sin(pc.p.y * 1.8 + vParams.y * 7.0));
        // Soft alpha-masked silhouette (1-bit style cut-out with antialiased rim in UV space).
        float edge = smoothstep(0.0, 0.035, vUv.x) * smoothstep(0.0, 0.035, 1.0 - vUv.x)
                   * smoothstep(0.0, 0.04, vUv.y) * smoothstep(0.0, 0.03, 1.0 - vUv.y);
        if (edge < 0.18) discard;
    } else {
        // --- Palette-mapped luminous petal / crystal ---
        vec3 base = vColor.rgb;
        float glow = vColor.w;
        float ndl = abs(dot(N, normalize(vec3(0.35, 0.65, 0.62))));
        float diff = 0.24 + 0.76 * ndl;
        float rim = pow(1.0 - ndv, 2.3);
        float vein = 0.5 + 0.5 * sin((vUv.x - 0.5) * 17.0 + sin(vUv.y * 13.0 + pc.p.y * 0.7 + vParams.y * 6.0) * 1.3);
        float midrib = exp(-pow((vUv.x - 0.5) * 9.0, 2.0));
        // Inner gradient: bright root -> deeper tip, modulated by local fold lighting.
        float grad = 0.80 + 0.30 * smoothstep(0.15, 0.95, vUv.y);
        col = base * diff * grad * (0.86 + 0.20 * vein);
        col = mix(col, base * 1.30 + pal(0.95) * 0.14, midrib * 0.22);
        col = mix(col, base * 0.48, smoothstep(0.42, 1.0, vUv.x) * 0.35 * (1.0 - ndv)); // shadowed cup side
        base = mix(base, base * (0.80 + pal(0.45 + 0.35 * fract(vParams.y + aM)) * 1.3), 0.16 * aM);
        col *= 0.94 + 0.10 * aB + 0.06 * aLv + 0.04 * aBt;
        col += base * rim * 0.58 * (1.0 + 0.25 * aH) + pal(0.95) * pow(rim, 3.0) * 0.20 * glow * (1.0 + 0.35 * aH);
        col += base * 0.20 * smoothstep(0.70, 1.0, vUv.y) * glow * (1.0 + 0.20 * aB);
        // Tip sparkle.
        vec2 tip = vec2(vUv.x - 0.5, vUv.y - 0.92);
        col += pal(0.98) * exp(-dot(tip, tip) * 160.0) * 0.32 * glow;
        float pulse = 0.5 + 0.5 * sin(pc.p.y * 2.1 + vParams.y * 6.3);
        col *= 1.0 + 0.16 * glow * pulse + 0.10 * u.fx.z * glow;
        float edge = smoothstep(0.0, 0.04, vUv.x) * smoothstep(0.0, 0.04, 1.0 - vUv.x)
                   * smoothstep(0.0, 0.04, vUv.y) * smoothstep(0.0, 0.03, 1.0 - vUv.y);
        if (edge < 0.15) discard;
    }
    // HDR boost makes the petals glow through the bloom threshold.
    col *= 0.98 + 0.12 * u.energies.w;
    outColor = vec4(max(col, 0.0), 1.0);
}
