#version 450
#extension GL_GOOGLE_include_directive : require
// Grass: a picture with holes, the light of the sky and of the sun, and fog. What comes out is mixed over what is there. With -DCROWNS
// the shadow of tree crowns lies over it.
#include "grass_numbers.glsl"
#include "../../common/shaders/light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
#ifdef CROWNS
#include "../../common/shaders/crowns.glsl"
layout(set = 1, binding = 1) uniform sampler2D crownMask;
layout(set = 1, binding = 2) uniform sampler2D crownPattern;
#endif

layout(location = 0) in vec4 atAndFade;
layout(location = 1) in vec3 bySun;
layout(location = 2) in vec3 spot;
layout(location = 0) out vec4 colour;
#include <openings.glsl>

void main()
{
    Begin();
#ifdef CROWNS
    // How the place changes to the pixels beside this one is only known as long as none of them has been left out.
    const vec2 leaves = InCrownPattern(Crowns(), spot.xy), across = dFdx(leaves), down = dFdy(leaves);
#endif
    const vec4 seen = texture(picture, atAndFade.xy);
    if (!(seen.a > cutOff))
        discard;
    const vec3 left = SunLeft(spot, bySun);
    vec3 sun = bySun * left;
#ifdef CROWNS
    // By where this spot of the blade is, and not by where the tuft stands: one tuft can be half in the light.
    const float mask = textureLod(crownMask, InCrownMask(Crowns(), spot.xy, vec2(textureSize(crownMask, 0))), 0.0).r;
    if (mask > 0.0)
        sun *= CrownsLeft(Crowns(), mask, textureGrad(crownPattern, leaves, across, down).rgb);
#endif
    // The part of the sky takes neither the corner colour nor the brightness of the tuft.
    const vec3 light = max(SkyLight() + sun, 0.0);
    // Solid as far as the picture goes: only a tuft that comes or goes lets something through.
    colour = vec4(InFog(seen.rgb * light, atAndFade.w), atAndFade.z);
    End(sun, light, left, 1.0 / gl_FragCoord.w);
}
