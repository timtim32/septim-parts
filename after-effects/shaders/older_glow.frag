#version 450
#extension GL_GOOGLE_include_directive : require
// The older glow is added to the picture.
#include "where.glsl"
layout(push_constant) uniform Numbers { WHERE };
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D glow;
layout(location = 0) out vec4 colour;

void main() { colour = vec4(min(texture(picture, HERE).rgb + texture(glow, HERE).rgb, 1.0), 1.0); }
