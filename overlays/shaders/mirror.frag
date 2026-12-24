#version 450
#extension GL_GOOGLE_include_directive : require
// What glass, gems and polished metal mirror of what stands around them. The vertex half is thing.vert or body.vert of `things`,
// with -DFINE.
#include "over.glsl"

layout(set = 1, binding = 1) uniform sampler2D bumps;
layout(set = 1, binding = 2) uniform samplerCube mirror;
layout(location = 0) out vec4 colour;

// `Mirror` in septim/overlays/Overlays.h.
vec3 WayInWorld(vec3 way) { return vec3(dot(rows[thing].xyz, way), dot(rows[thing + 1u].xyz, way), dot(rows[thing + 2u].xyz, way)); }
vec3 PlaceInWorld(vec3 place) { return WayInWorld(place) + vec3(rows[thing].w, rows[thing + 1u].w, rows[thing + 2u].w); }
vec3 WatcherPlace() { return rows[thing + 3u].xyz; }
float Strength() { return rows[thing + 3u].w; }

void main()
{
    const vec4 bump = texture(bumps, atAndFog.xy);
    const vec3 lean = (2.0 * bump.xyz - 1.0) * vec3(0.1, 0.1, 1.0); // Bumps count for a tenth here.
    const vec3 facing = OneLong(WayInWorld(lean.x * OneLong(rightThere) + lean.y * OneLong(upThere) + lean.z * OneLong(facingThere)));
    const vec3 way = reflect(PlaceInWorld(spot) - WatcherPlace(), facing);
    colour = vec4(texture(mirror, way).rgb * tint * (bump.a * Strength()), 1.0);
}
