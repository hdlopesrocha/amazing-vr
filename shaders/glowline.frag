#version 450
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
    vec3 c = vColor.rgb * vColor.a * edge * pc.p.y;
    outColor = vec4(max(c, 0.0), 1.0);
}
