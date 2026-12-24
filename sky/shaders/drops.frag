#version 450
#extension GL_GOOGLE_include_directive : require
// Rain covers the screen many times over: keep this short.
#include "../../common/shaders/rows.glsl"
layout(push_constant) uniform Numbers
{
    layout(offset = 64) uint drops;
};
layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;
layout(location = 1) flat in float shown;
layout(location = 0) out vec4 colour;
#include <openings.glsl>

void main()
{
    const vec4 seen = textureLod(picture, at, 0.0); // Always the largest size.
    const float alpha = seen.a * shown;
    colour = vec4(min(seen.rgb + rows[drops + 5u].rgb, 1.0), alpha * DropsLeft(alpha, 1.0 / gl_FragCoord.w));
}
