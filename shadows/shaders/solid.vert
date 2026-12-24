#version 450
#extension GL_GOOGLE_include_directive : require
// A solid thing. It has no pixel half: only the depth counts.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place;

void main()
{
    gl_Position = ToScreen(place);
}
