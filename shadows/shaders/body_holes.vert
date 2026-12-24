#version 450
#extension GL_GOOGLE_include_directive : require
// A body with holes. holes.frag is its pixel half.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "../../common/shaders/bones.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec2 picturePlace;
layout(location = 0) out vec2 at;

void main()
{
    at = picturePlace;
    gl_Position = ToScreen(PlaceIn(PoseOf(firstBoneRow), place));
}
