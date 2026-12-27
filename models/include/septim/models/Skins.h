// How the skin of a person or creature hangs on its bones: for each shape with a skin the names of its bones, and the
// pieces in which it is drawn. The bones themselves stand in a tree, that of this model or of the skeleton.
//
//     const Tree skeleton = TreeOf(*skeletonModel);
//     Skin skin;
//     if (SkinOf(*model, *shape, skin, error))
//         for (std::size_t b = 0; b < skin.bones.size(); ++b)
//             number[b] = skeleton.Find(skin.bones[b].name);
//
// A corner p of the mesh goes to the sum over its bones of weight * (place of the bone * fromMesh * p). The place of
// the shape itself does not count then.
#ifndef SEPTIM_MODELS_SKINS_H
#define SEPTIM_MODELS_SKINS_H

#include "septim/models/Model.h"

#include <cstdint>
#include <string>
#include <vector>

namespace septim::models
{
constexpr std::uint32_t WEIGHTS_WIDTH = 4;

struct Skin
{
    struct Bone
    {
        std::string name;
        Transform fromMesh; // From the space of the mesh to that of the bone, as the skin was made on it.
    };
    std::vector<Bone> bones;
    std::uint32_t corners = 0; // Of the mesh.

    struct Piece
    {
        std::vector<std::uint16_t> bones;  // In Skin::bones. At most 256, and in the game's files 18.
        std::vector<std::uint16_t> inMesh; // Which corner of the mesh each corner is.
        // For each corner WEIGHTS_WIDTH of them. A number of a bone counts in the list of the piece.
        std::vector<float> weights;
        std::vector<std::uint8_t> boneOf;
        std::vector<Triangle> triangles; // Of corners of the piece. They all exist.
    };
    std::vector<Piece> pieces;
};

// False when the shape has no skin, with an empty `error`, and when its skin is damaged, with the reason. Then `to` is
// empty.
bool SkinOf(const Model& model, const Shape& shape, Skin& to, std::string& error);

} // namespace septim::models

#endif
