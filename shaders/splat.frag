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
    float kernel = exp(-r2 * 3.4);
    float edge = smoothstep(1.42, 0.72, length(vLocal));
    float alpha = clamp(kernel * edge * vParams.x, 0.0, 1.0);
    // Soft radiance: emissive sparkle splats glow, ordinary petals carry palette colour.
    vec3 col = vColor.rgb * (0.62 + 0.75 * vParams.y);
    col += pal(0.96) * vParams.z * (0.45 + 0.55 * kernel);
    col += vColor.rgb * kernel * 0.45;
    // Light core for the brightest splats.
    col += mix(vec3(1.0, 0.95, 0.85), pal(0.9), 0.4) * vParams.z * pow(kernel, 5.0) * 0.9;
    outColor = vec4(col * alpha, alpha);
}
