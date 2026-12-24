#version 450
#extension GL_GOOGLE_include_directive : require
#include "picture.glsl"
#include "far_end.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D next; // What clouds change into.
layout(location = 0) in vec2 at;
layout(location = 1) in float shown;
layout(location = 0) out vec4 colour; // May be above 1: the sun is what makes the glow around bright things later.

void main()
{
    StandAtFarEnd();
    // Always the largest size: smaller ones make clouds and stars dull.
    vec4 seen = textureLod(picture, at, 0.0);
    if (second > 0.0)
        seen = mix(seen, textureLod(next, at, 0.0), second);
    colour = vec4(seen.rgb * tint, seen.a * shown);
}
