// What a program gives to the shaders in foliage/shaders. Nothing here talks to a graphics card. A program in C++14 can
// read this header. Everything is in the tree's own space, z up, unless it says otherwise.
#ifndef SEPTIM_FOLIAGE_FOLIAGE_H
#define SEPTIM_FOLIAGE_FOLIAGE_H

#include "septim/common/Frame.h"

#include <cstdint>

namespace septim
{
namespace foliage
{
// ---- Where the shaders look ----

// The locations of what a corner brings along. All are floats; `geometry` says where they stand in a row. A tree that
// is one flat picture has only the first two, and as a tree card FACING, which is "up" there.
constexpr std::uint32_t PLACE = 0;           // Three.
constexpr std::uint32_t PICTURE_PLACE = 1;   // Two.
constexpr std::uint32_t TREE_VALUES = 2;     // Four: the leaf values, or the bark values.
constexpr std::uint32_t FACING = 3;          // Three. Only in the picture, as the next two.
constexpr std::uint32_t BARK_RIGHT = 4;      // Three. Trunks only.
constexpr std::uint32_t BARK_UP = 5;         // Three. Trunks only.
constexpr std::uint32_t TREE_STANDS = 6;     // Four: the place and size of a FarTree.
constexpr std::uint32_t TREE_BRIGHTNESS = 7; // One: its brightness.

// Descriptor sets.
constexpr std::uint32_t ROWS_SET = 0; // Binding 0: a storage buffer with the rows of the whole frame. Bind it once.
constexpr std::uint32_t PICTURES_SET =
    1; // Binding 0: the colour picture with its sampler; 1: the bump picture of bark.
// For bark with -DCROWNS: the shadow of tree crowns. The mask does not repeat and the pattern does. The compiler can be
// given another place for the two: -DCROWN_BINDING=n, and the pattern comes behind it.
constexpr std::uint32_t CROWN_MASK = 10;
constexpr std::uint32_t CROWN_PATTERN = 11;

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

using common::CutOffFor;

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
// these in a frame.
using common::Light;
using common::SetFog;
using common::TurnedCrowns; // From common::TurnedCrownsOf.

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

// ---- Trees that are one flat picture ----

// Push constants, for both halves of far trees and of tree cards.
struct FlatNumbers
{
    float toScreen[4][4]; // As in Numbers: from the world for far trees, from the tree's own space for a card.
    float sunWay[3];      // Toward the sun, 1 long, in the same space.
    float cutOff; // FAR_CUT_OFF for far trees. For a card from CutOffFor: 84 when it is wholly there, 255 when gone.
    std::uint32_t light; // From Rows::Put, as the next one.
    std::uint32_t woods; // Far trees only.
    float sizeShift;     // Added to the size of the picture that the card picks, in steps of half: below 0 is sharper.
};
static_assert(sizeof(FlatNumbers) == 92, "the shaders count on this");

constexpr float FAR_CUT_OFF = 0.45f;

// The size shift as the game comes. A player can set both, and they can change from one frame to the next.
constexpr float FAR_SIZE_SHIFT = -0.75f;
constexpr float CARD_SIZE_SHIFT = -0.25f;

// One far tree. They stand in a vertex buffer that goes on by one for each tree ("instance rate"), and the mesh is
// there once. Made when the land is loaded. Everything is in the world.
struct FarTree
{
    float place[3]; // Of its foot.
    float size;
    float brightness; // How much of the light of the sun it shows.
};
static_assert(sizeof(FarTree) == 20, "a row of the vertex buffer");

// For all far trees of a picture. Use both functions below, or no tree is there.
struct Woods
{
    float eye[3], goneAt; // A tree further from the eye than this is gone.
    float right[2];       // To the right as the camera sees it, level and 1 long.
    float thinFrom, thinRise;
};
static_assert(sizeof(Woods) == 32, "the shaders count on this");

// Where the camera is and which way it looks. All trees turn square to that way, taken level.
void SetView(Woods& woods, const float (&eye)[3], const float (&look)[3]) noexcept;

// The far end, as the game gives it: where trees begin to go, and over how many units. The game keeps a tree whole
// until 96 % of the way and then takes it away at once. With `soft` its holes grow over that many units before, until
// nothing is left there.
void SetEnd(Woods& woods, float begins, float over, float soft = 0) noexcept;

using common::NONE;

// See common::Rows.
class Rows : public common::Rows
{
public:
    using common::Rows::Rows;

    using common::Rows::Put; // Light.
    std::uint32_t Put(const Wind& wind) noexcept { return PutBytes(&wind, sizeof(wind)); }
    std::uint32_t Put(const Card& card) noexcept { return PutBytes(&card, sizeof(card)); }
    std::uint32_t Put(const Corners& corners) noexcept { return PutBytes(&corners, sizeof(corners)); }
    // `crowns`: for bark with -DCROWNS, which looks for it right behind the tree.
    std::uint32_t Put(const TreeLight& tree, const TurnedCrowns* crowns = nullptr) noexcept
    {
        return PutBytes(&tree, sizeof(tree), nullptr, 0, crowns);
    }
    std::uint32_t Put(const Woods& woods) noexcept { return PutBytes(&woods, sizeof(woods)); }
};
} // namespace foliage
} // namespace septim

#endif
