#version 450
#extension GL_GOOGLE_include_directive : require
// The picture made smaller: the plain mean of all that goes into a pixel. Nothing is left out, or thin bright things would
// flicker. For a size that is not a whole number of times smaller too. With -DBRIGHT it also gives the bright part of what
// it made, for the glow of the game, as its second colour.
#include "functions.glsl"
#include "mean.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
#ifdef BRIGHT
    float limit;
    float times;
#endif
};
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = INTO) out vec4 colour;
#ifdef BRIGHT
layout(location = 1) out vec4 bright;
#endif

void main()
{
    const vec2 wide = vec2(textureSize(picture, 0)) * pixel, from = floor(gl_FragCoord.xy) * wide;
    colour = Mean(picture, from, from + wide);
#ifdef BRIGHT
    bright = vec4(BrightPart(colour.rgb, limit, times), 1.0);
#endif
}
