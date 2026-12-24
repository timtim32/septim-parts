#version 450
#extension GL_GOOGLE_include_directive : require
// Seeing in the dark, before everything else.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers { WHERE };
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) out vec4 colour;

void main() { colour = vec4(min(NightSight(texture(picture, HERE).rgb), 1.0), 1.0); }
