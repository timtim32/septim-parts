#version 450
#extension GL_GOOGLE_include_directive : require
// A body. "To screen" starts from the body. It has no pixel half.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/bones.glsl"

layout(location = 0) in vec3 place;

void main()
{
    gl_Position = ToScreen(PlaceIn(PoseOf(firstBoneRow), place));
}
