// What a program gives to the shaders of grass in ground/shaders. Nothing here talks to a graphics card. A program in
// C++14 can read this header.
#ifndef SEPTIM_GROUND_GRASS_H
#define SEPTIM_GROUND_GRASS_H

#include "septim/ground/Ground.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace septim
{
namespace ground
{
// The mesh of a tuft reads PLACE, PICTURE_PLACE and CORNER_COLOUR as the ground does, but the colour has a fourth
// number: how much the corner sways, 0 at the root and 1 at the tip. With -DOWN_FACING it reads FACING too.
//
// The copies stand in a vertex buffer of their own that goes on by one for each copy ("instance rate"), with Copy as
// its row.
constexpr std::uint32_t COPY_PLACE = 10; // Three floats.
constexpr std::uint32_t COPY_TURN = 11;  // Four numbers of 16 bits, -1 to 1 ("SNORM").
constexpr std::uint32_t COPY_SIZE = 12;  // Four numbers of 16 bits, 0 to 1 ("UNORM").
constexpr std::uint32_t COPY_LIGHT = 13; // Four numbers of 8 bits, -1 to 1 ("SNORM").

// In PICTURES_SET, each with its own sampler.
constexpr std::uint32_t GRASS_PICTURE = 0; // Its edge goes on and it does not repeat, or there are blades too many.
// Only with -DCROWNS. The pattern does repeat, so the sampler of the tuft does not do for it.
constexpr std::uint32_t GRASS_CROWN_MASK = 1;
constexpr std::uint32_t GRASS_CROWN_PATTERN = 2;

// Grass comes between the first two distances from the eye and goes between the last two. The game's own numbers are
// not distances: see GameFade.
inline void SetFade(Grass& grass, float from, float full, float goes, float gone) noexcept
{
    // Without a near end all of it is there, also at the eye.
    grass.nearRise = full > 0 ? 1 / std::max(full - from, 1e-3f) : 1;
    grass.nearStart = full > 0 ? from : -1;
    grass.farEnd = gone;
    grass.farRise = 1 / std::max(gone - goes, 1e-3f);
}
// A distance out of the game's settings for the fading of grass, as a true one: that game counts the depth twice.
constexpr float GameFade(float distance) { return distance * 0.70710678f; }

// One place where a tuft stands. Made once, when the grass is made.
struct Copy
{
    float place[3];
    std::int16_t turn[4];
    std::uint16_t size[3], late;
    std::int8_t slope[3], brightness;
};
static_assert(sizeof(Copy) == 32, "the shaders count on this");

// What the game knows of a copy.
struct Stands
{
    float place[3]; // Of its root.
    float right[3],
        up[3];      // How it stands, at a right angle. They need not be 1 long: that makes the tuft larger or smaller.
    float slope[3]; // How the ground lies below it, for the light.
    float wide = 1, high = 1; // At most 16, with what the lengths above make of it.
    float brightness = 1;     // How much of the light of the sun it shows, 0 to 1.
    float late = 0;           // Where in the round of the wind it is, 0 to 1.
};

inline Copy Pack(const Stands& s) noexcept
{
    constexpr float MOST_SIZE = 16;
    const auto cross = [](const float(&a)[3], const float(&b)[3], float(&to)[3])
    {
        for (int i = 0; i < 3; ++i)
            to[i] = a[(i + 1) % 3] * b[(i + 2) % 3] - a[(i + 2) % 3] * b[(i + 1) % 3];
    };
    const auto oneLong = [](float(&a)[3], int otherwise)
    {
        const float length = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
        for (int i = 0; i < 3; ++i)
            a[i] = length > 1e-6f ? a[i] / length : i == otherwise ? 1.0f : 0.0f;
        return length;
    };
    // To the nearest step, and never outside: a wrong number gives a wrong tuft, and nothing worse.
    const auto step = [](float value, float low, float steps)
    { return std::floor(std::min(std::max(value == value ? value : 0.0f, low), 1.0f) * steps + 0.5f); };

    float x[3] = {s.right[0], s.right[1], s.right[2]}, z[3] = {s.up[0], s.up[1], s.up[2]}, y[3];
    cross(z, x, y); // Forward, as long as the two make it.
    const float longX = oneLong(x, 0), longZ = oneLong(z, 2), longY = longX * longZ;
    cross(z, x, y);
    oneLong(y, 1);
    cross(y, z, x);

    // The turn as four numbers, by the largest of them, so nothing is divided by almost nothing.
    float q[4] = {1 + x[0] - y[1] - z[2], 1 - x[0] + y[1] - z[2], 1 - x[0] - y[1] + z[2], 1 + x[0] + y[1] + z[2]};
    const int most = static_cast<int>(std::max_element(q, q + 4) - q);
    const float top = q[most];
    if (most == 0)
        q[1] = x[1] + y[0], q[2] = z[0] + x[2], q[3] = y[2] - z[1];
    else if (most == 1)
        q[0] = x[1] + y[0], q[2] = y[2] + z[1], q[3] = z[0] - x[2];
    else if (most == 2)
        q[0] = z[0] + x[2], q[1] = y[2] + z[1], q[3] = x[1] - y[0];
    else
        q[0] = y[2] - z[1], q[1] = z[0] - x[2], q[2] = x[1] - y[0];

    Copy c{};
    const float half = 0.5f / std::sqrt(top), sizes[3] = {s.wide * longX, s.wide * longY, s.high * longZ};
    for (int i = 0; i < 4; ++i)
        c.turn[i] = static_cast<std::int16_t>(step(q[i] * half, -1, 32767));
    for (int i = 0; i < 3; ++i)
    {
        c.place[i] = s.place[i];
        c.size[i] = static_cast<std::uint16_t>(step(sizes[i] / MOST_SIZE, 0, 65535));
        c.slope[i] = static_cast<std::int8_t>(step(s.slope[i], -1, 127));
    }
    c.late = static_cast<std::uint16_t>(step(s.late - std::floor(s.late), 0, 65535));
    c.brightness = static_cast<std::int8_t>(step(s.brightness, 0, 127));
    return c;
}
} // namespace ground
} // namespace septim

#endif
