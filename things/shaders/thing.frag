#version 450
#extension GL_GOOGLE_include_directive : require
// A thing or a body in the picture: light with bumps, shine, lamps, glow and fog, all in one draw. Compile it with -DHOLES for
// a draw with a cut-off, and without for all others, so that the card can leave out early what lies behind. With -DGLOW it has
// a glow picture. For -DLAMPS, -DMATT, -DDEPTH, -DFINE, -DSKIN, -DSHINY and -DHAIR see numbers.glsl.
// With -DADDED it is for a draw that is added on top of another one of the same thing: with more lamps, or with shine alone. It
// leaves out all that must count once for a pixel, so the light of the sky, and fades out in the fog.
// With -DCROWNS the shadow of tree crowns lies over it: less of the light of the sun, its shine and its edge on skin, and of nothing else.
#if defined(DEPTH) && (defined(HOLES) || defined(SKIN))
#error "The alpha of a stone with depth is a height: it makes no holes and is no skin."
#endif
#if defined(HAIR) && (defined(FINE) || defined(DEPTH) || defined(SKIN) || defined(GLOW) || defined(MATT))
#error "Hair goes with LAMPS, HOLES and ADDED alone."
#endif
#if defined(SHINY) && (!defined(SKIN) || defined(MATT))
#error "SHINY is for skin alone, and not with MATT: any other thing can shine without it."
#endif
#if defined(HAIR) && defined(CROWNS)
#error "Hair does not have the shadow of tree crowns."
#endif
#if defined(FINE) && defined(MATT)
#error "Leave out MATT: with FINE a thing without shine takes no less room."
#endif
#include "numbers.glsl"
#include "../../common/shaders/light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D bumps; // The way a spot faces; in alpha how much it shines.
#ifdef GLOW
layout(set = 1, binding = 2) uniform sampler2D glow; // Where the thing gives light of its own.
#endif
#ifdef SKIN
layout(set = 1, binding = 8) uniform sampler2D faceTone;   // Added to the colour, or taken away.
layout(set = 1, binding = 9) uniform sampler2D faceDetail; // Times the colour.
#endif
#ifdef HAIR
layout(set = 1, binding = 8) uniform sampler2D layer; // Lies over the colour, by its alpha.
layout(set = 1, binding = 9) uniform sampler2D band;  // How strong the shine of the sun is, in its alpha.
#endif
#ifdef CROWNS
#include "../../common/shaders/crowns.glsl"
#ifndef CROWN_BINDING
#define CROWN_BINDING 10
#endif
layout(set = 1, binding = CROWN_BINDING) uniform sampler2D crownMask;
layout(set = 1, binding = CROWN_BINDING + 1) uniform sampler2D crownPattern;
#endif
layout(location = 0) in vec3 atAndFog;
layout(location = 1) in vec3 tint;
layout(location = 2) in vec3 spot;
layout(location = 3) in vec3 facingThere;
#ifdef FINE
layout(location = 4) in vec3 rightThere;
layout(location = 5) in vec3 upThere;
#else
layout(location = 4) in vec3 sunWay;
layout(location = 5) in vec3 sunMiddle;
#if LAMPS > 0
layout(location = 6) in vec3 lampWays[WAYS * LAMPS];
#endif
#ifdef EYE_WAY
layout(location = 6 + WAYS * LAMPS) in vec3 eyeWay;
#endif
#endif
layout(location = 0) out vec4 colour; // Its alpha counts only for a thing that mixes.
#include <openings.glsl>

// How this surface sees a light: the way toward it, and the one in the middle between it and the eye, of any length.
struct Ways
{
    vec3 to, middle;
};

#ifdef FINE
// Between the corners right, up and facing get shorter, each in its own measure: so each is made 1 long again first.
vec3 SeenHere(vec3 way)
{
    return OneLong(vec3(dot(OneLong(rightThere), way), dot(OneLong(upThere), way), dot(OneLong(facingThere), way)));
}
vec3 EyeWay() { return SeenHere(Eye() - spot); }
Ways WaysTo(vec3 light) { return Ways(SeenHere(light), SeenHere(OneLong(light) + OneLong(Eye() - spot))); }
Ways SunWays() { return WaysTo(SunWay()); }
Ways LampWays(int lamp) { return WaysTo(LampPlace(lamp).xyz - spot); }
#else
// As the corners give them. The one to the sun is not made 1 long again: spread over a round thing with few corners, this is the
// light that the game shows. For a lamp it is a direction only, and all its strength comes from its distance: a floor with few
// corners would be dark right under a lamp.
Ways SunWays() { return Ways(sunWay, sunMiddle); }
#if LAMPS > 0
#ifdef LAMPS_SHINE
Ways LampWays(int lamp) { return Ways(OneLong(lampWays[2 * lamp]), lampWays[2 * lamp + 1]); }
#else
Ways LampWays(int lamp) { return Ways(OneLong(lampWays[lamp]), vec3(0.0)); }
#endif
#endif
#ifdef EYE_WAY
vec3 EyeWay() { return OneLong(eyeWay); }
#endif
#endif

// Where the pictures are read.
vec2 PicturePlace()
{
    vec2 at = atAndFog.xy;
#ifdef DEPTH
    // The front of the stone slides toward the eye and the bottom of a joint away from it, at most 2 hundredths of the picture.
    // The height is read once, where nothing has moved yet.
    const float height = texture(picture, at).a;
    at += (height - 0.5) * 0.04 * EyeWay().xy;
#endif
    return at;
}

struct Spot
{
    vec3 faces;   // 1 long, as its surface sees it.
    float shines; // 0 to 1.
#ifdef HAIR
    vec3 dye; // What the hair colour does here: 1 is nothing.
#endif
};

// What a light gives more because of where the eye is, wherever that light itself stands: on skin a soft one along the edge.
float Edge(Spot s)
{
#ifdef SKIN
    const float away = 1.0 - max(dot(s.faces, EyeWay()), 0.0);
    return 0.5 * away * away * away;
#else
    return 0.0;
#endif
}

#ifdef HAIR
// The shine of hair runs across the locks in bands. For that it is smoother than its bumps. It depends on how much the hair looks
// to the light and how much to the middle between light and eye.
vec3 Bands(Spot s, Ways ways, bool lamp)
{
    const vec3 soft = OneLong(s.faces + vec3(0.0, 0.0, 2.0));
    const vec2 first = max(vec2(dot(soft, ways.to), dot(soft, ways.middle)), 0.0);
    if (lamp)
        return vec3(0.7 * pow(1.0 - min(abs(first.x - first.y), 1.0), 30.0));
    // The second one lies 3 degrees further from the right, and has the colour of the hair.
    const vec3 leans = OneLong(soft - vec3(0.05, 0.0, 0.0));
    const vec2 second = max(vec2(dot(leans, ways.to), dot(leans, ways.middle)), 0.0);
    return 0.7 * textureLod(band, first, 0.0).a + s.dye * textureLod(band, second, 0.0).a;
}
#endif

// What one light gives here, before a shadow takes its share.
struct Shed
{
    vec3 light, shine;
};

// `strength`: what arrives of the light.
Shed ShedOn(Spot s, Ways ways, vec3 strength, float edge, bool shines, bool lamp)
{
    const float angle = dot(s.faces, ways.to);
    Shed shed = Shed(strength * (max(angle, 0.0) + edge), vec3(0.0));
#ifdef HAIR
    // None where the surface looks away, whatever its bumps say.
    shed.shine = strength * (ShineLeft() * s.shines * max(ways.to.z, 0.0)) * Bands(s, ways, lamp);
#else
    if (shines)
    {
        const float seen = dot(s.faces, OneLong(ways.middle));
        const float turned = angle * inversesqrt(max(dot(ways.to, ways.to), 1e-12));
        shed.shine = min(strength * (ShineLeft() * Shine(seen, ShinePower(), turned) * s.shines), 1.0);
    }
#endif
    return shed;
}

void main()
{
    Begin();
#ifdef CROWNS
    const Leaves leaves = LeavesAt(Crowns(), OnFlat(Crowns(), spot)); // Where the corner is drawn, after its bones.
#endif
    const vec2 at = PicturePlace();
    vec4 seen = texture(picture, at);
#ifdef DEPTH
    seen.a = 1.0;
#endif
#ifdef SKIN
    seen.rgb = max(seen.rgb + 2.0 * texture(faceTone, at).rgb - 1.0, 0.0) * 4.0 * texture(faceDetail, at).rgb;
#endif
#ifdef HOLES
    if (!(seen.a > cutOff))
        discard;
#endif
    const vec4 bump = texture(bumps, at);
    const vec3 leans = bump.xyz * 2.0 - 1.0;
    const vec3 faces = leans * inversesqrt(max(dot(leans, leans), 1e-8));
#ifdef HAIR
    const vec4 over = texture(layer, at);
    seen.rgb = mix(seen.rgb, over.rgb, over.a);
    // The green of a corner says how much it is hair: a ribbon keeps its colour, and has no bands.
    const Spot s = Spot(faces, bump.a * tint.g, 2.0 * mix(vec3(0.5), OwnLight(), tint.g));
    seen.rgb *= s.dye;
#else
    const Spot s = Spot(faces, bump.a);
    seen.rgb *= tint;
#endif

    const float edge = Edge(s);
    Shed sun = ShedOn(s, SunWays(), SunLight(), edge, Shines(), false);
    const float left = SunLeft(spot, sun.light + sun.shine);
    sun.light *= left;
#ifdef CROWNS
    const vec3 crownsLeft = CrownsLeftAt(Crowns(), leaves, crownMask, crownPattern);
    sun.light *= crownsLeft;
    sun.shine *= crownsLeft; // It has been held at 1 already.
#endif
    vec3 light = sun.light;
#ifndef ADDED
    light += SkyOn(facingThere, spot, SkyLight()) + MoreLight(gl_FrontFacing ? facingThere : -facingThere, spot);
#endif
    vec3 shine = sun.shine * left;
#if LAMPS > 0
    // Over all that there is room for: a loop of a fixed length is written out by the compiler, and is much quicker on some cards.
    for (int i = 0; i < LAMPS; ++i)
    {
        if (i >= LampCount())
            continue;
        vec3 unused;
        const float part = LampPartOf(LampPlace(i), spot, unused);
        if (part > 0.0)
        {
            const Shed lamp = ShedOn(s, LampWays(i), LampLight(i) * part, edge, WAYS == 2 && Shines(), true);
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
    const vec3 all = seen.rgb * light + shine; // Shine does not take the colour.
#ifdef ADDED
    colour = vec4(all * (1.0 - clamp(atAndFog.z, 0.0, 1.0)), seen.a * Solid());
#else
    colour = vec4(InFog(all, atAndFog.z), seen.a * Solid());
    End(sun.light, light, left, 1.0 / gl_FragCoord.w);
#endif
}
