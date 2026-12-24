#version 450
#extension GL_GOOGLE_include_directive : require
#include "far_end.glsl"

layout(location = 0) in vec4 shown;
layout(location = 0) out vec4 colour; // May be above 1.

void main()
{
    StandAtFarEnd();
    colour = shown;
}
