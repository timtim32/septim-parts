#version 450
#extension GL_GOOGLE_include_directive : require
// The pixel half of what one can see through, on somebody's clothes: how much light it lets through. What is there is
// multiplied by it. Its vertex half is holes.vert or body_holes.vert, and `cutOff` is how solid the whole piece is, 0 to 1.
#include "numbers.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 through;

void main() { through = vec4(vec3(1.0 - clamp(texture(picture, at).a * cutOff, 0.0, 1.0)), 1.0); }
