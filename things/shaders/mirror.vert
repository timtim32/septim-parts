#version 450
#extension GL_GOOGLE_include_directive : require
// What an eye mirrors: a draw that is added over the finished eye. mirror.frag is the pixel half. All directions here are those of
// the world, so the bright dots stay where they are when a head turns.
#include "numbers.glsl"
#include "eye.glsl"
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 7) in vec3 cornerColour;

layout(location = 0) out vec3 atAndLeft; // The place in the picture, and what is left of the mirror.
layout(location = 1) out vec3 tint;
layout(location = 2) out vec3 ballFacing;
layout(location = 3) out vec3 toEye;

void main()
{
    gl_Position = ToScreen(place);
    const vec3 there = InWorld(place);
    // An eye is a ball: it faces away from its middle, whatever the mesh says.
    ballFacing = OneLong(there - BallMiddle());
    toEye = OneLong(WatcherPlace() - there);
    // All of it up to 18 degrees, nothing from 37 on.
    atAndLeft = vec3(picturePlace, smoothstep(0.8, 0.95, dot(ballFacing, toEye)));
    tint = Has(CORNER_COLOURS) ? cornerColour : vec3(1.0);
}
