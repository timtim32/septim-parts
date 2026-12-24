#version 450
#extension GL_GOOGLE_include_directive : require
// See small.vert. With -DHOLES what is not above the cut-off is left out.
#ifdef HOLES
#include "small.glsl"
#endif

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;
layout(location = 1) in vec4 tint;
layout(location = 0) out vec4 colour;
#include <openings.glsl>

void main()
{
    const vec4 seen = texture(picture, at) * tint;
#ifdef HOLES
    if (!(seen.a > cutOff))
        discard;
#endif
    colour = SmallThing(seen, 1.0 / gl_FragCoord.w);
}
