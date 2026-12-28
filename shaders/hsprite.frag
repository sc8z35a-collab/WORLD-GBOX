#version 460
#include "common.glsl"
layout(location = 0) in vec2 vUv;
layout(location = 1) flat in vec3 vZ;
layout(location = 0) out vec4 o;
void main() { float h = textureLod(sampler2D(tAtlasH, sNear), vUv, 0.).r; if (h < .003) discard; o = vec4(vZ.x + min(h, vZ.z) * vZ.y); }
