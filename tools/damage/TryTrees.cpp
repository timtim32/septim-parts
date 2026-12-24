// Damaged .spt files, and the trees that grow from what can still be read.
#include "../../trees/tests/Made.h"
#include "Reader.h"
#include "WriteBack.h"
#include "septim/trees/Tree.h"

#include <cmath>
#include <optional>

namespace damage
{
namespace
{
using namespace septim::trees;

std::vector<Good> Files()
{
    std::vector<Good> files{{"every tag", made::Make()}};
    made::Parts parts;
    parts.balls = 2;
    parts.ending = false;
    files.push_back({"without its ending", made::Make(parts)});
    parts = {};
    parts.collision = false;
    parts.levels = parts.levelCount = parts.perLevel = 3;
    files.push_back({"three levels", made::Make(parts)});

    // Small enough to grow in little time.
    TreeFile tree = made::Made();
    tree.version = "__IdvSpt_02_";
    tree.general.levels.erase(tree.general.levels.begin() + 1);
    tree.general.levels[0].children = 8;
    tree.levels15000.pop_back();
    tree.levels16000.pop_back();
    files.push_back({"a tree", detail::WriteBack(tree)});
    tree.levels16000[0].bulges = 3;
    tree.texturePlaces.leaves.resize(2);
    tree.collision = CollisionShapes{{{{1, 2, 3}, 4, 5}}, {{{6, 7, 8}, 9}}, {{{1, 2, 3}, {4, 5, 6}}}, {}};
    files.push_back({"a tree with more in it", detail::WriteBack(tree)});
    return files;
}

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

void Try(const std::string&, const std::uint8_t* bytes, std::size_t size, Chance& chance, Answer& answer)
{
    ReadError error;
    const std::optional<TreeFile> file = ReadTreeFile(bytes, size, error);
    answer.Said(file.has_value(), error.message);
    if (!file)
    {
        if (error.offset > size)
            answer.Wrong("the mistake is behind the end");
        return;
    }
    const Bytes again = detail::WriteBack(*file);
    if (!ReadTreeFile(again.data(), again.size(), error))
        answer.Wrong("written again it cannot be read: " + error.message);

    std::string why;
    const std::optional<Tree> tree =
        GrowTree(*file, static_cast<std::uint32_t>(chance.Next()), {0.5f, chance.OneIn(2) ? 0.5f : -1.0f}, why);
    if (tree.has_value() != why.empty())
        answer.Wrong("a tree and a reason, or none of both");
    if (!tree)
        return;
    bool good = true;
    for (const Mesh& mesh : tree->branchLevels)
        for (const MeshPoint& p : mesh.points)
            good = good && Finite(p.position) && Finite(p.normal) && std::isfinite(p.across) &&
                   std::isfinite(p.along) && std::isfinite(p.windWeight);
    for (const Leaf& leaf : tree->leaves)
        good = good && Finite(leaf.centre) && Finite(leaf.normal) && std::isfinite(leaf.windWeight) &&
               leaf.card < tree->cards.size();
    if (!good)
        answer.Wrong("a tree with a number that is not finite, or a leaf without a card");
    for (const float nearness : {0.0f, 0.3f, 1.0f})
        LevelsAt(*tree, nearness);
}
} // namespace

const Reader TREES{"trees", 50000, 10, Files, Try};
} // namespace damage
