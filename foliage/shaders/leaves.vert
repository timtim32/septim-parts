#version 450
#extension GL_GOOGLE_include_directive : require
// Leaves in the picture. Their cards face the player. leaves.frag is the pixel half.
#include "numbers.glsl"
#include "../../common/shaders/to_screen.glsl"
#include "wind.glsl"
#include "leaf.glsl"
#include "light.glsl"
#include "leaf_light.glsl"

layout(location = 3) in vec3 facing; // 1 long.

layout(location = 0) out vec2 at;
layout(location = 1) out vec4 parts;   // Of the sky's, the sun's and the lamp's light; and the fog.
layout(location = 2) out vec2 through; // Of the sun's light: ThroughLeaves.
layout(location = 3) out vec3 spot;

void main()
{
    const vec2 corner = LeafCorner();
    spot = LeafSpot(corner);
    gl_Position = ToScreen(spot);
    at = picturePlace;

    // A corner leans outward, so that a flat card looks round. That does not turn along with the player.
    const float bulge = rows[tree].w, soft = rows[tree + 1u].w, strength = rows[tree + 2u].w;
    const vec4 crown = rows[tree + 4u]; // Its middle, and 1 / its radius.
    const vec3 inCrown = (place - crown.xyz) * crown.w;
    const vec2 lean = corner * inversesqrt(max(dot(corner, corner), 1e-8));
    const vec3 faces = InSoftCrown(normalize(facing + bulge * vec3(0.0, lean)), inCrown, soft);

    const float shade = fract(leaf.z);
    vec3 toLamp;
    const float lamp = LampPart(spot, toLamp);
    parts = vec4(shade, shade * max(dot(faces, SunWay()), 0.0), lamp * max(dot(faces, toLamp), 0.0), FogAt(gl_Position));
    through = strength > 0.0 ? shade * strength * ThroughLeaves(faces, inCrown, place - Eye(), SunWay()) : vec2(0.0);
}
