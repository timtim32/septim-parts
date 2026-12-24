// What a program gives to the shaders in things/shaders. Nothing here talks to a graphics card. A program in C++14 can
// read this header. Everything is in the space of the thing, or of the body, unless it says otherwise.
#ifndef SEPTIM_THINGS_THINGS_H
#define SEPTIM_THINGS_THINGS_H

#include "septim/common/Frame.h"

#include <cstdint>

namespace septim
{
namespace things
{
// ---- Where the shaders look ----

// The locations of what a corner brings along; `geometry` says where they stand in a row. The first four are those of
// `shadows`.
constexpr std::uint32_t PLACE = 0;         // Three floats.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two floats.
constexpr std::uint32_t WEIGHTS = 2;       // Three floats. Bodies only.
constexpr std::uint32_t BONES = 3;         // Four bytes that are whole numbers from 0. Bodies only.
constexpr std::uint32_t FACING = 4;        // Three floats, 1 long, as the next two.
constexpr std::uint32_t RIGHT = 5;
constexpr std::uint32_t UP = 6;
constexpr std::uint32_t CORNER_COLOUR = 7; // Three floats. Without CORNER_COLOURS it may point at anything in the row.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0; // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET = 1;
constexpr std::uint32_t PICTURE = 0; // Bindings, each with its sampler.
constexpr std::uint32_t BUMPS = 1;

// ---- The numbers of a draw ----

// What a thing has; add them up. What it has not, costs next to nothing.
constexpr std::uint32_t CORNER_COLOURS = 1;
constexpr std::uint32_t FOG = 2;
constexpr std::uint32_t SHINE = 4;

// Push constants, for both halves.
struct Numbers
{
    float toScreen[4][4]; // Row by row; a result is a row times the place.
    std::uint32_t light;  // From Rows::Put, as the next.
    std::uint32_t thing;
    std::uint32_t firstBone; // From Rows::PutBones. Bodies only.
    std::uint32_t has;
    float cutOff; // From CutOffFor. Only with HOLES.
};
static_assert(sizeof(Numbers) == 84, "the shaders count on this");

using common::CutOffFor;

// ---- What stands in the rows ----

// One for all things in the same place and light.
using common::Light;
using common::SetFog;

// One for each thing.
struct Thing
{
    float sunWay[3]; // Toward the sun, 1 long.
    float solid = 1; // Less while it fades in or out: the alpha that comes out.
    float eye[3];    // Only with SHINE, as the next.
    float shinePower;
};
static_assert(sizeof(Thing) == 32, "the shaders count on this");

using common::MOST_BONES;
using common::NONE;

// See common::Rows. The bones that it holds serve the shaders of `shadows` as well.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light.
    std::uint32_t Put(const Thing& thing) noexcept { return PutBytes(&thing, sizeof(thing)); }
};
} // namespace things
} // namespace septim

#endif
