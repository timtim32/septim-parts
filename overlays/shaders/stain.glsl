// One of the four stains in the picture of blood, at a place that goes from 0 to 1 over the stain. Beyond that its edge goes on.
// `right` and `below`: how far the place moves to the next pixels. They are given, as a stain may be skipped before this.
layout(set = 1, binding = 2) uniform sampler2D stains;

vec4 StainAt(vec2 place, vec2 right, vec2 below, uint quarter)
{
    const vec2 begin = vec2(quarter & 1u, quarter >> 1u);
    return textureGrad(stains, 0.5 * (begin + clamp(place, 0.0, 1.0)), 0.5 * right, 0.5 * below);
}
