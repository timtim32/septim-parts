#version 450
#extension GL_GOOGLE_include_directive : require
// Clouds, sun, glare, moons and stars. picture.frag is the pixel half.
#include "picture.glsl"
#include "at_far_end.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 2) in vec4 corner; // Only its alpha counts.
layout(location = 0) out vec2 at;
layout(location = 1) out float shown; // What the alpha of the picture is scaled by.

void main()
{
    gl_Position = AtFarEnd(place);
    at = vec2(picturePlace.x, picturePlace.y + movesUpBy);
    shown = corner.a * solid * clamp(dot(fade, vec4(place, 1.0)), 0.0, 1.0);
}
