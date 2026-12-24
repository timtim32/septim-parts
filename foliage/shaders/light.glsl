// The light on a tree and the fog before it, for leaves and trunks alike.

vec3 SkyLight() { return rows[light].rgb; }
vec3 SunLight() { return rows[light + 1u].rgb; }
vec3 LampLight() { return rows[tree + 2u].rgb; }

vec3 SunWay() { return rows[tree].xyz; } // Toward the sun, 1 long.
vec3 Eye() { return rows[tree + 1u].xyz; }

// How much of the lamp's light arrives at a place, before its angle counts, and the way toward the lamp, 1 long.
float LampPart(vec3 at, out vec3 way)
{
    const vec4 lamp = rows[tree + 3u]; // Its place, and 1 / the square of its reach.
    way = lamp.xyz - at;
    const float far = dot(way, way);
    way *= inversesqrt(max(far, 1e-8));
    return max(1.0 - far * lamp.w, 0.0);
}

// The share of fog at a corner, from what stands in gl_Position. It is not kept between 0 and 1 yet: a corner before the fog
// must not bend the rise behind it. The distance counts a little longer toward the edge of the picture, as for all that stands
// around the tree.
float FogAt(vec4 screen) { return (length(screen.xyw) - rows[light].w) * rows[light + 1u].w; }

vec3 InFog(vec3 colour, float fog) { return mix(colour, rows[light + 2u].rgb, clamp(fog, 0.0, 1.0)); }
