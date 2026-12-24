#version 450
#extension GL_GOOGLE_include_directive : require
// See blood.vert.
#include "blood.glsl"
#include "stain.glsl"

layout(location = 0) in vec3 stainPlace;
layout(location = 0) out vec4 colour;

void main()
{
    const vec4 stain = StainAt(stainPlace.xy, dFdx(stainPlace.xy), dFdy(stainPlace.xy), quarter);
    const float left = stainPlace.z * strength;
    colour = vec4(stain.rgb * left, stain.a * left * left);
    if (!(colour.a > 0.0))
        discard;
}
