#version 450
#extension GL_GOOGLE_include_directive : require
// A body. "To screen" starts from the body. It has no pixel half.
#include "numbers.glsl"
#include "to_screen.glsl"
#include "bones.glsl"

layout(location = 0) in vec3 place;

void main()
{
    gl_Position = ToScreen(ByBones(place));
}
