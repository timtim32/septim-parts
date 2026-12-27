#include "septim/models/Skins.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace septim::models
{
namespace
{
constexpr std::size_t MOST_PIECE_BONES = 256;

bool Take(const SkinPart& part, std::size_t bones, std::size_t corners, Skin::Piece& to, std::string& error)
{
    const std::size_t width = part.weightsPerVertex, count = part.vertexCount;
    if (width == 0 || width > WEIGHTS_WIDTH || part.weights.size() != count * width ||
        part.boneIndices.size() != count * width || part.vertexMap.size() != count)
        error = "corners without weights or bones";
    else if (std::any_of(part.bones.begin(), part.bones.end(), [&](std::uint16_t b) { return b >= bones; }) ||
             std::any_of(part.boneIndices.begin(), part.boneIndices.end(),
                         [&](std::uint8_t b) { return b >= part.bones.size(); }))
        error = "a bone that it does not have";
    else if (std::any_of(part.vertexMap.begin(), part.vertexMap.end(), [&](std::uint16_t c) { return c >= corners; }))
        error = "a corner that the mesh does not have";
    else if (std::any_of(part.weights.begin(), part.weights.end(), [](float w) { return !std::isfinite(w); }))
        error = "a weight that is not finite";
    if (!error.empty())
        return false;
    to.bones.assign(part.bones.begin(), part.bones.end());
    to.inMesh.assign(part.vertexMap.begin(), part.vertexMap.end());
    to.weights.assign(count * WEIGHTS_WIDTH, 0.0f);
    to.boneOf.assign(count * WEIGHTS_WIDTH, 0);
    for (std::size_t i = 0; i < count * width; ++i)
    {
        to.weights[i / width * WEIGHTS_WIDTH + i % width] = part.weights[i];
        to.boneOf[i / width * WEIGHTS_WIDTH + i % width] = part.boneIndices[i];
    }
    to.triangles = part.stripLengths.empty() ? std::vector<Triangle>(part.triangles.begin(), part.triangles.end())
                                             : TrianglesOf(part.stripLengths, part.points);
    if (std::any_of(to.triangles.begin(), to.triangles.end(),
                    [&](const Triangle& t) {
                        return std::max({t.a, t.b, t.c}) >= count;
                    }))
        error = "a triangle with a corner that is not there";
    return error.empty();
}

// Without pieces in the file: all of the mesh as one, with the largest weights of each corner.
bool MakePiece(const ShapeData& mesh, const SkinData& data, Skin& to, std::string& error)
{
    if (data.bones.size() > MOST_PIECE_BONES)
    {
        error = "too many bones for a skin without pieces";
        return false;
    }
    Skin::Piece piece;
    const std::size_t count = mesh.vertexCount;
    piece.weights.assign(count * WEIGHTS_WIDTH, 0.0f);
    piece.boneOf.assign(count * WEIGHTS_WIDTH, 0);
    for (std::size_t b = 0; b < data.bones.size(); ++b)
    {
        piece.bones.push_back(static_cast<std::uint16_t>(b));
        for (const VertexWeight& w : data.bones[b].weights)
        {
            if (w.vertex >= count || !std::isfinite(w.weight))
            {
                error = "a weight of a corner that is not there, or that is not finite";
                return false;
            }
            float* const of = &piece.weights[w.vertex * std::size_t{WEIGHTS_WIDTH}];
            float* const least = std::min_element(of, of + WEIGHTS_WIDTH);
            if (w.weight > *least)
            {
                *least = w.weight;
                piece.boneOf[static_cast<std::size_t>(least - piece.weights.data())] = static_cast<std::uint8_t>(b);
            }
        }
    }
    for (std::size_t c = 0; c < count; ++c)
    {
        piece.inMesh.push_back(static_cast<std::uint16_t>(c));
        float* const of = &piece.weights[c * WEIGHTS_WIDTH];
        const float sum = of[0] + of[1] + of[2] + of[3];
        for (std::uint32_t i = 0; i < WEIGHTS_WIDTH && sum > 0; ++i)
            of[i] /= sum;
    }
    if (const auto* strips = As<StripsData>(&mesh))
        piece.triangles = TrianglesOf(strips->lengths, strips->points);
    else if (const auto* list = As<TrianglesData>(&mesh))
        piece.triangles.assign(list->triangles.begin(), list->triangles.end());
    if (std::any_of(piece.triangles.begin(), piece.triangles.end(),
                    [&](const Triangle& t) {
                        return std::max({t.a, t.b, t.c}) >= count;
                    }))
        error = "a triangle with a corner that is not there";
    to.pieces.push_back(std::move(piece));
    return error.empty();
}

bool Take(const Model& model, const Shape& shape, const SkinInstance& skin, Skin& to, std::string& error)
{
    const SkinData* const data = model.Get(skin.data);
    const ShapeData* const mesh = model.Get(shape.data);
    if (!data || !mesh || data->bones.size() != skin.bones.size())
    {
        error = "no mesh, or not as many bones as places for them";
        return false;
    }
    to.corners = mesh->vertexCount;
    for (std::size_t i = 0; i < skin.bones.size(); ++i)
    {
        const Node* const bone = model.Get(skin.bones[i]);
        if (!bone)
        {
            error = "a bone that is not there";
            return false;
        }
        to.bones.push_back({std::string(bone->name), data->bones[i].transform});
    }
    const SkinPartition* const parts = model.Get(skin.partition);
    if (!parts || parts->parts.empty())
        return MakePiece(*mesh, *data, to, error);
    for (const SkinPart& part : parts->parts)
        if (!Take(part, to.bones.size(), to.corners, to.pieces.emplace_back(), error))
            return false;
    return true;
}
} // namespace

bool SkinOf(const Model& model, const Shape& shape, Skin& to, std::string& error)
{
    to = {};
    error.clear();
    const SkinInstance* const skin = model.Get(shape.skin);
    if (!skin)
        return false;
    if (Take(model, shape, *skin, to, error))
        return true;
    to = {};
    error = "the skin of \"" + std::string(shape.name) + "\": " + error;
    return false;
}

} // namespace septim::models
