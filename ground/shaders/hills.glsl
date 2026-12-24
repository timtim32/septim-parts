// What a square of far ground brings along: `Numbers` in septim/ground/Ground.h, with `Hills` in the rows.
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;
    uint piece; // Hills.
    uint has;   // Fog.
    uint layers; // Not used.
};

const uint FOG = 1u;

vec3 SunWay() { return rows[piece].xyz; }     // Toward the sun, 1 long.
float LoweredBy() { return rows[piece].w; }
vec4 LoadedSquare() { return rows[piece + 1u]; } // Its middle, and half of its width in both directions.
float LeftOut() { return rows[piece + 2u].x; }   // Half the width of what is left out with MIRROR.
