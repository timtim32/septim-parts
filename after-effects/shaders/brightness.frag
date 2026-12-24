#version 450
#extension GL_GOOGLE_include_directive : require
// The eye gets used to the light: a picture that is bright as a whole gets darker, never brighter. With -DGLOW it also adds
// the glow of the game; without it for who draws a glow of its own.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    float upTo; // Light::upTo.
};
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(set = 1, binding = 1) uniform sampler2D average; // One pixel, from average.frag.
#ifdef GLOW
layout(set = 1, binding = 2) uniform sampler2D glow;
#endif
layout(location = 0) out vec4 colour;

void main()
{
    const vec3 used = texelFetch(average, ivec2(0), 0).rgb;
    vec3 seen = texture(picture, HERE).rgb * DarkerBy(used, upTo);
#ifdef GLOW
    seen += GlowAdds(texture(glow, HERE).rgb, used, upTo);
#endif
    colour = vec4(min(seen, 1.0), 1.0);
}
