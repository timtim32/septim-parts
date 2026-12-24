#version 450
#extension GL_GOOGLE_include_directive : require
// How far the picture behind a bending thing is shifted: across to the right and down, as a share of the whole picture. It goes
// to a picture of its own, that bent.frag reads. The vertex half is thing.vert or body.vert of `things`, with -DFINE. With -DAIR it is
// heat, or the wave of a spell; without it somebody who is hard to see, or a ball of glass.
#include "over.glsl"

layout(set = 1, binding = 1) uniform sampler2D bumps;
layout(location = 0) out vec4 shift; // The last number is above 0 wherever something bends.

// `Bending` in septim/overlays/Overlays.h.
vec3 ScreenRight() { return rows[thing].xyz; }
float Strength() { return rows[thing].w; }
vec3 ScreenUp() { return rows[thing + 1u].xyz; }
float BumpsMoved() { return rows[thing + 1u].w; }
vec3 Watcher() { return rows[thing + 2u].xyz; }

void main()
{
    const float far = 1.0 / gl_FragCoord.w; // Straight ahead of the eye.
    const vec3 facing = OneLong(facingThere);
#ifdef AIR
    const vec3 from = spot - Watcher();
    // The bumps stand upright before the eye, one picture for 300 units.
    const vec2 at = vec2(dot(from, ScreenRight()), dot(from, ScreenUp())) / 300.0 - BumpsMoved();
    const vec2 bump = 2.0 * texture(bumps, at).xy - 1.0;
    const vec2 way = bump * inversesqrt(max(dot(bump, bump), 1e-12)); // Only its direction counts.
    const float straight = max(-dot(facing, OneLong(from)), 0.0), twice = straight * straight;
    shift = vec4(0.25 * vec2(-way.x, way.y), 0.0, twice * twice * Strength() * min(15000.0 / far, 1.0));
#else
    const vec2 bump = 2.0 * texture(bumps, atAndFog.xy).xy - 1.0;
    const vec2 lean = vec2(dot(facing, OneLong(ScreenRight())), dot(facing, OneLong(ScreenUp())));
    const vec2 both = clamp(lean, -0.1, 0.1) + 0.9 * clamp(bump, -0.1, 0.1);
    shift = vec4(vec2(-both.x, both.y) * Strength() / max(1.0 + (far - 150.0) / 750.0, 1.0), 0.0, 1.0);
#endif
}
