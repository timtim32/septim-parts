#version 450
// One step of the rings: every dot is pulled towards its four neighbours. Compiled with -DWADING the sheet goes along with who
// wades, and is flat towards its edge.
#include "../../common/shaders/rows.glsl"

layout(set = 1, binding = 0) uniform sampler2D sheet; // The last one: height and speed. Not smoothed.

layout(push_constant) uniform Step
{
    float pull, speedToHeight, left;
    float size;
    ivec2 moved;
    float height;
    uint firstRow, presses;
};

layout(location = 0) out vec2 next;

vec2 Last(ivec2 at)
{
    const ivec2 side = textureSize(sheet, 0);
#ifdef WADING
    at += moved;
    return any(lessThan(at, ivec2(0))) || any(greaterThanEqual(at, side)) ? vec2(0.0) : texelFetch(sheet, at, 0).xy;
#else
    return texelFetch(sheet, (at + side) % side, 0).xy;
#endif
}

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
        away -= way * clamp(dot(away, way) / max(dot(way, way), 1e-6), 0.0, 1.0);
        const float far = length(away);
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
