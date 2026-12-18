#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(set = 1, binding = 0) uniform sampler2D uZome;
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;

void main() {
    vec2 ndc = vUv * 2.0 - 1.0;
    ndc.y = -ndc.y;
    float aspect = u.camUp.w;
    vec3 dir = normalize(u.camFwd.xyz + u.camRight.xyz * (ndc.x * aspect * u.camFwd.w)
                         + u.camUp.xyz * (ndc.y * u.camFwd.w));
    vec2 uv = dirToEquirect(dir);
    // Equirectangular Zome lookup; sampler repeat mode handles the theta wrap seamlessly.
    vec3 c = texture(uZome, uv).rgb;
    c = pow(max(c, 0.0), vec3(2.05)) * 1.05;

    float T = u.camRight.w;
    float beat = u.fx.z;
    // Fine procedural star layer in direction space, twinkling with the master clock.
    vec2 suv = uv * vec2(260.0, 130.0);
    vec2 cell = floor(suv);
    vec2 f = fract(suv) - 0.5;
    float h = hash21(cell);
    vec2 off = (hash22(cell + 7.1) - 0.5) * 0.55;
    float star = step(0.984, h) * smoothstep(0.16, 0.0, length(f - off));
    float tw = 0.6 + 0.4 * sin(T * (1.5 + 3.0 * h) + h * 90.0);
    c += mix(vec3(0.7, 0.85, 1.0), vec3(1.0, 0.8, 0.55), step(0.5, hash21(cell + 2.3))) * star * tw * (0.8 + 4.0 * h);
    // Subtle cosmic dust brightening on beat.
    c += vec3(0.05, 0.07, 0.10) * beat * (0.4 + 0.6 * vnoise(uv * 18.0 + T * 0.1));
    outColor = vec4(c, 1.0);
}
