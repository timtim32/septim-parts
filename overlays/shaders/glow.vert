#version 450
#extension GL_GOOGLE_include_directive : require
// A thing drawn once more for the glow over it, or with -DBODY a body. It is thing.vert or body.vert of `things` with two things
// more, and it goes through the same functions: so every corner lands on the same spot, to the last bit. glow.frag is the pixel half.
#define FINE
#include "../../things/shaders/numbers.glsl"
#ifdef BODY
#include "../../common/shaders/bones.glsl"
#endif
#include "../../things/shaders/corner.glsl"
#include "glow.glsl"

layout(location = 0) in vec3 place;
layout(location = 4) in vec3 facing;
layout(location = 5) in vec3 right;
layout(location = 6) in vec3 up;
layout(location = 6) out vec3 restPlace; // Before the bones, so that the pattern sticks to the skin.
layout(location = 7) out vec3 toEye;     // As this surface sees it, 1 long here.

void main()
{
#ifdef BODY
    const Pose pose = PoseOf(firstBone);
    Give(PlaceIn(pose, place),
         Surface(OneLong(WayIn(pose, right)), OneLong(WayIn(pose, up)), OneLong(WayIn(pose, facing))));
#else
    Give(place, Surface(right, up, facing));
#endif
    restPlace = place;
    toEye = SeenFrom(Surface(rightThere, upThere, facingThere), GlowEye() - spot);
    // A corner that looks away does as if the eye were straight across. In a triangle between front and back the way gets short, and the
    // edge bright: so it is in the game, on cloaks for example.
    if (toEye.z < 0.0)
        toEye = -toEye;
}
