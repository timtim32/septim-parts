#version 450
#extension GL_GOOGLE_include_directive : require
// Trunk and branches in a shadow map, bent by the wind. It has no pixel half: only the depth counts.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "wind.glsl"
#include "bark.glsl"

void main()
{
    gl_Position = ToScreen(BarkSpot());
}
