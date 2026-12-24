#version 450
#extension GL_GOOGLE_include_directive : require
// A thing or a body in the picture: light with bumps, shine, lamps, glow and fog, all in one draw. Compile it with -DHOLES for
// a draw with a cut-off, and without for all others, so that the card can leave out early what lies behind. With -DGLOW it has
// a glow picture. For -DLAMPS, -DMATT and -DDEPTH see numbers.glsl.
// With -DADDED it is for a draw that is added on top of another one of the same thing: with more lamps, or with shine alone. It
// leaves out all that must count once for a pixel, so the light of the sky, and fades out in the fog.
#if defined(HOLES) && defined(DEPTH)
#error "The alpha of a stone with depth is a height and makes no holes."
#endif
#include "numbers.glsl"
#include "../../common/shaders/light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D bumps; // The way a spot faces; in alpha how much it shines.
#ifdef GLOW
layout(set = 1, binding = 2) uniform sampler2D glow; // Where the thing gives light of its own.
#endif
layout(location = 0) in vec3 atAndFog;
layout(location = 1) in vec3 tint;
layout(location = 2) in vec3 spot;
layout(location = 3) in vec3 facingThere;
layout(location = 4) in vec3 sunWay;
layout(location = 5) in vec3 sunMiddle;
#if LAMPS > 0
layout(location = 6) in vec3 lampWays[WAYS * LAMPS];
#endif
#ifdef DEPTH
layout(location = 6 + WAYS * LAMPS) in vec3 eyeWay;
#endif
layout(location = 0) out vec4 colour; // Its alpha counts only for a thing that mixes.
#include <openings.glsl>

// Where the pictures are read.
vec2 PicturePlace()
{
    vec2 at = atAndFog.xy;
#ifdef DEPTH
    // The front of the stone slides toward the eye and the bottom of a joint away from it, at most 2 hundredths of the picture.
    // The height is read once, where nothing has moved yet.
    const float height = texture(picture, at).a;
    at += (height - 0.5) * 0.04 * inversesqrt(max(dot(eyeWay, eyeWay), 1e-12)) * eyeWay.xy;
#endif
    return at;
}

struct Spot
{
    vec3 faces;   // 1 long, as its surface sees it.
    float shines; // 0 to 1.
};

// What one light gives here, before a shadow takes its share.
struct Shed
{
    vec3 light, shine;
};

// `strength`: what arrives of the light. `way` and `middle` as the corners give them.
Shed ShedOn(Spot s, vec3 way, vec3 middle, vec3 strength, bool shines)
{
    // Not made 1 long again: spread over a round thing with few corners, this is the light that the game shows.
    const float angle = dot(s.faces, way);
    Shed shed = Shed(strength * max(angle, 0.0), vec3(0.0));
    if (shines)
    {
        const float seen = dot(s.faces, middle) * inversesqrt(max(dot(middle, middle), 1e-12));
        const float turned = angle * inversesqrt(max(dot(way, way), 1e-12));
        shed.shine = min(strength * (ShineLeft() * Shine(seen, ShinePower(), turned) * s.shines), 1.0);
    }
    return shed;
}

void main()
{
    Begin();
    const vec2 at = PicturePlace();
    vec4 seen = texture(picture, at);
#ifdef DEPTH
    seen.a = 1.0;
#endif
#ifdef HOLES
    if (!(seen.a > cutOff))
        discard;
#endif
    const vec4 bump = texture(bumps, at);
    const vec3 leans = bump.xyz * 2.0 - 1.0;
    const Spot s = Spot(leans * inversesqrt(max(dot(leans, leans), 1e-8)), bump.a);

    Shed sun = ShedOn(s, sunWay, sunMiddle, SunLight(), Has(SHINE));
    const float left = SunLeft(spot, sun.light + sun.shine);
    sun.light *= left;
    vec3 light = sun.light;
#ifndef ADDED
    light += SkyOn(facingThere, spot, SkyLight()) + MoreLight(gl_FrontFacing ? facingThere : -facingThere, spot);
#endif
    vec3 shine = sun.shine * left;
#if LAMPS > 0
    for (int i = 0; i < LAMPS && i < LampCount(); ++i)
    {
        vec3 unused;
        const float part = LampPartOf(LampPlace(i), spot, unused);
        if (part > 0.0)
        {
#ifdef MATT
            const Shed lamp = ShedOn(s, lampWays[i], vec3(0.0), LampLight(i) * part, false);
#else
            const Shed lamp = ShedOn(s, lampWays[2 * i], lampWays[2 * i + 1], LampLight(i) * part, Has(SHINE));
#endif
            const float lampLeft = LampLeft(i, spot, lamp.light + lamp.shine);
            light += lamp.light * lampLeft;
            shine += lamp.shine * lampLeft;
        }
    }
#endif
    light = max(light, 0.0); // The sky can take away in a dark place, but never more than there is.
#ifdef GLOW
    light += OwnLight() * texture(glow, at).rgb;
#endif
    const vec3 all = seen.rgb * tint * light + shine; // Shine takes neither the colour nor the tint.
#ifdef ADDED
    colour = vec4(all * (1.0 - clamp(atAndFog.z, 0.0, 1.0)), seen.a * Solid());
#else
    colour = vec4(InFog(all, atAndFog.z), seen.a * Solid());
    End(sun.light, light, left, 1.0 / gl_FragCoord.w);
#endif
}
