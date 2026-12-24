#version 450
#extension GL_GOOGLE_include_directive : require
// A thing in the picture. thing.frag is the pixel half.
#include "numbers.glsl"
#include "corner.glsl"

layout(location = 0) in vec3 place;
layout(location = 4) in vec3 facing;
layout(location = 5) in vec3 right;
layout(location = 6) in vec3 up;

void main()
{
    Give(place, Surface(right, up, facing));
#ifdef REST_PLACE
    restPlace = place;
#endif
}
