#version 450
#extension GL_GOOGLE_include_directive : require
// The picture made smaller: the plain mean of all that goes into a pixel, with what lies half in it for a half. Nothing is
// left out, or thin bright things would flicker. For a size that is not a whole number of times smaller too.
#include "where.glsl"
layout(push_constant) uniform Numbers { WHERE };
layout(set = 1, binding = 0) uniform sampler2D picture; // Smooth: one reading takes four pixels, each by its part.
layout(location = 0) out vec4 colour;

// Two pixels beside each other, of which the first is `i`: where to read them, and for how much they count together.
vec2 Two(float i, float from, float to, float size)
{
    const float first = max(min(to, i + 1.0) - max(from, i), 0.0), second = max(min(to, i + 2.0) - max(from, i + 1.0), 0.0);
    const float both = first + second;
    return vec2((i + 0.5 + second / max(both, 1e-6)) / size, both);
}

void main()
{
    const vec2 size = vec2(textureSize(picture, 0)), wide = size * pixel;
    const vec2 from = floor(gl_FragCoord.xy) * wide, to = from + wide;
    vec4 sum = vec4(0.0);
    float parts = 0.0;
    for (float y = floor(from.y); y < to.y; y += 2.0)
    {
        const vec2 down = Two(y, from.y, to.y, size.y);
        for (float x = floor(from.x); x < to.x; x += 2.0)
        {
            const vec2 across = Two(x, from.x, to.x, size.x);
            sum += textureLod(picture, vec2(across.x, down.x), 0.0) * (across.y * down.y);
            parts += across.y * down.y;
        }
    }
    colour = sum / parts;
}
