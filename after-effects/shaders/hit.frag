#version 450
#extension GL_GOOGLE_include_directive : require
// After a hit: the picture is seen double, and gets blurred toward its edges.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    vec2 shift; // SetHit.
    float blur;
};
layout(set = 1, binding = 0) uniform sampler2D picture; // Its edge goes on.
layout(set = 1, binding = 1) uniform sampler2D blurred; // The small picture after blur.frag. It is darker, and must be.
layout(location = 0) out vec4 colour;

void main()
{
    const vec2 here = HERE;
    const vec3 twice = 0.5 * (texture(picture, here + shift).rgb + texture(picture, here - shift).rgb);
    colour = vec4(mix(twice, texture(blurred, here).rgb, BlurredPart(here, blur)), 1.0);
}
