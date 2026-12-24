// What a program gives to the shaders in sky/shaders. Nothing here talks to a graphics card. A program in C++14 can
// read this header. Places are in the space of the mesh, z up, unless it says otherwise.
#ifndef SEPTIM_SKY_SKY_H
#define SEPTIM_SKY_SKY_H

#include "septim/common/Frame.h"

#include <cstdint>

namespace septim
{
namespace sky
{
// ---- Where the shaders look ----

// The locations of what a corner brings along. All are floats, but a corner colour may also be four bytes that stand
// for 0 to 1.
constexpr std::uint32_t PLACE = 0;         // Three. Of a drop: right, towards the eye, up.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two. Not for the dome.
constexpr std::uint32_t CORNER_COLOUR = 2; // Four. Dome and pictures.
constexpr std::uint32_t START = 3;         // Three. Drops: the same for all corners of one shape.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0; // Binding 0: a storage buffer with the rows of the whole frame. Drops only.
constexpr std::uint32_t PICTURES_SET =
    1; // Binding 0: the picture; 1: the one it changes into, never empty. See README.

// ---- The numbers of a draw: push constants, for both halves ----

// "To screen" goes row by row; a result is a row times the place.

struct DomeNumbers
{
    float toScreen[4][4];
    float nearHorizon[3], unused0; // These from SetColours.
    float low[3], unused1;
    float high[3], unused2;
};
static_assert(sizeof(DomeNumbers) == 112, "the shaders count on this");

// The three colours of the sky, times the brightness of the weather.
void SetColours(DomeNumbers& dome, const float (&nearHorizon)[3], const float (&low)[3], const float (&high)[3],
                float brightness) noexcept;

// Clouds, sun, glare, moons and stars.
struct PictureNumbers
{
    float toScreen[4][4];
    float tint[3] = {1, 1, 1}; // From SetTint.
    float solid = 1;
    float fade[4] = {0, 0, 0, 1}; // From SetFade. As it is here nothing fades.
    float second = 0;             // The share of the second picture, 0 to 1.
    float movesUpBy = 0;          // Is added to the second part of the picture place.
};
static_assert(sizeof(PictureNumbers) == 104, "the shaders count on this");

// Stars take no brightness: give 1.
void SetTint(PictureNumbers& picture, const float (&tint)[3], float brightness) noexcept;

// For stars, and for clouds seen from under water: nothing at the height `from`, all of it 7 units above that. A height
// is `heightRow` times the place.
void SetFade(PictureNumbers& picture, const float (&heightRow)[4], float from) noexcept;

struct DropsNumbers
{
    float toScreen[4][4];
    std::uint32_t drops; // From Rows::Put.
};
static_assert(sizeof(DropsNumbers) == 68, "the shaders count on this");

// ---- What stands in the rows ----

// One layer of rain, snow or mist. Everything but the light of the sky comes from the functions below.
struct Drops
{
    float edge[3], turned;
    float size[3], turns;
    float moved[3], upright;
    float up[3], unused0;
    float eye[3], unused1;
    float skyLight[3], unused2;
};
static_assert(sizeof(Drops) == 96, "the shaders count on this");

// The box in which drops stand, and how far all of them have moved since the start. Add speed x time to `moved` for
// each picture, and let it grow: a double stays exact enough for years.
void SetBox(Drops& drops, const float (&low)[3], const float (&high)[3], const double (&moved)[3]) noexcept;

// After SetBox. Turns the places round in one direction, 0 to 2, in the middle of the box. The game's old way does so
// where the speed is exactly 0. Nobody sees the difference: it is only there to put a picture beside one of the old
// way.
void Mirror(Drops& drops, int direction) noexcept;

// How the shapes stand, seen from the eye: rain straight up; mist and snow turned to the eye, with the "up" of the
// view.
void StandUpright(Drops& drops, const float (&eye)[3]) noexcept;
void FaceEye(Drops& drops, const float (&eye)[3], const float (&up)[3]) noexcept;

// Snow: how far each flake has turned in its own plane, in radians. Every flake begins at another angle. Without this
// call all shapes stand as the mesh has them.
void SetTurned(Drops& drops, double radians) noexcept;

using common::NONE;

// See common::Rows.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put;
    std::uint32_t Put(const Drops& drops) noexcept { return PutBytes(&drops, sizeof(drops)); }
};
} // namespace sky
} // namespace septim

#endif
