#version 450
#extension GL_GOOGLE_include_directive : require
// Leaves in the picture. Sky, sun and lamp stay apart until here, where a shadow can take its share.
#include "numbers.glsl"
#include "light.glsl"
#include "leaf_light.glsl"

layout(set = 1, binding = 0) uniform sampler2D picture;
layout(location = 0) in vec2 at;
layout(location = 1) in vec4 parts;
layout(location = 2) in vec2 through;
layout(location = 3) in vec3 spot;
layout(location = 0) out vec4 colour; // Its alpha is not written: leave it out of the pipeline's mask.
#include <openings.glsl>

void main()
{
    Begin();
    const vec4 seen = texture(picture, at);
    if (!(seen.a > cutOff))
        discard;
    const vec3 direct = SunLight() * parts.y, warm = SunLight() * (through.x + through.y * WARM);
    const vec2 left = SunLeft(spot, direct + warm);
    const vec3 light = SkyLight() * parts.x + direct * left.x + warm * left.y + LampLight() * parts.z;
    colour = vec4(InFog(seen.rgb * light, parts.w), 1.0);
}
