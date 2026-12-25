// The shadow that the crowns of trees lay over all that stands below them: a picture of leaves, that takes light of the sun away. It
// knows neither the trees nor where the sun is. `crowns` is the row of `Crowns` in septim/common/Frame.h.
//
// Two pictures of the program belong to it, both flat on the world. The mask lies once over the loaded square, and its red says how
// much crown there is above a place. The pattern of leaves repeats.
//
// A pixel half with a sampler for each picture calls LeavesAt before a pixel can be left out, and then CrownsLeftAt. One that has its
// samplers apart reads the two pictures itself, and gives CrownsLeft what it read.
#include "rows.glsl"

// Where to read the mask, which is `dots` wide and high: smooth, and in its largest size. Held half a dot inside its edges, so it does
// not matter whether its sampler repeats. North is at the top.
vec2 InCrownMask(uint crowns, vec2 place, vec2 dots)
{
    const vec4 square = rows[crowns];
    const vec2 at = (place - square.xy) * square.z;
    return clamp(vec2(at.x, 1.0 - at.y), 0.5 / dots, 1.0 - 0.5 / dots);
}

// Where to read the pattern: smooth, also between the sizes, repeating in both directions, and with samples for a surface seen on edge.
// It lies the other way round than the mask: down goes north.
vec2 InCrownPattern(uint crowns, vec2 place)
{
    const vec4 leaves = rows[crowns + 1u];
    return (place + leaves.xy) * leaves.z;
}

// What is left of the red, green and blue of the sun. Where the mask is 0 it is all, and the pattern need not be read.
vec3 CrownsLeft(uint crowns, float mask, vec3 pattern) { return 1.0 + rows[crowns].w * mask * (pattern - 1.0); }

// Where a place lies on the flat, from the middle of its thing, for a thing that stands turned in the world: `crowns` is then the row of a
// TurnedCrowns.
vec2 OnFlat(uint crowns, vec3 place) { return vec2(dot(rows[crowns + 2u].xyz, place), dot(rows[crowns + 3u].xyz, place)); }

// How the place changes to the pixels beside this one is only known as long as none of them has been left out.
struct Leaves
{
    vec2 place, at, across, down;
};
Leaves LeavesAt(uint crowns, vec2 place)
{
    const vec2 at = InCrownPattern(crowns, place);
    return Leaves(place, at, dFdx(at), dFdy(at));
}

vec3 CrownsLeftAt(uint crowns, Leaves leaves, sampler2D mask, sampler2D pattern)
{
    const float there = textureLod(mask, InCrownMask(crowns, leaves.place, vec2(textureSize(mask, 0))), 0.0).r;
    return there > 0.0 ? CrownsLeft(crowns, there, textureGrad(pattern, leaves.at, leaves.across, leaves.down).rgb) : vec3(1.0);
}
