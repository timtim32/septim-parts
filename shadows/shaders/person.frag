#version 450
#extension GL_GOOGLE_include_directive : require
// Lays the shadow of one person on the finished picture. What comes out is mixed as: this colour, and what is there
// times this alpha. See "The shadow of a person" in README.md.
layout(push_constant) uniform Numbers // PersonNumbers in septim/shadows/People.h.
{
    uint shadow;
    uint light;
    uint on;
};
#include "../../common/shaders/light.glsl"

const uint GROUND = 1u, HIMSELF = 2u, NO_FOG = 0xFFFFFFFFu;

layout(set = 1, binding = 0) uniform sampler2D worldDepth;
layout(set = 1, binding = 1) uniform sampler2D outline;
layout(set = 1, binding = 2) uniform sampler2D veils;
layout(location = 0) in vec2 screen;
layout(location = 0) out vec4 colour;

// Four rows from `first` on, times a place.
vec4 Times(uint first, vec4 place)
{
    return vec4(dot(rows[first], place), dot(rows[first + 1u], place), dot(rows[first + 2u], place),
                dot(rows[first + 3u], place));
}

// How much of the lamp arrives at a place in the outline, smoothly between its four nearest dots.
float Lit(vec2 at, float deep, float side, bool veiled)
{
    const vec2 dots = at * side - 0.5, first = floor(dots), part = dots - first;
    const vec2 between = (first + 1.0) / side; // Right between the four, so that every card reads the same ones.
    vec4 four = vec4(greaterThanEqual(textureGather(outline, between), vec4(deep)));
    if (veiled)
        four *= textureGather(veils, between);
    return mix(mix(four.w, four.z, part.x), mix(four.x, four.y, part.x), part.y);
}

void main()
{
    const float depth = texelFetch(worldDepth, ivec2(gl_FragCoord.xy), 0).r;
    if (depth >= 1.0)
        discard;
    const vec4 from = Times(shadow, vec4(screen, depth, 1.0));
    const float far = 1.0 / from.w; // What was the fourth number of gl_Position.
    vec3 place = from.xyz * far;

    const vec4 lamp = rows[shadow + 8u], how = rows[shadow + 9u], more = rows[shadow + 10u];
    const vec3 way = place - lamp.xyz;
    float loss = how.x * (1.0 - dot(way, way) * lamp.w);
    if (!(loss > 0.0) || place.z < how.w)
        discard;
    if (on == HIMSELF)
        place -= normalize(way) * how.z;

    const vec4 there = Times(shadow + 4u, vec4(place, 1.0));
    if (!(there.w > 0.0) || there.z < 0.0) // On the side of the lamp.
        discard;
    const vec2 at = vec2(0.5 + 0.5 * there.x / there.w, 0.5 - 0.5 * there.y / there.w) + 0.5 / more.x;
    if (any(lessThan(at, vec2(0.0))) || any(greaterThan(at, vec2(1.0))))
        discard;
    const float deep = there.z / there.w;
    const bool veiled = more.y > 0.0 && on != HIMSELF; // A veil does not shade who wears it.
    float lit = 0.0;
    if (how.y > 0.0)
    {
        // Evenly over a round spot that is as wide as the edge must be soft.
        const int LOOKS = 16;
        for (int i = 0; i < LOOKS; ++i)
        {
            const float angle = 2.3999632 * float(i);
            lit += Lit(at + how.y / there.w * sqrt((float(i) + 0.5) / float(LOOKS)) * vec2(cos(angle), sin(angle)),
                       deep, more.x, veiled);
        }
        lit /= float(LOOKS);
    }
    else
        lit = Lit(at, deep, more.x, veiled);

    const float fog = light == NO_FOG ? 0.0 : clamp(FogAt(vec4(screen * far, 0.0, far)), 0.0, 1.0);
    loss *= (1.0 - lit) * (1.0 - fog);
    if (!(loss > 0.0))
        discard;
    // The fog of the ground lies over the shadow: what the share takes from it is given back.
    colour = vec4(on == GROUND ? loss * fog * rows[light + 2u].rgb : vec3(0.0), 1.0 - loss);
}
