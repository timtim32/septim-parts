#version 450
// One step of the rings: every dot is pulled towards its four neighbours. Compiled with -DWADING the sheet goes along with who
// wades, by parts of a dot, and is flat towards its edge.
#include "../../common/shaders/rows.glsl"

layout(set = 1, binding = 0) uniform sampler2D sheet; // The last one: height and speed. Not smoothed.

layout(push_constant) uniform Step
{
    float pull, speedToHeight, left;
    float size;
    vec2 moved;
    float height;
    uint firstRow, presses;
};

layout(location = 0) out vec2 next;

#ifdef WADING
vec2 Dot(ivec2 at)
{
    return any(lessThan(at, ivec2(0))) || any(greaterThanEqual(at, textureSize(sheet, 0))) ? vec2(0.0) : texelFetch(sheet, at, 0).xy;
}

// Between the four dots around. Who stands still has moved by 0, and that gives the dot itself.
vec2 Last(ivec2 at)
{
    const vec2 whole = floor(moved), part = moved - whole;
    at += ivec2(whole);
    return mix(mix(Dot(at), Dot(at + ivec2(1, 0)), part.x), mix(Dot(at + ivec2(0, 1)), Dot(at + ivec2(1, 1)), part.x), part.y);
}
#else
vec2 Last(ivec2 at)
{
    const ivec2 side = textureSize(sheet, 0);
    return texelFetch(sheet, (at + side) % side, 0).xy;
}
#endif

void main()
{
    const ivec2 at = ivec2(gl_FragCoord.xy);
    const vec2 last = Last(at);
    const float around = Last(at + ivec2(1, 0)).x + Last(at - ivec2(1, 0)).x + Last(at + ivec2(0, 1)).x + Last(at - ivec2(0, 1)).x;
    const float speed = last.y + pull * (around - 4.0 * last.x);
    next = vec2(last.x + speed * speedToHeight, speed) * left;

    const float side = float(textureSize(sheet, 0).x);
    for (uint i = 0u; i < presses; ++i)
    {
        const vec4 press = rows[firstRow + i];
        vec2 away = gl_FragCoord.xy - press.xy;
#ifdef WADING
        const vec2 way = press.zw - press.xy;
        const float along = dot(away, way) / max(dot(way, way), 1e-6);
        if (along < 0.0 || along > 1.0) // Straight ends.
            continue;
        const float far = length(away - way * along);
#else
        away = abs(away - side * round(away / side)); // A square. Over the edge it comes in at the other side.
        const float far = max(away.x, away.y);
#endif
        if (far < size)
            next = vec2(height, 0.0);
    }
#ifdef WADING
    next *= 1.0 - smoothstep(0.4, 0.5, length(gl_FragCoord.xy / side - 0.5));
#endif
}
