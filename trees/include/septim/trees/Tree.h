// Grows a whole tree from its file and a seed: branches and leaves in levels of detail, with what the game needs to
// move and light them. trees/GROWING.md says how it is done and what it rests on.
#ifndef SEPTIM_TREES_TREE_H
#define SEPTIM_TREES_TREE_H

#include "septim/trees/TreeFile.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace septim::trees
{
// All lengths are in the game's units, with z up and the foot of the tree at 0.

struct MeshPoint
{
    Vec3 position, normal, tangent, secondTangent;
    float across = 0, along = 0; // The place in the bark picture, which repeats.
    float shade = 1;             // 1 is full light; less toward the inside of the crown.
    float windWeight = 0;        // 0 stands still, 1 follows its wind group fully.
    std::uint8_t windGroup = 0;  // 0 to 3.
};

struct Mesh
{
    std::vector<MeshPoint> points;
    std::vector<std::uint32_t> triangles; // Three points each.
};

// A leaf is a flat card that turns toward the viewer around its centre. Each picture has two cards, plain and
// mirrored.
struct LeafCard
{
    std::uint32_t kind = 0; // The number of its picture in the file.
    float left = 0, right = 0, bottom = 0, top = 0;
    // For the right top, left top, left bottom and right bottom of the card: across from the left of the texture, and
    // down from its top.
    TextureCorners picture;
    Vec3 colour{1, 1, 1};
};

struct Leaf
{
    Vec3 centre, normal;
    std::uint16_t card = 0;
    std::uint8_t windGroup = 0; // The same as that of the branch it is on, and nearly the same weight.
    std::uint8_t half = 0;      // 0 or 1. With at most three pictures the two halves move apart, otherwise all are 0.
    float windWeight = 0;
    float shade = 1;
};

// Every coarser level shows a part of the same leaves, larger, so nothing jumps when one fades into the other.
struct LeafLevel
{
    std::uint32_t count = 0; // The first so many of Tree::leaves.
    float cardScale = 1;
};

struct Tree
{
    std::vector<Mesh> branchLevels; // The finest first. A coarse one can be empty.
    std::vector<LeafCard> cards;
    std::vector<Leaf> leaves;
    std::vector<LeafLevel> leafLevels; // The finest first.
    float fade = 0;                    // For LevelsAt.

    float height = 0;               // The highest point, with the leaf cards.
    float widthX = 0, widthY = 0;   // With the leaf cards.
    Vec3 least, most;               // The box around the branches and the centres of the leaves.
    float trunkHeight = 0;          // Up to the lowest place where a branch can grow.
    float trunkWidth = 0;           // At the foot, without its bulges. The trunk's collision follows from these two.
    CollisionShapes crown;          // From the file. Empty for most trees.
    std::string crownText;          // From the file, see Section19000.
    float rock = 0, rustle = 0;     // How strongly the leaves move around their own centre.
};

struct GrowSettings
{
    // How dark the inside of the crown gets, from 0 to 1. Outside that: branches are not darkened, and leaves are as
    // the file says.
    float branchDimming = -1;
    float leafDimming = -1;
};

// Gives nothing and fills `error` when the file asks for a tree that cannot be made. The same file, seed and settings
// give the same bits on every computer. Keeps no state and may run on several threads at once.
std::optional<Tree> GrowTree(const TreeFile& file, std::uint32_t seed, const GrowSettings& settings,
                             std::string& error) noexcept;

// What to draw at a nearness from 1 (close by) to 0 (far away).
struct Showing
{
    std::uint32_t branchLevel = 0;
    float branches = 1; // How strong, from 0 to 1. The game's distant picture is as strong as `picture`.
    std::uint32_t leafLevel = 0, nextLeafLevel = 0;
    float leaves = 1, nextLeaves = 0;
    float picture = 0;
};
Showing LevelsAt(const Tree& tree, float nearness);
} // namespace septim::trees

#endif
