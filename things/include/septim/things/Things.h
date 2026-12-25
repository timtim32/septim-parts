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
constexpr std::uint32_t GLOW = 2; // Only for a shader with -DGLOW.
// The two more of a shader with -DSKIN. Where a body part has none: 0.5 everywhere for the tone, 0.25 for the detail.
constexpr std::uint32_t FACE_TONE = 8;
constexpr std::uint32_t FACE_DETAIL = 9;
// The two more of a shader with -DHAIR. The band is one picture for all hair, that the program loads from the game; it
// repeats.
constexpr std::uint32_t LAYER = 8;
constexpr std::uint32_t BAND = 9;
// The two more of a shader with -DCROWNS: the shadow of tree crowns. The mask does not repeat and the pattern does. The
// compiler can be given another place for the two: -DCROWN_BINDING=n, and the pattern comes behind it.
constexpr std::uint32_t CROWN_MASK = 10;
constexpr std::uint32_t CROWN_PATTERN = 11;
constexpr std::uint32_t MIRROR = 1; // Of mirror.frag, in place of BUMPS: a cube.

// ---- The numbers of a draw ----

// What a thing has; add them up. What it has not, costs next to nothing.
constexpr std::uint32_t CORNER_COLOURS = 1;
constexpr std::uint32_t FOG = 2;
constexpr std::uint32_t SHINE = 4; // A shader with -DSKIN looks at it only with -DSHINY too.

// Lamps in one draw. A shader has room for as many as its -DLAMPS says, and skips what is not there.
constexpr std::uint32_t MOST_LAMPS = 8;
constexpr std::uint32_t HasLamps(std::uint32_t count) { return count << 16; }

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
using common::TurnedCrowns; // From common::TurnedCrownsOf.

// One for each thing.
struct Thing
{
    float sunWay[3];     // Toward the sun, 1 long.
    float solid = 1;     // Less while it fades in or out: the alpha that comes out.
    float eye[3];        // Only with SHINE, for skin, or for a stone with depth.
    float shinePower;    // Only with SHINE.
    float ownLight[3];   // Only with a glow picture. Own light without one belongs in the light of the sky.
                         // With HAIR: the hair colour, where 0.5 changes nothing.
    float shineLeft = 1; // How much of the shine of the sun and of all lamps is left, 0 to 1. Their light stays.
};
static_assert(sizeof(Thing) == 48, "the shaders count on this");

// In place of Thing, for the mirror over an eye. In the space of the world, or in any other that does not turn with the
// head.
struct Mirror
{
    float toWorld[3][4]; // From the space of the thing. Row by row, as in Numbers.
    float eye[3];        // Of who looks.
    float strength;
    float middle[3], unused1; // Of the ball that this eye is.
    float light[3], unused2;
};
static_assert(sizeof(Mirror) == 96, "the shaders count on this");

struct Lamp
{
    float place[3], fade; // From LampFade.
    float light[3], unused;
};
static_assert(sizeof(Lamp) == 32, "the shaders count on this");

using common::LampFade; // From its reach.

using common::MOST_BONES;
using common::NONE;

// See common::Rows. The bones that it holds serve the shaders of `shadows` as well.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light.
    // A thing and the lamps that shine on it, at most MOST_LAMPS. NONE, with nothing written, with more. `crowns`: for
    // a shader with -DCROWNS, which looks for it right behind as many lamps as HasLamps says.
    std::uint32_t Put(const Thing& thing, const Lamp* lamps = nullptr, std::uint32_t count = 0,
                      const TurnedCrowns* crowns = nullptr) noexcept
    {
        return count > MOST_LAMPS || (count > 0 && !lamps)
                   ? NONE
                   : PutBytes(&thing, sizeof(thing), lamps, count * sizeof(Lamp), crowns);
    }
    std::uint32_t Put(const Mirror& mirror) noexcept { return PutBytes(&mirror, sizeof(mirror)); }
};
} // namespace things
} // namespace septim

#endif
