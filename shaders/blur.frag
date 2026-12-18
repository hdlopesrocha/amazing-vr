#version 450
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(set = 1, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform PC {
    vec4 p; // step.x, step.y (UV delta), unused, unused
} pc;

void main() {
    const float w0 = 0.2270270270;
    const float w1 = 0.1945945946;
    const float w2 = 0.1216216216;
    const float w3 = 0.0540540541;
    const float w4 = 0.0162162162;
    vec2 d = pc.p.xy;
    vec3 c = texture(uTex, vUv).rgb * w0;
    c += (texture(uTex, vUv + d).rgb + texture(uTex, vUv - d).rgb) * w1;
    c += (texture(uTex, vUv + d * 2.0).rgb + texture(uTex, vUv - d * 2.0).rgb) * w2;
    c += (texture(uTex, vUv + d * 3.0).rgb + texture(uTex, vUv - d * 3.0).rgb) * w3;
    c += (texture(uTex, vUv + d * 4.0).rgb + texture(uTex, vUv - d * 4.0).rgb) * w4;
    outColor = vec4(max(c, 0.0), 1.0);
}
