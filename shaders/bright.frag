#version 450
layout(location = 0) in vec2 vUv;
layout(location = 0) out vec4 outColor;
layout(set = 1, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform PC {
    vec4 p; // threshold, knee, exposure scale, unused
} pc;

void main() {
    vec3 c = texture(uTex, vUv).rgb;
    c = min(c, vec3(24.0));
    float threshold = pc.p.x;
    float knee = pc.p.y;
    float br = max(c.r, max(c.g, c.b));
    float soft = clamp(br - threshold + knee, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee + 0.0001);
    float contrib = max(soft, br - threshold) / max(br, 0.0001);
    c *= contrib;
    outColor = vec4(c * pc.p.z, 1.0);
}
