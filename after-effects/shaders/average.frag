#version 450
#extension GL_GOOGLE_include_directive : require
// The average colour that the eye is used to, one pixel, kept from one picture to the next: read the last one, write the new one.
#include "mean.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    float left; // AverageLeft. 0 for the first picture.
    float size; // So many pixels of `now` across and down hold this picture, from the first one on.
    float longest; // The average is held no longer than this. 0 and less count as 1.
};
layout(set = 1, binding = 0) uniform sampler2D now; // This picture, made smaller.
layout(set = 1, binding = 1) uniform sampler2D was; // What came out last time.
layout(location = INTO) out vec4 colour;

bool Sound(vec3 a) { return !any(isnan(a)) && !any(isinf(a)); }

void main()
{
    const vec3 fresh = Mean(now, vec2(0.0), vec2(size)).rgb,
               old = left > 0.0 ? texelFetch(was, ivec2(0), 0).rgb : vec3(0.0);
    // One pixel that is no number would otherwise stay in the average for ever.
    vec3 to = Sound(fresh) ? mix(fresh, old, left) : old;
    if (!Sound(to))
        to = vec3(0.0);
    const float far = length(to), most = max(longest > 0.0 ? longest : 1.0, 0.01);
    colour = vec4(to * (clamp(far, 0.01, most) / max(far, 1e-6)), 1.0);
}
