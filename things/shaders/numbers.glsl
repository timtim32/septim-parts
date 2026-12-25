// What a draw brings along: `Numbers` in septim/things/Things.h. All else stands in the rows.
//
// Both halves are compiled with the same -DLAMPS=n, for draws with up to n lamps. Without it there are none.
#ifndef LAMPS
#define LAMPS 0
#endif
// With -DMATT, for both halves too, no shine comes from the lamps, and less has to go from one half to the other.
#if defined(MATT) || (defined(SKIN) && !defined(SHINY))
const int WAYS = 1;
#else
#define LAMPS_SHINE
const int WAYS = 2;
#endif
// With -DDEPTH, for both halves too, it is stone with depth: the alpha of its picture is a height.
// With -DFINE, not together with -DMATT, for both halves too, the ways of the light are worked out at each pixel instead of at the corners.
// With -DHAIR, for the pixel half alone, it is hair; its vertex half is one with -DFINE.
// With -DSKIN, for both halves too, it is skin: light along its edges, two pictures more, and no shine.
// With -DSHINY beside -DSKIN, for both halves too, that skin can shine as any other thing.
// With -DCROWNS, for the pixel half alone, it has the shadow of tree crowns.
#ifdef HAIR
#define FINE
#endif
#if (defined(DEPTH) || defined(SKIN)) && !defined(FINE)
#define EYE_WAY // Goes from one half to the other.
#endif
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;    // Light: one for all things in the same place.
    uint thing;    // Thing, with its lamps behind it.
    uint firstBone; // Bodies only.
    uint has;      // Which of the things below it has. From bit 16 on: how many lamps.
    float cutOff;  // With HOLES only.
};

const uint CORNER_COLOURS = 1u, FOG = 2u, SHINE = 4u;
bool Has(uint what) { return (has & what) != 0u; }

#if defined(SKIN) && !defined(SHINY)
bool Shines() { return false; }
#else
bool Shines() { return Has(SHINE); }
#endif

vec3 SunWay() { return rows[thing].xyz; } // Toward the sun, 1 long.
float Solid() { return rows[thing].w; }
vec3 Eye() { return rows[thing + 1u].xyz; }
float ShinePower() { return rows[thing + 1u].w; }
vec3 OwnLight() { return rows[thing + 2u].xyz; } // With HAIR the hair colour.
float ShineLeft() { return rows[thing + 2u].w; }

vec3 OneLong(vec3 way) { return way * inversesqrt(max(dot(way, way), 1e-12)); }

int LampCount() { return min(int(has >> 16), LAMPS); }
vec4 LampPlace(int lamp) { return rows[thing + 3u + 2u * uint(lamp)]; } // With 1 / the square of its reach.
vec3 LampLight(int lamp) { return rows[thing + 4u + 2u * uint(lamp)].rgb; }
uint Crowns() { return thing + 3u + 2u * (has >> 16); } // Behind all lamps, also those for which there is no room.
