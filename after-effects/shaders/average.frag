#version 450
#extension GL_GOOGLE_include_directive : require
// The average colour that the eye is used to, one pixel, kept from one picture to the next: read the last one, write the new one.
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    float left; // AverageLeft. 0 for the first picture.
};
layout(set = 1, binding = 0) uniform sampler2D now; // This picture, made smaller to one pixel.
layout(set = 1, binding = 1) uniform sampler2D was; // What came out last time.
layout(location = 0) out vec4 colour;

bool Sound(vec3 a) { return !any(isnan(a)) && !any(isinf(a)); }

void main()
{
    const vec3 fresh = texelFetch(now, ivec2(0), 0).rgb, old = left > 0.0 ? texelFetch(was, ivec2(0), 0).rgb : vec3(0.0);
    // One pixel that is no number would otherwise stay in the average for ever.
    vec3 to = Sound(fresh) ? mix(fresh, old, left) : old;
    if (!Sound(to))
        to = vec3(0.0);
    const float size = length(to);
    colour = vec4(to * (clamp(size, 0.01, 1.0) / max(size, 1e-6)), 1.0);
}
