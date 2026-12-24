// What a program gives to the shaders in water/shaders that draw the surface of water and lava. Nothing here talks to a
// graphics card. A program in C++14 can read this header.
#ifndef SEPTIM_WATER_SURFACE_H
#define SEPTIM_WATER_SURFACE_H

#include "septim/common/Frame.h"
#include "septim/water/Water.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace septim
{
namespace water
{
// ---- Where the shaders look ----

constexpr std::uint32_t PLACE = 0; // The location of the only thing that a corner brings along: three floats.

// Set ROWS_SET, binding 0: a storage buffer with the rows of the whole frame. Bind it once.
// The bindings of PICTURES_SET, each with its sampler. All are read smoothly, and only their largest size.
constexpr std::uint32_t MIRROR = 0;      // Held at its edge. With CAVE a cube.
constexpr std::uint32_t WAVES = 1;       // Repeats. What waves.frag makes, or rings.frag when it rains.
constexpr std::uint32_t OWN_PICTURE = 2; // Repeats. Only with OWN.
constexpr std::uint32_t DEPTH = 3;       // Held at its edge. Only with SHORE.
constexpr std::uint32_t RINGS = 4;       // Held at its edge. Only with WADES. What rings.frag makes with -DWADING.

// ---- The numbers of a sheet ----

constexpr float PATCH = WADING_SIZE;        // How wide the patch of somebody who wades is, with (0, 0) in its middle.
constexpr float PATCH_ABOVE = 0.1f;         // How far it lies above the water.
constexpr float WAVES_END = 8192;           // From this distance on there are no waves and no own picture.
constexpr double WAVE_PICTURE = 4096 / 3.0; // WAVES_SIZE without its rounding, which counts far out in the world.
constexpr float PIECE = 4096;               // One piece of land. The depth picture covers three by three.

// Push constants, for both halves.
struct Numbers
{
    float toScreen[4][4];  // Row by row; a result is a row times the place.
    float fromEye[3];      // Where the middle of the sheet is, less where the eye is. Work it out in doubles.
    std::uint32_t surface; // From Rows::Put.
    float ringSize = 1;    // Of a patch, from RingSize.
    float ringShare = 0;   // Of a patch, from RingShare.
    float low = 0; // Only pixels with an alpha from `low` up to `high` are drawn, and never one of 0. For a draw in two
    float high =
        2; // halves: first from 0.5 on, with depth, and then up to 0.5, without. Only with HOLES, SHORE or WADES.
};
static_assert(sizeof(Numbers) == 96, "the shaders count on this");

// ---- What stands in the rows ----

// One for all water of the same kind in a frame, near and far, with the patches in it. Colours are light and may be
// above 1.
struct Surface
{
    float shallow[3], mirrorStrength;
    float deep[3], straightOn; // How much it mirrors when one looks straight down.
    float tint[3], leastAlpha;
    float fog[3], fogStart;
    float sunWay[3], sunPower; // Toward the sun, 1 long. Power 0 is no sun, which is a sun that is down or hidden, too.
    float sun[3], fogRise;
    float wavesTimes[2], wavesPlus[2]; // From SetWaves.
    float depthTimes[2], depthPlus[2]; // From SetDepth.
    float ownShare, unused[3];
};
static_assert(sizeof(Surface) == 144, "the shaders count on this");

// Nothing up to `from`, which may lie behind the eye, and all fog from `to` on, by the true distance.
inline void SetFog(Surface& surface, float from, float to) noexcept
{
    surface.fogStart = from;
    surface.fogRise = 1 / std::max(to - from, 1e-3f);
}

// Where the waves are read: every sheet and patch then reads the same ones at the same spot. `eye`: its place in the
// world. `movedBy`: how far the picture has slid, 0 to 1. `size`: how many units of water one picture covers.
inline void SetWaves(Surface& surface, const double (&eye)[2], const float (&movedBy)[2],
                     double size = WAVE_PICTURE) noexcept
{
    for (int i = 0; i < 2; ++i)
    {
        const double at = eye[i] / size + static_cast<double>(movedBy[i]);
        surface.wavesTimes[i] = static_cast<float>(1 / size);
        surface.wavesPlus[i] = static_cast<float>(at - std::floor(at));
    }
}

// Where the depth picture is read. `eye` as above; `x` and `y`: the number of the piece of land in the middle of the
// picture, whose corner lies at 4096 times that. The picture has +y at its top.
inline void SetDepth(Surface& surface, const double (&eye)[2], std::int32_t x, std::int32_t y) noexcept
{
    const double wide = 3.0 * static_cast<double>(PIECE);
    surface.depthTimes[0] = static_cast<float>(1 / wide);
    surface.depthTimes[1] = -surface.depthTimes[0];
    surface.depthPlus[0] = static_cast<float>((eye[0] - (x - 1.0) * static_cast<double>(PIECE)) / wide);
    surface.depthPlus[1] = static_cast<float>(((y + 2.0) * static_cast<double>(PIECE) - eye[1]) / wide);
}

// How large the patch of somebody is, by the distance to the nearest other one who wades: they never overlap.
inline float RingSize(float distance) noexcept { return std::min(std::max(distance / PATCH, 0.0f), 1.0f); }

// How strong the rings around somebody are after `seconds` more: they come up in one second and go in five.
inline float RingShare(float before, bool walks, float seconds) noexcept
{
    return std::min(std::max(before + (walks ? seconds : -seconds / 5), 0.0f), 1.0f);
}

using common::NONE;

// See common::Rows.
class Rows : public common::Rows
{
public:
    using common::Rows::Put;
    using common::Rows::Rows;

    // NONE, with nothing written, when it does not fit.
    std::uint32_t Put(const Surface& surface) noexcept { return PutBytes(&surface, sizeof(surface)); }
};
} // namespace water
} // namespace septim

#endif
