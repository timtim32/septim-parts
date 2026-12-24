#version 450
#extension GL_GOOGLE_include_directive : require
// A sheet of water or lava. surface.frag is the pixel half. One vertex half serves them all.
#include "surface_numbers.glsl"
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place;

layout(location = 0) out vec3 at;       // As seen from the eye, so that the waves do not tremble far from the middle of the world.
layout(location = 1) out vec3 onScreen; // x, y and w of its place there.

void main()
{
    gl_Position = ToScreen(place);
    at = place + fromEye;
    onScreen = gl_Position.xyw;
}
