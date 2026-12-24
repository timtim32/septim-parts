// Light and fog, for all that stands in the picture. `light` is the row of `Light` in septim/common/Frame.h.
#include "rows.glsl"

vec3 SkyLight() { return rows[light].rgb; }
vec3 SunLight() { return rows[light + 1u].rgb; }

// How much of a lamp's light arrives at a place, before its angle counts, and the way toward the lamp, 1 long. A lamp is its
// place, and 1 / the square of its reach.
float LampPartOf(vec4 lamp, vec3 at, out vec3 way)
{
    way = lamp.xyz - at;
    const float far = dot(way, way);
    way *= inversesqrt(max(far, 1e-8));
    return max(1.0 - far * lamp.w, 0.0);
}

// The share of fog at a corner, from what stands in gl_Position. It is not kept between 0 and 1 yet: a corner before the fog
// must not bend the rise behind it. The distance counts a little longer toward the edge of the picture, so all that stands
// together must take its fog from here.
float FogAt(vec4 screen) { return (length(screen.xyw) - rows[light].w) * rows[light + 1u].w; }

vec3 InFog(vec3 colour, float fog) { return mix(colour, rows[light + 2u].rgb, clamp(fog, 0.0, 1.0)); }

// The part of the shine that is left where a surface turns from the light, by the cosine of that angle: all of it up to 73
// degrees, nothing from 120 on, and no step in between.
float ShineEnd(float angle)
{
    const float low = clamp(angle + 0.5, 0.0, 1.0);
    return mix(low, 1.0, smoothstep(0.1, 0.3, angle));
}

// How bright the light is mirrored. `middle`: the cosine between the way that the spot faces and the way in the middle
// between the light and the eye.
float Shine(float middle, float power, float angle) { return pow(max(middle, 1e-4), power) * ShineEnd(angle); }
