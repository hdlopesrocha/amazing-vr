#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec4 inPos;   // xyz centre, w opacity
layout(location = 1) in vec4 inColor; // rgb premult tint, a emissive
layout(location = 2) in vec4 inAxisU; // xyz long axis * radius, w glow
layout(location = 3) in vec4 inAxisV; // xyz short axis * radius, w phase

layout(location = 0) out vec2 vLocal;
layout(location = 1) out vec4 vColor;
layout(location = 2) out vec4 vParams;

void main() {
    const vec2 quad[6] = vec2[6](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0),
                                 vec2(-1.0, 1.0), vec2(1.0, -1.0), vec2(1.0, 1.0));
    vec2 q = quad[gl_VertexIndex];
    vec4 center = u.viewProj * vec4(inPos.xyz, 1.0);
    vec4 offset = u.viewProj * vec4(inAxisU.xyz * q.x + inAxisV.xyz * q.y, 0.0);
    gl_Position = center + offset;
    vLocal = q;
    vColor = inColor;
    vParams = vec4(inPos.w, inAxisU.w, inAxisV.w, 0.0);
}
