#version 450
#extension GL_GOOGLE_include_directive : require
// What of the small picture goes into the glow. With -DOLDER for the older glow.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
#ifdef OLDER
    float more;
#else
    float limit;
    float times;
#endif
};
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) out vec4 colour;

void main()
{
    const vec4 seen = texture(picture, HERE);
#ifdef OLDER
    colour = vec4(OlderBrightPart(seen, more), 1.0);
#else
    colour = vec4(BrightPart(seen.rgb, limit, times), 1.0);
#endif
}
