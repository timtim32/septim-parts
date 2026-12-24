#include "septim/foliage/Foliage.h"

#include <algorithm>

namespace septim
{
namespace foliage
{
Wind NoWind() noexcept
{
    Wind w{};
    for (auto& group : w.group)
        for (int i = 0; i < 3; ++i)
            group[i][i] = 1;
    return w;
}

void SetLamp(TreeLight& tree, const float (&light)[3], const float (&place)[3], float reach) noexcept
{
    const bool any = reach > 0;
    for (int i = 0; i < 3; ++i)
    {
        tree.lampLight[i] = any ? light[i] : 0;
        tree.lampPlace[i] = place[i];
    }
    tree.lampFade = common::LampFade(reach);
}

void SetCrown(TreeLight& tree, const float (&middle)[3], float radius) noexcept
{
    std::copy(middle, middle + 3, tree.crown);
    tree.crownNarrow = radius > 0 ? 1 / radius : 0;
}
} // namespace foliage
} // namespace septim
