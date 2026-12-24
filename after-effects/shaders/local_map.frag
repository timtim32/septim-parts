#version 450
#extension GL_GOOGLE_include_directive : require
// A piece of the local map, as if drawn on paper. Once for each piece.
#include "functions.glsl"
#include "where.glsl"
layout(push_constant) uniform Numbers { WHERE };
layout(set = 1, binding = 0) uniform sampler2D picture; // The place from above.
layout(set = 1, binding = 1) uniform sampler2D lines;   // The same without trees and water, as large as what is drawn here.
layout(set = 1, binding = 2) uniform sampler2D paper;
layout(location = 0) out vec4 colour;

vec4 Beside(int x, int y)
{
    return texelFetch(lines, clamp(ivec2(gl_FragCoord.xy) + ivec2(x, y), ivec2(0), textureSize(lines, 0) - 1), 0);
}

void main()
{
    const vec4 leftAbove = Beside(-1, -1), above = Beside(0, -1), rightAbove = Beside(1, -1), left = Beside(-1, 0), right = Beside(1, 0),
               leftBelow = Beside(-1, 1), below = Beside(0, 1), rightBelow = Beside(1, 1);
    const vec4 across = rightAbove + 2.0 * right + rightBelow - leftAbove - 2.0 * left - leftBelow,
               down = leftBelow + 2.0 * below + rightBelow - leftAbove - 2.0 * above - rightAbove;
    colour = vec4(MapLines(MapGround(texture(picture, HERE).rgb, texture(paper, HERE).rgb), across, down), 1.0);
}
