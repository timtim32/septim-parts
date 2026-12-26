// How the bones of a body carry its corners: from how each bone stands to the rows that the shaders read, and the same
// sum here for the few corners that the game itself asks for. See BONES.md.
#ifndef SEPTIM_CORE_BONES_H
#define SEPTIM_CORE_BONES_H

#include "septim/core/Placement.h"

#include <cstddef>
#include <cstdint>

namespace septim
{
namespace core
{
// In one piece of a body: as many as fit in one draw. MOST_BONES in septim/common/Frame.h is the same number.
constexpr std::uint32_t MOST_PIECE_BONES = 18;
constexpr std::uint32_t MOST_CORNERS = 65535;

// Three rows: a corner p goes to m * (p.x, p.y, p.z, 1). A list of these is what PutBones in septim/common/Frame.h
// takes.
struct BoneRows
{
    float m[3][4];
};
static_assert(sizeof(BoneRows) == 48, "the shaders count on this");

// Both functions give nothing when all is well. Otherwise they say what is wrong, in a text that always stays, and have
// written nothing. They ask for no memory and keep nothing, so any number of threads can use them, each with an answer
// of its own. The answer may not lie in what goes in.

struct BodyBones
{
    const Placement* stands = nullptr; // For each bone, in the world.
    std::uint32_t bones = 0;
    const Placement* fixed = nullptr; // For each bone, from the space of the mesh to that of the bone.
    std::uint32_t fixedCount = 0;     // At least `bones`.
};

// For each bone in `list`, which are bones of the body, its rows into the space `into`. To draw, `into` is a mere move
// to the origin of the picture, the same for all steps of that picture.
const char* RowsOfBones(const BodyBones& body, const Placement& into, const std::uint16_t* list, std::uint32_t count,
                        BoneRows* out, std::size_t room) noexcept;

// A piece of a mesh, as the model files hold it.
struct Skin
{
    const Point3* places = nullptr;  // Of the whole mesh.
    const Point3* facings = nullptr; // The same, or nothing.
    std::uint32_t meshCorners = 0;
    // For each corner of the piece which one of the mesh it is. Nothing: the same.
    const std::uint16_t* inMesh = nullptr;
    std::uint32_t corners = 0;           // Of the piece.
    const float* weights = nullptr;      // For each corner of the piece `weightsWidth` of them, 3 or 4.
    std::uint32_t weightsWidth = 3;      // A fourth is not read: it is what the three leave of 1, as on the card.
    const std::uint8_t* bones = nullptr; // For each corner of the piece four, that count in the rows.
};

// Where these corners of the piece are, or all of them without `which`; then `count` does not matter. `facings` can be
// left out. One that comes to nothing is 0, 0, 0, and all others are 1 long.
const char* CarryCorners(const BoneRows* rows, std::uint32_t rowCount, const Skin& skin, const std::uint16_t* which,
                         std::uint32_t count, Point3* places, Point3* facings, std::size_t room) noexcept;
} // namespace core
} // namespace septim

#endif
