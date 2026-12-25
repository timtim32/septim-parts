// What a draw of grass brings along: `GrassNumbers` in septim/ground/Grass.h.
#include "../../common/shaders/rows.glsl"

layout(push_constant, row_major) uniform Numbers
{
    mat4 toScreen; // Row by row.
    uint light;
    uint grass; // Grass.
    uint has;   // Fog.
    float cutOff;
};

const uint FOG = 1u;

vec3 SunWay() { return rows[grass].xyz; }   // Toward the sun, 1 long.
float Moment() { return rows[grass].w; }    // Of the wind, 1 for each round.
vec3 Eye() { return rows[grass + 1u].xyz; } // Of who looks.
float WindStrength() { return rows[grass + 1u].w; }
vec4 Fade() { return rows[grass + 2u]; }    // Where it begins near by and how fast it comes, where it ends far away and how fast.
vec2 WindWay() { return rows[grass + 3u].xy; } // 1 long, on the flat.
uint Crowns() { return uint(rows[grass + 3u].z); } // With -DCROWNS.
