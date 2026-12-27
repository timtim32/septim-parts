// The tree of a model as a plain list: every node and shape with its name, what it hangs on, and where it stands. For
// whoever moves something in a model. Nothing is changed or kept.
//
//     const Tree tree = TreeOf(*model);
//     for (const PlacedShape& s : ShapesOf(*model))
//         Hang(s, tree.NumberOf(s.shape)); // The same for SolidBody::on.
//     for (std::uint32_t n = tree.Find("FlameNode0"); n != NO_NODE; n = tree.Find("FlameNode0", n + 1))
//         LightAt(tree.nodes[n].inModel);
#ifndef SEPTIM_MODELS_NODES_H
#define SEPTIM_MODELS_NODES_H

#include "septim/models/Model.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace septim::models
{
constexpr std::uint32_t NO_NODE = 0xFFFFFFFF;

struct TreeNode
{
    std::string name;
    std::uint32_t above = NO_NODE; // What it hangs on: always an earlier one in the list. NO_NODE for a root.
    Transform place;               // On that one, as the model has it. A point p goes to turn * p * scale + move.
    Transform inModel;             // The same in the model, with all that is above it.
    bool hidden = false;           // By itself. What hangs under something hidden is not seen either.
    bool isShape = false;          // Triangles, lines or particles. Nothing hangs on it.
    bool hasBody = false;          // Something for the physics moves with it: SolidsOf says what.
    bool facesEye = false;         // Turns to who looks at it.
    // In the model. It only counts as long as that is there; all else in here is a copy.
    const Placed* placed = nullptr;
};

struct Tree
{
    // In the order of ShapesOf and SolidsOf: from the top down, all roots after each other.
    std::vector<TreeNode> nodes;

    // NO_NODE when it is not in the tree. One that hangs in two places gives the first.
    std::uint32_t NumberOf(const Placed* placed) const;
    // The first with exactly this name, from `from` on.
    std::uint32_t Find(Text name, std::uint32_t from = 0) const;

    std::vector<std::pair<const Placed*, std::uint32_t>> numbers; // Sorted, for NumberOf.
};

Tree TreeOf(const Model& model);

} // namespace septim::models

#endif
