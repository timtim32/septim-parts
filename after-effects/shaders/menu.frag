#version 450
#extension GL_GOOGLE_include_directive : require
// The world behind a menu, that stands still and turns brown.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    float share;
};
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) out vec4 colour;

void main() { colour = vec4(clamp(BrownBehindMenu(texture(picture, HERE).rgb, share), 0.0, 1.0), 1.0); }
