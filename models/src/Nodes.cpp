#include "septim/models/Nodes.h"

#include "Tree.h"

#include <algorithm>
#include <functional>

namespace septim::models
{
namespace
{
constexpr std::uint16_t HIDDEN = 1;

struct Above
{
    std::uint32_t number = NO_NODE;
};
bool Before(const std::pair<const Placed*, std::uint32_t>& a, const std::pair<const Placed*, std::uint32_t>& b)
{
    return a.first != b.first ? std::less<const Placed*>()(a.first, b.first) : a.second < b.second;
}
} // namespace

Tree TreeOf(const Model& model)
{
    Tree tree;
    WalkTree<Above>(model,
                    [&](const Placed& placed, const Transform& place, Above& above)
                    {
                        TreeNode& node = tree.nodes.emplace_back();
                        node.name = std::string(placed.name);
                        node.above = above.number;
                        node.place = {placed.rotation, placed.translation, placed.scale};
                        node.inModel = place;
                        node.hidden = (placed.flags & HIDDEN) != 0;
                        node.isShape = As<Shape>(&placed) != nullptr;
                        node.hasBody = model.Get(placed.collision) != nullptr;
                        node.facesEye = As<BillboardNode>(&placed) != nullptr;
                        node.placed = &placed;
                        above.number = static_cast<std::uint32_t>(tree.nodes.size() - 1);
                        tree.numbers.emplace_back(&placed, above.number);
                        return true;
                    });
    std::sort(tree.numbers.begin(), tree.numbers.end(), Before);
    return tree;
}

std::uint32_t Tree::NumberOf(const Placed* placed) const
{
    const auto found = std::lower_bound(numbers.begin(), numbers.end(), std::pair{placed, std::uint32_t{0}}, Before);
    return found != numbers.end() && found->first == placed ? found->second : NO_NODE;
}

std::uint32_t Tree::Find(Text name, std::uint32_t from) const
{
    for (std::size_t i = from; i < nodes.size(); ++i)
        if (nodes[i].name == name)
            return static_cast<std::uint32_t>(i);
    return NO_NODE;
}

} // namespace septim::models
