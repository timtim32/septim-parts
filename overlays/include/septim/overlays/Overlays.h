// What a program gives to the shaders in overlays/shaders. Nothing here talks to a graphics card. A program in C++14
// can read this header. Everything is in the space of the mesh, unless it says otherwise.
#ifndef SEPTIM_OVERLAYS_OVERLAYS_H
#define SEPTIM_OVERLAYS_OVERLAYS_H

#include "septim/common/Frame.h"
#include "septim/things/Things.h"

#include <cstdint>

namespace septim
{
namespace overlays
{
// ---- Where the shaders look ----

// The locations of what a corner brings along; the same as those of `things`. This is for what has a vertex half of its
// own: small things and blood on a body.
using things::BONES;                       // Four bytes that are whole numbers from 0.
using things::FACING;                      // Three floats, 1 long. Only counts with a light.
using things::PICTURE_PLACE;               // Two floats. For blood on a body three: the last is the strength there.
using things::PLACE;                       // Three floats.
using things::WEIGHTS;                     // Three floats. Blood on a body only, as the next.
constexpr std::uint32_t CORNER_COLOUR = 7; // Four floats, or four bytes for 0 to 1. Mind the order: blue comes first in
                                           // the game's rows. Without CORNER_COLOURS it does not count.
// What does not count may point at anything in the row.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0;     // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET = 1; // Pictures with their samplers.
constexpr std::uint32_t PICTURE = 0;      // Of a small thing. Of a wall with holes: its own, for its alpha.
constexpr std::uint32_t BUMPS = 1;        // Of the thing. For glow, mirror and bending.
constexpr std::uint32_t OVER = 2;   // Glow: the pattern, or one white dot. Blood: the four stains. Mirror: a cube.
constexpr std::uint32_t SHIFTS = 1; // Of bent.frag: what bend.frag drew. PICTURE is the finished picture there.

// ---- The numbers of a draw ----

// What a small thing has; add them up.
constexpr std::uint32_t CORNER_COLOURS = 1;
constexpr std::uint32_t LIT = 2;            // Without it the light and the own colour do nothing.
constexpr std::uint32_t PICTURE_TURNED = 4; // The places in the picture go through Small::pictureTurned.

using common::NONE;

// Push constants, for both halves. For a flame, a spark, smoke, dust, a halo or a beam of light.
struct SmallNumbers
{
    float toScreen[4][4];       // Row by row; a result is a row times the place.
    std::uint32_t light = NONE; // From Rows::Put. NONE: there is no light, and what is lit only has its own colour.
    std::uint32_t small = NONE; // From Rows::Put. Only with LIT or PICTURE_TURNED.
    std::uint32_t has = 0;
    float cutOff = 0; // From CutOffFor. Only with HOLES.
};
static_assert(sizeof(SmallNumbers) == 80, "the shaders count on this");

using common::CutOffFor;

// Push constants for blood on a body, for both halves.
struct BloodNumbers
{
    float toScreen[4][4];
    std::uint32_t firstBone = NONE; // From Rows::PutBones: those of the body.
    float strength = 1;             // How fresh it is: 0 is gone.
    std::uint32_t quarter = 0;      // Of the picture: 0 left above, 1 right above, 2 left below, 3 right below.
};
static_assert(sizeof(BloodNumbers) == 76, "the shaders count on this");

// Glow, mirror, blood on a wall and bending are the thing itself once more. They take the vertex halves of `things`, so
// also its push constants, those of the thing with another row: `thing` is what Rows::Put below gave.
using ThingNumbers = things::Numbers;
constexpr std::uint32_t MOST_STAINS = 8;
// To add to `has`, for blood on a wall.
constexpr std::uint32_t HasStains(std::uint32_t count) { return count << 16; }

// ---- What stands in the rows ----

// The same as for things. Small things take no fog.
using common::Light;

struct Small
{
    float ownColour[3] = {0, 0, 0};
    float solid = 1;             // The alpha of what is lit and has no corner colours.
    float sunWay[3] = {0, 0, 1}; // Toward the sun, 1 long.
    float unused = 0;
    float pictureTurned[2][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}}; // For across and for down: times (across, down, 1).
};
static_assert(sizeof(Small) == 64, "the shaders count on this");

// All that follows is in the space of the thing, or of the body.

struct Glow
{
    float fill[4] = {0, 0, 0, 0}; // Colour, and how strong the pattern is.
    float edge[4] = {0, 0, 0, 0}; // Colour, which may be below 0, and how strong.
    // Across and down, in pictures. It repeats: keep it between 0 and 1, or after hours the pattern moves in steps.
    float patternMoved[2] = {0, 0};
    float edgeNarrow = 1; // Above 0. The higher, the thinner.
    float unused = 0;
    float eye[3] = {0, 0, 0}, unused2 = 0;
};
static_assert(sizeof(Glow) == 64, "the shaders count on this");

struct Mirror
{
    float toWorld[3][4]; // Row by row.
    float eye[3];        // In the world.
    float strength;      // Less far away.
};
static_assert(sizeof(Mirror) == 64, "the shaders count on this");

struct Stain
{
    float hit[3];               // Where it struck.
    float strength = 1;         // How fresh it is: 0 is gone.
    float right[3], unused = 0; // Of the picture on the wall, 1 long, as the next two.
    float down[3], unused2 = 0;
    float way[3];      // Where it flew to.
    float quarter = 0; // As in BloodNumbers: 0, 1, 2 or 3.
};
static_assert(sizeof(Stain) == 64, "the shaders count on this");

// `right` and `up` are those of the screen. For a thing that is scaled they are as long as its scale, otherwise 1.
struct Bending
{
    float right[3];
    float strength = 1;
    float up[3];
    float bumpsMoved = 0;     // Air only, in pictures. It repeats, as Glow::patternMoved.
    float eye[3], unused = 0; // Air only.
};
static_assert(sizeof(Bending) == 48, "the shaders count on this");

// See common::Rows. The bones and the light are the same rows as for things.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light.
    std::uint32_t Put(const Small& small) noexcept { return PutBytes(&small, sizeof(small)); }
    std::uint32_t Put(const Glow& glow) noexcept { return PutBytes(&glow, sizeof(glow)); }
    std::uint32_t Put(const Mirror& mirror) noexcept { return PutBytes(&mirror, sizeof(mirror)); }
    std::uint32_t Put(const Bending& bending) noexcept { return PutBytes(&bending, sizeof(bending)); }
    // Each one lies over those before it. NONE, with nothing written, without any or with more than MOST_STAINS.
    std::uint32_t Put(const Stain* stains, std::uint32_t count) noexcept
    {
        return stains && count > 0 && count <= MOST_STAINS ? PutBytes(stains, count * sizeof(Stain)) : NONE;
    }
};
} // namespace overlays
} // namespace septim

#endif
