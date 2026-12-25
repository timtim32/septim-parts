// What a program gives to the shaders in ground/shaders. Nothing here talks to a graphics card. A program in C++14 can
// read this header.
#ifndef SEPTIM_GROUND_GROUND_H
#define SEPTIM_GROUND_GROUND_H

#include "septim/common/Frame.h"

#include <algorithm>
#include <cstdint>

namespace septim
{
namespace ground
{
// ---- Where the shaders look ----

// The locations of what a corner brings along. The far ground reads the first two only.
constexpr std::uint32_t PLACE = 0;         // Three floats.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two floats.
constexpr std::uint32_t FACING = 4;        // Three floats, 1 long, as the next two.
constexpr std::uint32_t RIGHT = 5;
constexpr std::uint32_t UP = 6;
constexpr std::uint32_t CORNER_COLOUR = 7; // Three floats.
// How much each layer above the lowest covers of what lies below it, 0 to 1: four numbers each, in the order of the
// layers. The second four only for shaders with room for more than five layers. The card can make them out of one byte
// each.
constexpr std::uint32_t WEIGHTS = 8;
constexpr std::uint32_t MORE_WEIGHTS = 9;

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0; // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET = 1;
constexpr std::uint32_t SAMPLER = 0; // One for all pictures, which are bound without a sampler of their own.
// The pictures of a layer, 0 for the lowest. A shader only looks at those of the layers that it has room for, and at
// glow only with -DGLOW.
constexpr std::uint32_t ColourOf(std::uint32_t layer) { return 1 + 3 * layer; }
constexpr std::uint32_t BumpsOf(std::uint32_t layer) { return 2 + 3 * layer; }
constexpr std::uint32_t GlowOf(std::uint32_t layer) { return 3 + 3 * layer; }
constexpr std::uint32_t FAR_COLOUR = 28; // For the far ground, and for ground with -DFAR.
constexpr std::uint32_t FAR_BUMPS = 29;
constexpr std::uint32_t FAR_NOISE = 30;
// Only with -DCROWNS. The compiler can be given another place for the two: -DCROWN_BINDING=n, and the pattern comes
// behind it.
constexpr std::uint32_t CROWN_MASK = 31;
constexpr std::uint32_t CROWN_PATTERN = 32;

// ---- The numbers of a draw ----

constexpr std::uint32_t FOG = 1;
constexpr std::uint32_t MOST_LAYERS = 9; // With the lowest.
constexpr std::uint32_t MOST_LAMPS = 8;
constexpr std::uint32_t HasLamps(std::uint32_t count) { return count << 16; }
// For `layers`; add them up.
constexpr std::uint32_t HasLayer(std::uint32_t layer) { return 1u << layer; }
constexpr std::uint32_t HasGlow(std::uint32_t layer) { return 0x10000u << layer; }

// Push constants, for both halves.
struct Numbers
{
    float toScreen[4][4]; // Row by row; a result is a row times the place.
    std::uint32_t light;  // From Rows::Put, as the next.
    std::uint32_t piece;  // A Piece, or Hills for the far ground.
    std::uint32_t has;
    std::uint32_t layers; // Not for the far ground.
};
static_assert(sizeof(Numbers) == 80, "the shaders count on this");

// ---- What stands in the rows ----

using common::Crowns; // From common::CrownsOf.
using common::Light;  // One for all that lies under one sky.
using common::NONE;
using common::SetFog;

// One for each piece of ground.
struct Piece
{
    float sunWay[3]; // Toward the sun, 1 long.
    float crowns;    // Only with -DCROWNS: the row of Crowns, from Rows::Put. SetCrowns fills it in.
    // From here on only with -DFAR. All in the space of the piece.
    float middle[2];         // Of the loaded square, on the flat.
    float farStart, farRise; // From SetFar.
    float inFar[2];          // Where picture place 0, 0 of the piece lies in the far picture,
    float farSize, unused2;  // and how much of it a step of 1 there is.
};
static_assert(sizeof(Piece) == 48, "the shaders count on this");

// No far ground up to `begins` from the middle of the loaded square, and nothing else beyond `full`.
inline void SetFar(Piece& piece, float begins, float full) noexcept
{
    piece.farStart = begins;
    piece.farRise = 1 / std::max(full - begins, 1e-3f);
}

// For a Piece or a Grass. Many can share one row: all that have their places in the same space.
template <class T> void SetCrowns(T& to, std::uint32_t row) noexcept { to.crowns = static_cast<float>(row); }

struct Lamp
{
    float place[3], perUnit; // 1 / its reach. On things it is another number, as a lamp falls off in another way there.
    float light[3], unused;
};
static_assert(sizeof(Lamp) == 32, "the shaders count on this");

// One for all squares of far ground, or one for each when they have a space of their own.
struct Hills
{
    float sunWay[3];
    float loweredBy; // What lies inside the square below. 0 in the mirror of water.
    float middle[2]; // Of the loaded square.
    float half[2];   // Of its width, less a little, so that the corners on its edge stay where they are.
    float leftOut;   // Only with -DMIRROR: half the width of what is left out in the middle.
    float unused[3];
};
static_assert(sizeof(Hills) == 48, "the shaders count on this");

// ---- Grass, see Grass.h ----

struct GrassNumbers
{
    float toScreen[4][4];
    std::uint32_t light; // For grass, the light of the sun times the number that the weather has for it.
    std::uint32_t grass; // From Rows::Put.
    std::uint32_t has;   // FOG.
    float cutOff;        // From common::CutOffFor.
};
static_assert(sizeof(GrassNumbers) == 80, "the shaders count on this");

// One for all copies of a tuft.
struct Grass
{
    float sunWay[3];
    float moment; // Of the wind: 1 for each time that it goes to and fro. Only what lies behind the point counts.
    float eye[3];
    float windStrength;                         // How far the tip goes, in units.
    float nearStart, nearRise, farEnd, farRise; // From SetFade.
    float windWay[2];                           // 1 long.
    float crowns, unused;                       // As in Piece.
};
static_assert(sizeof(Grass) == 64, "the shaders count on this");

class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light and Crowns.
    std::uint32_t Put(const Hills& hills) noexcept { return PutBytes(&hills, sizeof(hills)); }
    std::uint32_t Put(const Grass& grass) noexcept { return PutBytes(&grass, sizeof(grass)); }
    // A piece and the lamps that shine on it, at most MOST_LAMPS. NONE, with nothing written, with more.
    std::uint32_t Put(const Piece& piece, const Lamp* lamps = nullptr, std::uint32_t count = 0) noexcept
    {
        return count > MOST_LAMPS || (count > 0 && !lamps)
                   ? NONE
                   : PutBytes(&piece, sizeof(piece), lamps, count * sizeof(Lamp));
    }
};
} // namespace ground
} // namespace septim

#endif
