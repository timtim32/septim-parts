#version 450
#extension GL_GOOGLE_include_directive : require
// A pixel in a hole is thrown away and writes no depth. There is no colour.
#include "numbers.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;

void main()
{
    if (!(texture(picture, at).a > cutOff))
        discard;
}
