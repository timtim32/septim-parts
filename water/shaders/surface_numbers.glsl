// What a sheet of water or lava brings along: `Numbers` in septim/water/Surface.h. All else stands in the rows.
//
// One word at most says what is drawn, for both halves alike. Without one it is water outside, seen from above.
//   -DFAR       the water at the horizon: flat, without waves
//   -DCAVE      the mirror is a cube, the same everywhere, and there is no sun
//   -DNO_MIRROR no mirror picture: something made up stands in
//   -DUNDER     seen from below
//   -DLAVA
// These go with them, for the pixel half:
//   -DSHORE     there is a picture of how deep the water is
//   -DWADES     a round patch around somebody who wades, with rings
//   -DOWN       there is a picture that lies on the water
//   -DHOLES     pixels may be left out, by `low` and `high`. SHORE and WADES always have that
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen;  // Row by row.
    vec3 fromEye;   // Added to a place in the sheet: where it is, seen from the eye.
    uint surface;   // Surface, in the rows.
    float ringSize; // With WADES only, as the next.
    float ringShare;
    float low, high; // Pixels with an alpha from `low` up to `high` are drawn, and never one of 0.
};

vec3 Shallow() { return rows[surface].rgb; }
float MirrorStrength() { return rows[surface].w; }
vec3 Deep() { return rows[surface + 1u].rgb; }
float StraightOn() { return rows[surface + 1u].w; }
vec3 Tint() { return rows[surface + 2u].rgb; }
float LeastAlpha() { return rows[surface + 2u].w; }
vec3 FogColour() { return rows[surface + 3u].rgb; }
float FogStart() { return rows[surface + 3u].w; }
vec3 SunWay() { return rows[surface + 4u].xyz; } // Toward the sun, 1 long.
float SunPower() { return rows[surface + 4u].w; } // 0: no sun.
vec3 SunLight() { return rows[surface + 5u].rgb; }
float FogRise() { return rows[surface + 5u].w; }
// Where a picture is read, from the place as seen from the eye.
vec2 WavePlace(vec2 at) { return at * rows[surface + 6u].xy + rows[surface + 6u].zw; }
vec2 DepthPlace(vec2 at) { return at * rows[surface + 7u].xy + rows[surface + 7u].zw; }
float OwnShare() { return rows[surface + 8u].x; }
