#version 450
#extension GL_GOOGLE_include_directive : require
// A tree that is one flat picture: holes, one light for the whole tree, and fog. For a tree card, and with -DFAR for far trees, which take
// no shadow of the sun and no light of the sky by direction.
#include "flat_numbers.glsl"
#include "../../common/shaders/light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture; // Its edge goes on and it does not repeat.
layout(location = 0) in vec3 atAndFog;
layout(location = 1) flat in vec4 bySunAndCutOff;
#ifndef FAR
layout(location = 2) in vec3 spot;
layout(location = 3) flat in vec3 up;
#endif
layout(location = 0) out vec4 colour; // Its alpha is not written: leave it out of the pipeline's mask.
#include <openings.glsl>

// The picture is read this part of a size sharper than a card does by itself, as in the recordings. Without it a far wood is thinner and
// less clear. The sampler must not do the same once more.
#ifdef FAR
const float SHARPER = -0.75;
#else
const float SHARPER = -0.25;
#endif

void main()
{
    Begin();
    const vec4 seen = texture(picture, atAndFog.xy, SHARPER);
    if (!(seen.a > bySunAndCutOff.w))
        discard;
#ifdef FAR
    const float left = 1.0;
    const vec3 sun = bySunAndCutOff.rgb, light = SkyLight() + sun;
#else
    const float left = SunLeft(spot, bySunAndCutOff.rgb).x;
    const vec3 sun = bySunAndCutOff.rgb * left, light = SkyOn(up, spot, SkyLight()) + sun;
#endif
    colour = vec4(InFog(seen.rgb * light, atAndFog.z), 1.0);
    End(sun, light, left, 1.0 / gl_FragCoord.w);
}
