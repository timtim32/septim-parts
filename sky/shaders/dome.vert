#version 450
#extension GL_GOOGLE_include_directive : require
// The dome: the ground colour of the sky. dome.frag is the pixel half.
layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // DomeNumbers in septim/sky/Sky.h.
    vec3 nearHorizon;
    vec3 low;
    vec3 high;
};
#include "at_far_end.glsl"

layout(location = 0) in vec3 place;
layout(location = 2) in vec4 corner; // Red, green and blue say how much of the three colours; they are added up.
layout(location = 0) out vec4 shown;

void main()
{
    gl_Position = AtFarEnd(place);
    // A sum may as well be made here as at each pixel. Its alpha lets the colour of the fog through at the horizon.
    shown = vec4(nearHorizon * corner.r + low * corner.g + high * corner.b, corner.a);
}
