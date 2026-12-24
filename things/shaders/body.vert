#version 450
#extension GL_GOOGLE_include_directive : require
// A body in the picture, with what it wears. "To screen", the sun and the eye start from the body. thing.frag is the pixel
// half.
#include "numbers.glsl"
#include "../../common/shaders/bones.glsl"
#include "corner.glsl"

layout(location = 0) in vec3 place;
layout(location = 4) in vec3 facing;
layout(location = 5) in vec3 right;
layout(location = 6) in vec3 up;

void main()
{
    const Pose pose = PoseOf(firstBone);
    // Bones may stretch, and that must not make the light stronger.
    Give(PlaceIn(pose, place),
         Surface(OneLong(WayIn(pose, right)), OneLong(WayIn(pose, up)), OneLong(WayIn(pose, facing))));
#ifdef REST_PLACE
    restPlace = place;
#endif
}
