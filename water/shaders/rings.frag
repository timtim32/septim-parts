#version 450
// How a sheet of rings leans. For rain it runs over from the waves; compiled with -DWADING it is the rings alone.
#include "leaning.glsl"

layout(set = 1, binding = 0) uniform sampler2D sheet; // From rings_step.frag. Not smoothed.
#ifndef WADING
layout(set = 1, binding = 1) uniform sampler2D waves; // From waves.frag, or anything like it. Smoothed, and it repeats.
#endif

layout(push_constant) uniform Rings
{
    float show;
    float share;
};

layout(location = 0) out vec4 leaning;

float At(ivec2 at)
{
    const ivec2 side = textureSize(sheet, 0);
    return texelFetch(sheet, (at + side) % side, 0).x;
}

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);
    vec2 sum = vec2(0.0); // After Sobel. With it the rain leans as in the game, without any further number.
    for (int i = -1; i <= 1; ++i)
        sum += (2.0 - abs(float(i))) * vec2(At(at + ivec2(1, i)) - At(at + ivec2(-1, i)), At(at + ivec2(i, 1)) - At(at + ivec2(i, -1)));
    leaning = Leaning(sum * show);
#ifndef WADING
    leaning = mix(textureLod(waves, gl_FragCoord.xy / vec2(textureSize(sheet, 0)), 0.0), leaning, share);
#endif
}
