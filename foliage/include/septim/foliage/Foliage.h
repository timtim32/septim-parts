// What a program gives to the shaders in foliage/shaders. Nothing here talks to a graphics card. A program in C++14 can
// read this header. Everything is in the tree's own space, z up, unless it says otherwise.
#ifndef SEPTIM_FOLIAGE_FOLIAGE_H
#define SEPTIM_FOLIAGE_FOLIAGE_H

#include <cstddef>
#include <cstdint>

namespace septim
{
namespace foliage
{
// ---- Where the shaders look ----

// The locations of what a corner brings along. All are floats; `geometry` says where they stand in a row.
constexpr std::uint32_t PLACE = 0;         // Three.
constexpr std::uint32_t PICTURE_PLACE = 1; // Two.
constexpr std::uint32_t TREE_VALUES = 2;   // Four: the leaf values, or the bark values.
constexpr std::uint32_t FACING = 3;        // Three. Only in the picture, as the next two.
constexpr std::uint32_t BARK_RIGHT = 4;    // Three. Trunks only.
constexpr std::uint32_t BARK_UP = 5;       // Three. Trunks only.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0; // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET =
    1; // Binding 0: the colour picture with its sampler; 1: the bump picture of bark.

// ---- The numbers of a draw ----

// Push constants, for both halves.
struct Numbers
{
    float toScreen[4][4]; // Row by row; a result is a row times the place.
    std::uint32_t wind;   // From Rows::Put, as the next two.
    std::uint32_t card;
    std::uint32_t corners;
    float cutOff;        // From CutOffFor.
    std::uint32_t light; // From Rows::Put. The shaders of a shadow do not read these two.
    std::uint32_t tree;
};
static_assert(sizeof(Numbers) == 88, "the shaders count on this");

// The cut-off as the game gives it, 0 to 255: a pixel counts when its alpha times 255 is above it. The number lies a
// little above a whole step of alpha, so that a picture with exactly that alpha gives the same on every card.
constexpr float CutOffFor(std::uint8_t value) { return (static_cast<float>(value) + 1.0f / 64) / 255; }

// ---- What stands in the rows ----

// The wind on one tree: the same rows for its trunk, its leaves and the shadows of both.
struct Wind
{
    float group[4][3][4];      // The matrices of the four groups, without their last row 0, 0, 0, 1.
    float way[2], bob, sway;   // Septim's own wind: where it blows, how far branches bob (0: no own wind) and sway.
    float bobPhase, swayPhase; // In radians.
    float delay,
        push;                  // The delay for each unit away from the trunk, and the steady push.
    float rock, rockPhase;     // Leaves only: an angle in radians, and a phase of which 2 is a whole swing. Keep phases
    float rustle, rustlePhase; // small: at a phase of thousands a float has no steps left for a smooth swing.
};
static_assert(sizeof(Wind) == 240, "the shaders count on this");

Wind NoWind() noexcept;

// How the cards of leaves lie, 1 long. In the picture they face the player, in a shadow map the light.
struct Card
{
    float right[3], unused0;
    float up[3], unused1;
};
static_assert(sizeof(Card) == 32, "the shaders count on this");

// The list of corners of a kind of tree: to the right and up.
struct Corners
{
    float at[48][2];
};
static_assert(sizeof(Corners) == 384, "the shaders count on this");

// ---- For the picture ----

// The light of the sky and of the sun, and the fog. The game gives leaves another sun than trunks, so there are two of
// these in a frame. Colours are light and may be above 1.
struct Light
{
    float sky[3], fogStart;
    float sun[3], fogRise; // Of fog for each unit of distance.
    float fog[3], unused;
};
static_assert(sizeof(Light) == 48, "the shaders count on this");

// No fog up to `from`, which may lie behind the player, and all fog beyond `to`.
void SetFog(Light& light, float from, float to) noexcept;

// The light on one tree. All zero is a tree without a lamp, without shine, and without our own light on leaves.
struct TreeLight
{
    float sunWay[3], bulge; // Toward the sun, 1 long. How far the corners of a leaf lean outward: 2.5 in the game.
    float eye[3];           // The player.
    float softCrown;        // The share of the crown in the way a leaf faces, 0 to 1. 0: none.
    float lampLight[3];
    float through;                   // The strength of the light through the leaves. 0: none.
    float lampPlace[3], lampFade;    // From SetLamp.
    float crown[3], crownNarrow;     // From SetCrown.
    float shineLight[3], shinePower; // Trunks only. All 0: no shine.
};
static_assert(sizeof(TreeLight) == 96, "the shaders count on this");

void SetLamp(TreeLight& tree, const float (&light)[3], const float (&place)[3], float reach) noexcept;
void SetCrown(TreeLight& tree, const float (&middle)[3], float radius) noexcept;

constexpr std::uint32_t NONE = 0xFFFFFFFF;

// Puts what the draws of a frame need behind each other in memory of the caller. That may be memory of the card: it is
// written once, in rising order, and never read. For one thread at a time.
class Rows
{
public:
    // The memory must begin where the storage buffer is bound.
    Rows(void* memory, std::size_t bytes) noexcept;

    // The number for Numbers. NONE, with nothing written, when it does not fit.
    std::uint32_t Put(const Wind& wind) noexcept { return Put(&wind, sizeof(wind)); }
    std::uint32_t Put(const Card& card) noexcept { return Put(&card, sizeof(card)); }
    std::uint32_t Put(const Corners& corners) noexcept { return Put(&corners, sizeof(corners)); }

    std::uint32_t Put(const Light& light) noexcept { return Put(&light, sizeof(light)); }
    std::uint32_t Put(const TreeLight& tree) noexcept { return Put(&tree, sizeof(tree)); }

    std::size_t BytesUsed() const noexcept { return used; }

private:
    std::uint32_t Put(const void* from, std::size_t bytes) noexcept;

    unsigned char* data;
    std::size_t size, used = 0;
};
} // namespace foliage
} // namespace septim

#endif
