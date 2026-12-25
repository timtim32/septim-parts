// What a piece of ground brings along: `Numbers` in septim/ground/Ground.h. All else stands in the rows.
//
// Both halves are compiled with the same words. -DLAYERS=n: room for n layers, 1 to 9, with the lowest. -DLAMPS=n: for n lamps.
#ifndef LAYERS
#define LAYERS 9
#endif
#ifndef LAMPS
#define LAMPS 0
#endif
// How many groups of four weights go from one half to the other. The lowest layer has none: it covers all.
const int WEIGHTS = (LAYERS + 2) / 4;
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;    // Light: one for all that lies under one sky.
    uint piece;    // Piece, with its lamps behind it.
    uint has;      // Fog, and from bit 16 on how many lamps.
    uint layers;   // A bit for each layer that this piece has, the lowest first. From bit 16 on the same for their glow.
};

const uint FOG = 1u;

vec3 SunWay() { return rows[piece].xyz; } // Toward the sun, 1 long.

uint Crowns() { return uint(rows[piece].w); } // With -DCROWNS.

int LampCount() { return min(int(has >> 16), LAMPS); }
vec4 LampPlace(int lamp) { return rows[piece + 3u + 2u * uint(lamp)]; } // With 1 / its reach.
vec3 LampLight(int lamp) { return rows[piece + 4u + 2u * uint(lamp)].rgb; }

vec3 OneLong(vec3 way) { return way * inversesqrt(max(dot(way, way), 1e-12)); }
