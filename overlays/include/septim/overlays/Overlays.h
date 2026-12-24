// What a program gives to the shaders in overlays/shaders. Nothing here talks to a graphics card. A program in C++14
// can read this header. Everything is in the space of the mesh, unless it says otherwise.
#ifndef SEPTIM_OVERLAYS_OVERLAYS_H
#define SEPTIM_OVERLAYS_OVERLAYS_H

#include "septim/common/Frame.h"

#include <cstdint>

namespace septim
{
namespace overlays
{
// ---- Where the shaders look ----

// The locations of what a corner brings along; the same as those of `things`.
constexpr std::uint32_t PLACE = 0;         // Three floats.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two floats.
constexpr std::uint32_t FACING = 4;        // Three floats, 1 long. Only counts with a light.
constexpr std::uint32_t CORNER_COLOUR = 7; // Four floats, or four bytes for 0 to 1. Mind the order: blue comes first in
                                           // the game's rows. Without CORNER_COLOURS it does not count.
// What does not count may point at anything in the row.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0;     // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET = 1; // Binding 0: the picture with its sampler.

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

// See common::Rows.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light.
    std::uint32_t Put(const Small& small) noexcept { return PutBytes(&small, sizeof(small)); }
};
} // namespace overlays
} // namespace septim

#endif
