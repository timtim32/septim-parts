#version 450
#extension GL_GOOGLE_include_directive : require
// See mirror.vert.
#include "numbers.glsl"
#include "eye.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture; // That of the eye. Only its alpha counts.
layout(set = 1, binding = 1) uniform samplerCube mirror;
layout(location = 0) in vec3 atAndLeft;
layout(location = 1) in vec3 tint;
layout(location = 2) in vec3 ballFacing;
layout(location = 3) in vec3 toEye;
layout(location = 0) out vec4 colour;

void main()
{
    const vec3 way = reflect(-OneLong(toEye), ballFacing);
    const float part = 3.0 * atAndLeft.z * MirrorStrength() * texture(picture, atAndLeft.xy).a;
    colour = vec4(texture(mirror, way).rgb * MirrorLight() * tint * part, 1.0);
}
