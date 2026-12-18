#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec2 inUv;
layout(location = 0) out vec2 vUv;
layout(location = 1) out vec3 vWorld;

void main() {
    vUv = inUv;
    vWorld = inPos;
    gl_Position = u.viewProj * vec4(inPos, 1.0);
}
