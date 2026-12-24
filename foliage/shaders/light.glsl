// The light on a tree, for leaves and trunks alike.
#include "../../common/shaders/light.glsl"

vec3 LampLight() { return rows[tree + 2u].rgb; }

vec3 SunWay() { return rows[tree].xyz; } // Toward the sun, 1 long.
vec3 Eye() { return rows[tree + 1u].xyz; }

float LampPart(vec3 at, out vec3 way) { return LampPartOf(rows[tree + 3u], at, way); }
