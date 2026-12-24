#version 450
#extension GL_GOOGLE_include_directive : require
// Trunk and branches in the picture: light with bumps, shine and fog in one draw.
#include "numbers.glsl"
#include "light.glsl"
#include <openings.glsl>

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D bumps; // The way a pixel faces; in alpha how much it shines.
layout(location = 0) in vec2 at;
layout(location = 1) in vec2 shadeAndFog;
layout(location = 2) in vec3 spot;
layout(location = 3) in vec3 barkRight;
layout(location = 4) in vec3 barkUp;
layout(location = 5) in vec3 barkFacing;
layout(location = 0) out vec4 colour; // Its alpha is not written: leave it out of the pipeline's mask.

// A way measured against each of the three directions as they are. Between two corners those get shorter, which
// would make round bark too dark: so what comes out is made 1 long again.
vec3 InBark(vec3 way)
{
    const vec3 of = vec3(dot(barkRight, way), dot(barkUp, way), dot(barkFacing, way));
    return of * inversesqrt(max(dot(of, of), 1e-8));
}

// The part of the shine that is left where the bark turns from the sun, by the cosine of that angle: all of it up to 73
// degrees, nothing from 120 on, and no step in between.
float ShineEnd(float angle)
{
    const float low = clamp(angle + 0.5, 0.0, 1.0);
    return mix(low, 1.0, smoothstep(0.1, 0.3, angle));
}

void main()
{
    const vec4 bump = texture(bumps, at);
    vec3 faces = bump.xyz * 2.0 - 1.0; // Measured against the same three.
    faces *= inversesqrt(max(dot(faces, faces), 1e-8));

    const float sunLeft = SunLeft(spot).x, sun = dot(faces, InBark(SunWay()));
    vec3 light = SkyOn(barkFacing, spot, SkyLight()) + SunLight() * (max(sun, 0.0) * sunLeft);
    if (rows[tree + 3u].w > 0.0) // There is a lamp.
    {
        vec3 toLamp;
        const float part = LampPart(spot, toLamp);
        light += LampLight() * (part * max(dot(faces, InBark(toLamp)), 0.0) * LampLeft(spot));
    }
    vec3 all = texture(picture, at).rgb * shadeAndFog.x * light;

    const vec4 shine = rows[tree + 5u]; // Its light and power.
    if (shine.r + shine.g + shine.b > 0.0)
    {
        const vec3 toEye = Eye() - spot;
        const vec3 between = toEye * inversesqrt(max(dot(toEye, toEye), 1e-8)) + SunWay(); // InBark makes it 1 long.
        const float bright = pow(max(dot(faces, InBark(between)), 1e-4), shine.w) * ShineEnd(sun) * bump.a;
        all += min(bright * shine.rgb, 1.0) * sunLeft; // Over the bark: neither its colour nor its shade counts.
    }
    colour = vec4(InFog(all, shadeAndFog.y), 1.0);
}
