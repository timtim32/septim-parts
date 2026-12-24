#version 450
#extension GL_GOOGLE_include_directive : require
// Blood on a body: a small mesh of its own that moves with the bones. blood.frag is the pixel half.
#include "../../common/shaders/bones.glsl"
#include "blood.glsl"
#include "../../common/shaders/to_screen.glsl"

layout(location = 0) in vec3 place;
layout(location = 1) in vec3 placeAndStrength;
layout(location = 0) out vec3 stainPlace;

void main()
{
    gl_Position = ToScreen(PlaceIn(PoseOf(firstBone), place));
    stainPlace = placeAndStrength;
}
