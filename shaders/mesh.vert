#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

layout(location = 0) in vec3 inPos;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inM0;
layout(location = 4) in vec4 inM1;
layout(location = 5) in vec4 inM2;
layout(location = 6) in vec4 inM3;
layout(location = 7) in vec4 inColor;
layout(location = 8) in vec4 inParams;

layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUv;
layout(location = 3) out vec4 vColor;
layout(location = 4) out vec4 vParams;

void main() {
    mat4 model = mat4(inM0, inM1, inM2, inM3);
    vec4 world = model * vec4(inPos, 1.0);
    vWorld = world.xyz;
    vNormal = mat3(model) * inNormal;
    vUv = inUv;
    vColor = inColor;
    vParams = inParams;
    gl_Position = u.viewProj * world;
}
