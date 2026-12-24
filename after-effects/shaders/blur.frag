#version 450
#extension GL_GOOGLE_include_directive : require
// A blur in one direction: draw it across, and then once more down. The numbers say how: `Blur` in
// septim/after_effects/AfterEffects.h.
#include "where.glsl"
layout(push_constant) uniform Numbers
{
    WHERE
    vec2 way;
    float middle;
    uint count;
    vec2 pairs[12]; // On both sides: how far along the way, and how much it counts.
};
layout(set = 1, binding = 0) uniform sampler2D picture; // Smooth, and its edge goes on.
layout(location = 0) out vec4 colour;

void main()
{
    const vec2 here = HERE;
    vec3 sum = middle * textureLod(picture, here, 0.0).rgb;
    for (uint i = 0u; i < min(count, 12u); ++i)
    {
        const vec2 far = way * pairs[i].x;
        sum += pairs[i].y * (textureLod(picture, here - far, 0.0).rgb + textureLod(picture, here + far, 0.0).rgb);
    }
    colour = vec4(sum, 1.0);
}
