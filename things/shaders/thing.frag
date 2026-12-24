#version 450
#extension GL_GOOGLE_include_directive : require
// A thing or a body in the picture: light with bumps, shine and fog. Compile it with -DHOLES for a draw with a cut-off, and
// without for all others, so that the card can leave out early what lies behind.
#include "numbers.glsl"
#include "../../common/shaders/light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D bumps; // The way a spot faces; in alpha how much it shines.
layout(location = 0) in vec3 atAndFog;
layout(location = 1) in vec3 tint;
layout(location = 2) in vec3 spot;
layout(location = 3) in vec3 facingThere;
layout(location = 4) in vec3 sunWay;
layout(location = 5) in vec3 sunMiddle;
layout(location = 0) out vec4 colour; // Its alpha counts only for a thing that mixes.
#include <openings.glsl>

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
Shed ShedOn(Spot s, vec3 way, vec3 middle, vec3 strength)
{
    // Not made 1 long again: spread over a round thing with few corners, this is the light that the game shows.
    const float angle = dot(s.faces, way);
    Shed shed = Shed(strength * max(angle, 0.0), vec3(0.0));
    if (Has(SHINE))
    {
        const float seen = dot(s.faces, middle) * inversesqrt(max(dot(middle, middle), 1e-12));
        const float turned = angle * inversesqrt(max(dot(way, way), 1e-12));
        shed.shine = min(strength * (Shine(seen, ShinePower(), turned) * s.shines), 1.0);
    }
    return shed;
}

void main()
{
    Begin();
    const vec4 seen = texture(picture, atAndFog.xy);
#ifdef HOLES
    if (!(seen.a > cutOff))
        discard;
#endif
    const vec4 bump = texture(bumps, atAndFog.xy);
    const vec3 leans = bump.xyz * 2.0 - 1.0;
    const Spot s = Spot(leans * inversesqrt(max(dot(leans, leans), 1e-8)), bump.a);

    Shed sun = ShedOn(s, sunWay, sunMiddle, SunLight());
    const float left = SunLeft(spot, sun.light + sun.shine);
    sun.light *= left;
    vec3 light = SkyOn(facingThere, spot, SkyLight()) + MoreLight(facingThere, spot) + sun.light;
    const vec3 shine = sun.shine * left;
    light = max(light, 0.0); // The sky can take away in a dark place, but never more than there is.
    const vec3 all = seen.rgb * tint * light + shine; // Shine takes neither the colour nor the tint.
    colour = vec4(InFog(all, atAndFog.z), seen.a * Solid());
    End(sun.light, light);
}
