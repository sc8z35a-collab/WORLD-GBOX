#version 460
layout(location = 0) in vec2 vQ;
layout(location = 1) flat in vec4 vC;
layout(location = 0) out vec4 o;
void main() { float d = dot(vQ, vQ); if (d > 1.) discard; float f = 1. - d; o = vec4(vC.rgb * (f * f / (1. + d * 5.)), 0.); }
