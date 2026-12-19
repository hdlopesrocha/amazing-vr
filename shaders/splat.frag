#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec2 vLocal;
layout(location = 1) in vec4 vColor;
layout(location = 2) in vec4 vParams;
layout(location = 0) out vec4 outColor;

void main() {
    // Anisotropic Gaussian kernel evaluated in the splat's projected local frame.
    float r2 = dot(vLocal, vLocal);
    float aB = bandBass(), aM = bandMid(), aH = bandHigh(), aLv = bandLevel(), aBt = bandBeat();
    float kernel = exp(-r2 * (3.4 - 0.75 * aH));
    float edge = smoothstep(1.42, 0.72 + 0.10 * aB, length(vLocal));
    float alpha = clamp(kernel * edge * vParams.x * (0.90 + 0.18 * aB), 0.0, 1.0);
    // Soft radiance: emissive sparkle splats glow, ordinary petals carry palette colour.
    vec3 col = vColor.rgb * (0.62 + 0.75 * vParams.y) * (0.94 + 0.10 * aB + 0.06 * aM + 0.05 * aLv + 0.05 * aBt);
    col += pal(0.96) * vParams.z * (0.45 + 0.55 * kernel) * (0.85 + 0.22 * aH + 0.08 * aBt);
    col += vColor.rgb * kernel * 0.45 * (1.0 + 0.25 * aM);
    // Light core for the brightest splats.
    col += mix(vec3(1.0, 0.95, 0.85), pal(0.9), 0.4) * vParams.z * pow(kernel, 5.0) * 0.9 * (1.0 + 0.40 * aH);
    outColor = vec4(col * alpha, alpha);
}
