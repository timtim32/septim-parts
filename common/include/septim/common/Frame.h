// What the shaders of all parts share, in common/shaders: one buffer with rows of four numbers for a whole frame, and
// the light and fog in it. Nothing here talks to a graphics card. A program in C++14 can read this header.
#ifndef SEPTIM_COMMON_FRAME_H
#define SEPTIM_COMMON_FRAME_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace septim
{
namespace common
{
// The cut-off as the game gives it, 0 to 255: a pixel counts when its alpha, brought to the nearest whole step of 255,
// is above it. So from half a step above the cut-off on, and that is the number: the shader only compares, and need not
// round. Every whole step lies half a step away from it, so a picture with exactly that alpha gives the same on every
// card.
constexpr float CutOffFor(std::uint8_t value) { return (static_cast<float>(value) + 0.5f) / 255; }

// The light of the sky and of the sun, and the fog. Colours are light and may be above 1.
struct Light
{
    float sky[3], fogStart;
    float sun[3], fogRise; // Of fog for each unit of distance.
    float fog[3], unused;
};
static_assert(sizeof(Light) == 48, "the shaders count on this");

// No fog up to `from`, which may lie behind the player, and all fog beyond `to`.
inline void SetFog(Light& light, float from, float to) noexcept
{
    light.fogStart = from;
    light.fogRise = 1 / std::max(to - from, 1e-3f);
}

// What the shaders want of a lamp, behind its place: 1 / the square of its reach.
inline float LampFade(float reach) noexcept { return reach > 0 ? 1 / (reach * reach) : 0; }

// Where the shadow of tree crowns lies: see common/shaders/crowns.glsl.
struct Crowns
{
    float corner[2]; // The south-west one of the loaded square, which the mask covers.
    float perUnit;   // 1 / the side of that square.
    float strength;
    float sway[2]; // Of the pattern of leaves.
    float perRepeat, unused;
};
static_assert(sizeof(Crowns) == 32, "the shaders count on this");

// All in the space in which the shader has its places. For a mesh with a space of its own that makes `corner` less by
// where the mesh stands in the world, and `sway` more. Whole repeats are taken off the sway here, or the pattern would
// go grainy far from the middle of the world; so give it in doubles. No shadow when the square or a repeat has no size.
inline Crowns CrownsOf(const float (&corner)[2], float size, const double (&sway)[2], float repeatsEvery,
                       float strength = 1) noexcept
{
    Crowns c{};
    if (!(size > 0) || !(repeatsEvery > 0))
        return c;
    c.perUnit = 1 / size;
    c.perRepeat = 1 / repeatsEvery;
    c.strength = strength;
    for (int i = 0; i < 2; ++i)
    {
        c.corner[i] = corner[i];
        c.sway[i] = static_cast<float>(std::fmod(sway[i], static_cast<double>(repeatsEvery)));
    }
    return c;
}

constexpr std::uint32_t MOST_BONES = 18; // In one draw.
constexpr std::uint32_t BONE_BYTES = 48;
constexpr std::uint32_t NONE = 0xFFFFFFFF;

// Puts what the draws of a frame need behind each other in memory of the caller. That may be memory of the card: it is
// written once, in rising order, and never read. For one thread at a time. A part adds what it puts there itself.
class Rows
{
public:
    // The memory must begin where the storage buffer is bound.
    Rows(void* memory, std::size_t bytes) noexcept : data(static_cast<unsigned char*>(memory)), size(memory ? bytes : 0)
    {
    }

    // The number of the first row. NONE, with nothing written, when it does not fit.
    std::uint32_t Put(const Light& light) noexcept { return PutBytes(&light, sizeof(light)); }
    std::uint32_t Put(const Crowns& crowns) noexcept { return PutBytes(&crowns, sizeof(crowns)); }

    // The bones of a body, three rows of four floats each; the fourth holds the move. They are the same for the picture
    // and for every shadow map, so put them once. NONE also without bones or with more than MOST_BONES. Bone numbers in
    // the mesh must be below `bones`: the shader does not look.
    std::uint32_t PutBones(const float* from, std::uint32_t bones) noexcept
    {
        return from && bones > 0 && bones <= MOST_BONES ? PutBytes(from, std::size_t{bones} * BONE_BYTES) : NONE;
    }

    std::size_t BytesUsed() const noexcept { return used; }

protected:
    // Whole rows: 16 bytes each. What stands in `list` comes right behind it.
    std::uint32_t PutBytes(const void* from, std::size_t bytes, const void* list = nullptr,
                           std::size_t listBytes = 0) noexcept
    {
        const std::size_t all = bytes + listBytes, first = used / 16;
        if (size - used < all || first >= NONE)
            return NONE;
        std::memcpy(data + used, from, bytes);
        if (listBytes > 0)
            std::memcpy(data + used + bytes, list, listBytes);
        used += all;
        return static_cast<std::uint32_t>(first);
    }

private:
    unsigned char* data;
    std::size_t size, used = 0;
};
} // namespace common
} // namespace septim

#endif
