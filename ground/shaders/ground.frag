#version 450
#extension GL_GOOGLE_include_directive : require
// A piece of ground in one draw: all its layers, sun, sky, lamps and glow, the blend to the far ground, and fog. For -DLAYERS and
// -DLAMPS see numbers.glsl. With -DGLOW layers can have a glow picture, and with -DFAR the piece goes over into the far ground. With
// -DCROWNS the shadow of tree crowns lies over the piece, and not over the far picture. With -DLIGHT_STOPS all light but glow stops
// at 1.
#include "numbers.glsl"
#include "../../common/shaders/light.glsl"
#include "pictures.glsl"

// Of each layer, the lowest first: its colour, its bumps and its glow.
layout(set = 1, binding = 1) uniform texture2D colour1;
layout(set = 1, binding = 2) uniform texture2D bumps1;
layout(set = 1, binding = 3) uniform texture2D glow1;
#define LAYER(n, first)                                                    \
    layout(set = 1, binding = first) uniform texture2D colour##n;          \
    layout(set = 1, binding = first + 1) uniform texture2D bumps##n;       \
    layout(set = 1, binding = first + 2) uniform texture2D glow##n;
LAYER(2, 4)
LAYER(3, 7)
LAYER(4, 10)
LAYER(5, 13)
LAYER(6, 16)
LAYER(7, 19)
LAYER(8, 22)
LAYER(9, 25)
#ifdef CROWNS
#include "../../common/shaders/crowns.glsl"
#ifndef CROWN_BINDING
#define CROWN_BINDING 31
#endif
layout(set = 1, binding = CROWN_BINDING) uniform texture2D crownMask;
layout(set = 1, binding = CROWN_BINDING + 1) uniform texture2D crownPattern;
#endif

layout(location = 0) in vec3 atAndFog;
layout(location = 1) in vec3 tint;
layout(location = 2) in vec3 spot;
layout(location = 3) in vec3 facingThere;
layout(location = 4) in vec3 sunWay;
#if LAMPS > 0
layout(location = 5) in vec3 rightThere;
layout(location = 6) in vec3 upThere;
#endif
#if LAYERS > 1
layout(location = 7) in vec4 weights[WEIGHTS];
#endif
layout(location = 0) out vec4 colour;
#include <openings.glsl>

// Less than this of a layer counts as none.
const float LEAST = 1.0 / 510.0;

// What is the same for all layers of this pixel, worked out once.
At at;
vec3 around, sun; // The light of the sky with what a program adds, and that of the sun after its shadow.
#if LAMPS > 0
vec3 lampWays[LAMPS], lamps[LAMPS]; // For each lamp the way to it, and what arrives of its light after its shadow.
#endif

// What has been laid so far, from the top down: so a layer that is covered is never read.
float open = 1.0; // How much of what lies below still shows.
vec3 laid = vec3(0.0), sunLaid = vec3(0.0), lightLaid = vec3(0.0);

void Lay(texture2D colours, texture2D bumps, texture2D glow, int layer, float weight)
{
    const float share = open * weight;
    if ((layers & (1u << layer)) == 0u || share < LEAST)
        return;
    open -= share;
    const vec3 faces = Faces(bumps, at);
    const vec3 bySun = sun * max(dot(faces, sunWay), 0.0);
    vec3 light = around + bySun;
#if LAMPS > 0
    // Over all that there is room for, dark ones too: a loop of a fixed length is written out, and what it reads stays at hand.
    for (int i = 0; i < LAMPS; ++i)
        light += lamps[i] * max(dot(faces, lampWays[i]), 0.0);
#endif
    light = STOPPED(max(light, 0.0)); // The sky can take away in a dark place, but never more than there is.
#ifdef GLOW
    if ((layers & (0x10000u << layer)) != 0u)
        light += Read(glow, at).rgb;
#endif
    laid += share * light * tint * Read(colours, at).rgb;
    sunLaid += share * STOPPED(bySun);
    lightLaid += share * light;
}

void main()
{
    Begin();
    at = AtPlace(atAndFog.xy);
    const vec3 sunThere = SunLight();
    const vec3 left = SunLeft(spot, sunThere);
    sun = sunThere * left;
    around = SkyOn(facingThere, spot, SkyLight()) + MoreLight(facingThere, spot);
#ifdef CROWNS
    const At leaves = AtPlace(InCrownPattern(Crowns(), spot.xy));
#endif

#ifdef FAR
    const vec4 square = rows[piece + 1u]; // Its middle, where the far ground begins, and how fast it comes.
    const vec4 inFar = rows[piece + 2u];  // Where the piece lies in the far picture, and how large it is there.
    const At farAt = At(inFar.xy + at.place * inFar.z, at.across * inFar.z, at.down * inFar.z);
    const float far = clamp((distance(spot.xy, square.xy) - square.z) * square.w, 0.0, 1.0);
    if (far > 0.0)
    {
        // Seen from above, for the whole piece alike. The corner colour is in the picture already. Light stops as in hills.frag.
        const vec3 bySun = STOPPED(sun * max(dot(Faces(farBumps, farAt), SunWay()), 0.0));
        const vec3 light = STOPPED(max(around + bySun, 0.0));
        laid = far * light * FarColour(farAt);
        sunLaid = far * bySun;
        lightLaid = far * light;
        open = 1.0 - far;
    }
#endif

#ifdef CROWNS
    if (open > 0.0)
    {
        const vec2 dots = vec2(textureSize(sampler2D(crownMask, everyPicture), 0));
        const float mask = textureLod(sampler2D(crownMask, everyPicture), InCrownMask(Crowns(), spot.xy, dots), 0.0).r;
        if (mask > 0.0)
            sun *= CrownsLeft(Crowns(), mask, Read(crownPattern, leaves).rgb);
    }
#endif

#if LAMPS > 0
    for (int i = 0; i < LAMPS; ++i)
    {
        lampWays[i] = lamps[i] = vec3(0.0);
        if (i >= LampCount())
            continue;
        const vec4 lamp = LampPlace(i);
        const vec3 way = lamp.xyz - spot;
        lampWays[i] = OneLong(vec3(dot(rightThere, way), dot(upThere, way), dot(facingThere, way)));
        // Straight down to nothing at the end of its reach, and not round as on things.
        lamps[i] = LampLight(i) * max(1.0 - length(way) * lamp.w, 0.0);
        lamps[i] *= LampLeft(i, spot, lamps[i]);
    }
#endif

#if LAYERS > 8
    Lay(colour9, bumps9, glow9, 8, weights[1].w);
#endif
#if LAYERS > 7
    Lay(colour8, bumps8, glow8, 7, weights[1].z);
#endif
#if LAYERS > 6
    Lay(colour7, bumps7, glow7, 6, weights[1].y);
#endif
#if LAYERS > 5
    Lay(colour6, bumps6, glow6, 5, weights[1].x);
#endif
#if LAYERS > 4
    Lay(colour5, bumps5, glow5, 4, weights[0].w);
#endif
#if LAYERS > 3
    Lay(colour4, bumps4, glow4, 3, weights[0].z);
#endif
#if LAYERS > 2
    Lay(colour3, bumps3, glow3, 2, weights[0].y);
#endif
#if LAYERS > 1
    Lay(colour2, bumps2, glow2, 1, weights[0].x);
#endif
    Lay(colour1, bumps1, glow1, 0, 1.0);

    colour = vec4(InFog(laid, atAndFog.z), 1.0);
    End(sunLaid, lightLaid, left, 1.0 / gl_FragCoord.w);
}
