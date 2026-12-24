#version 450
#extension GL_GOOGLE_include_directive : require
// Blood on a wall, or on any thing without bones: stains thrown on it, as by a slide projector. The vertex half is thing.vert of
// `things`. With -DHOLES the thing has holes in its picture, and there is no blood in them.
#include "over.glsl"
#include "stain.glsl"
#ifdef HOLES
layout(set = 1, binding = 0) uniform sampler2D picture;
#endif
layout(location = 0) out vec4 colour;

const uint MOST = 8u;
const float WIDE = 80.0, REACH = 256.0;

void main()
{
#ifdef HOLES
    const float own = texture(picture, atAndFog.xy).a;
#else
    const float own = 1.0;
#endif
    const vec3 facing = OneLong(facingThere), right = dFdx(spot), below = dFdy(spot);
    vec3 all = vec3(0.0);
    float strength = 0.0;
    const uint count = min(has >> 16, MOST);
    for (uint i = 0u; i < count; ++i)
    {
        // `Stain` in septim/overlays/Overlays.h.
        const vec4 hit = rows[thing + 4u * i], way = rows[thing + 4u * i + 3u];
        const mat2x3 sides = mat2x3(rows[thing + 4u * i + 1u].xyz, rows[thing + 4u * i + 2u].xyz);
        const vec3 from = spot - hit.xyz;
        // All of it on a side that looks to where the blood came from; soon nothing where it looks the other way.
        const float turned = 1.0 - clamp(dot(facing, way.xyz), 0.0, 1.0), twice = turned * turned, four = twice * twice;
        const float left = hit.w * max(1.0 - abs(dot(from, way.xyz)) / REACH, 0.0) * four * four * twice;
        if (!(left > 0.0))
            continue;
        const vec4 stain = StainAt(from * sides / WIDE + 0.5, right * sides / WIDE, below * sides / WIDE, uint(way.w));
        const float part = left * stain.a;
        all = mix(all, stain.rgb, part);
        strength += part;
    }
    colour = vec4(all, min(strength, 1.0) * own);
    if (!(colour.a > 0.0))
        discard;
}
