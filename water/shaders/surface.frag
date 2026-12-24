#version 450
#extension GL_GOOGLE_include_directive : require
// Water and lava, seen from above or below. See surface_numbers.glsl for the words that say which.
#include "surface_numbers.glsl"
#if defined(SHORE) || defined(WADES)
#define HOLES
#endif

layout(location = 0) in vec3 at;
layout(location = 1) in vec3 onScreen;

layout(location = 0) out vec4 colour;

// Only the largest size of a picture is read. The program gives samplers that read smoothly.
#if defined(CAVE)
layout(set = 1, binding = 0) uniform samplerCube mirrorPicture;
#elif !defined(NO_MIRROR) && !defined(UNDER) && !defined(LAVA)
#define MIRROR
layout(set = 1, binding = 0) uniform sampler2D mirrorPicture; // Held at its edge.
#endif
#ifndef FAR
layout(set = 1, binding = 1) uniform sampler2D wavePicture; // Repeats.
#endif
#ifdef OWN
layout(set = 1, binding = 2) uniform sampler2D ownPicture; // Repeats.
#endif
#ifdef SHORE
layout(set = 1, binding = 3) uniform sampler2D depthPicture; // Held at its edge, as the next.
#endif
#ifdef WADES
layout(set = 1, binding = 4) uniform sampler2D ringPicture;
#endif

const float END = 8192.0;         // From here on there are no waves and no own picture.
const float PATCH = 1.0 / 1024.0; // Of who wades: 1 / WADING_SIZE.

float To01(float x) { return clamp(x, 0.0, 1.0); }
float Fifth(float x) { return x * x * x * x * x; }

vec3 WaveAt(vec2 place)
{
#ifdef FAR
    return vec3(0.0, 0.0, 1.0);
#else
    return textureLod(wavePicture, place, 0.0).xyz * 2.0 - 1.0;
#endif
}
vec3 Calm(vec3 wave, float calm) { return vec3(wave.xy * calm, wave.z); }

vec3 MirrorPicture(vec2 place)
{
#ifdef MIRROR
    return textureLod(mirrorPicture, place, 0.0).rgb;
#else
    return vec3(0.0);
#endif
}

vec3 CavePicture(vec3 way)
{
#ifdef CAVE
    return textureLod(mirrorPicture, way, 0.0).rgb;
#else
    return vec3(0.0);
#endif
}

float Glint(vec3 mirrored) { return pow(max(dot(mirrored, SunWay()), 1e-6), SunPower()); }

float Thinner(float alpha, float depth)
{
    const float dry = 1.0 - To01((depth - 0.2) / 0.35);
    return (1.0 - dry * dry * dry) * mix(0.25, alpha, depth);
}

// The own picture lies on the waves, and is moved a little by them.
vec3 WithOwn(vec3 colour, vec2 place, vec3 facing, float left)
{
#ifdef OWN
    return mix(colour, textureLod(ownPicture, place + 0.1 * facing.xy, 0.0).rgb, OwnShare() * left);
#else
    return colour;
#endif
}

vec3 PlainLava(vec3 facing, vec2 place, float left)
{
    return WithOwn(mix(Deep(), Shallow(), To01(2.0 * facing.y)), place, facing, left);
}

#include <openings.glsl> // Of the program, or else the one in this folder.

void main()
{
    Begin();

    const float level = length(at.xy), far = max(length(at), 1e-3), left = To01(1.0 - level / END);
    const vec3 toEye = -at / far;
    const vec2 place = WavePlace(at.xy);

#ifdef FAR
    const vec3 facing = vec3(0.0, 0.0, 1.0);
#else
    vec3 leans = WavesAt(place, at, left * left);
#ifdef WADES
    // The rings get their share after the distance has calmed the waves, so they are not calmed themselves.
    const vec2 inPatch = (at.xy - fromEye.xy) * PATCH;
    const float inside = (ringSize - 2.0 * length(inPatch)) / max(ringSize, 1e-6);
    leans = mix(leans, textureLod(ringPicture, inPatch + 0.5, 0.0).xyz * 2.0 - 1.0, clamp(inside, 0.0, 0.9) * ringShare);
#endif
    const vec3 facing = leans * inversesqrt(max(dot(leans, leans), 1e-12));
#endif

    // From below a spot always mirrors fully, and that comes out by itself.
    const float up = dot(toEye, facing);
    const float mirrors = mix(Fifth(1.0 - max(up, 0.0)), 1.0, StraightOn());

    float depth = 1.0;
#ifdef UNDER
    float alpha = mix(0.75, 1.0, To01((far - 1.0) / 400.0));
#else
    float alpha = max(mirrors, LeastAlpha());
#endif
#ifdef SHORE
    depth = textureLod(depthPicture, DepthPlace(at.xy), 0.0).r;
    alpha = ShoreLeft(alpha, depth, at);
#endif
#ifdef WADES
    if (inside <= 0.0)
        discard;
#endif

#ifdef LAVA
    vec3 seen = LavaAt(facing, at, place, left);
#else
#ifdef UNDER
    const float shallow = max(-up, 0.0);
#else
    const float shallow = max(up, 0.0);
#endif
    vec3 seen = mix(Deep(), Shallow(), shallow);
    const vec3 mirrored = 2.0 * up * facing - toEye;
#if defined(CAVE)
    // The file is made for the way back.
    seen += mirrors * MirrorStrength() * Tint() * (1.0 + Tint()) * CaveAt(-mirrored);
#elif defined(MIRROR)
    // Read where a place a little to the side, the way in which the spot leans, is seen.
#ifdef FAR
    const vec3 screen = onScreen;
#else
    const vec2 aside = facing.xy * (4.0 + 2496.0 * min(level / 5000.0, 1.0));
    const vec3 screen = onScreen + toScreen[0].xyw * aside.x + toScreen[1].xyw * aside.y;
#endif
    const vec2 mirrorPlace = 0.5 * screen.xy / max(screen.z, 1e-3) + 0.5; // It stands upside down.
    seen = mix(seen, mix(Tint(), MirrorAt(mirrorPlace), MirrorStrength()), mirrors);
#else
    seen += mirrors * MirrorStrength() * mix(Tint(), seen, MirrorStrength());
#endif
#ifndef CAVE
    if (SunPower() > 0.0)
        seen += SunSpot(mirrored, facing, mirrors) * SunLeft(at);
#endif
#ifndef MIRROR
    seen = min(seen, vec3(1.0));
#endif
    seen = WithOwn(seen, place, facing, left);
    const vec4 foam = FoamAt(at, place, facing, depth);
    seen = mix(seen, foam.rgb, foam.a);
    alpha = mix(alpha, 1.0, foam.a);
#endif

#ifdef HOLES
    if (alpha <= 0.0 || alpha < low || alpha >= high)
        discard;
#endif

    // By the true distance, and not as for things.
    seen = mix(seen, FogColour(), To01((far - FogStart()) * FogRise()));
#ifdef LAVA
    seen = LavaEnd(seen, left);
#endif
    colour = vec4(seen, alpha);
    End(seen, alpha, mirrors, facing, far);
}
