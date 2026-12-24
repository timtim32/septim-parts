// What a draw brings along: `Numbers` in septim/things/Things.h. All else stands in the rows.
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;    // Light: one for all things in the same place.
    uint thing;    // Thing.
    uint firstBone; // Bodies only.
    uint has;      // Which of the things below it has.
    float cutOff;  // With HOLES only.
};

const uint CORNER_COLOURS = 1u, FOG = 2u, SHINE = 4u;
bool Has(uint what) { return (has & what) != 0u; }

vec3 SunWay() { return rows[thing].xyz; } // Toward the sun, 1 long.
float Solid() { return rows[thing].w; }
vec3 Eye() { return rows[thing + 1u].xyz; }
float ShinePower() { return rows[thing + 1u].w; }
