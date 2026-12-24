#include "septim/foliage/Foliage.h"

#include <algorithm>
#include <cmath>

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

void SetView(Woods& woods, const float (&eye)[3], const float (&look)[3]) noexcept
{
    std::copy(eye, eye + 3, woods.eye);
    // Straight up or down has no level way. Any will do then, as the trees are seen on edge.
    const float level = std::hypot(look[0], look[1]);
    const bool any = level > 1e-6f;
    woods.right[0] = any ? look[1] / level : 1;
    woods.right[1] = any ? -look[0] / level : 0;
}

void SetEnd(Woods& woods, float begins, float over, float soft) noexcept
{
    woods.goneAt = begins + 0.96f * over;
    woods.thinFrom = woods.goneAt - soft;
    woods.thinRise = soft > 0 ? 1 / soft : 0;
}
} // namespace foliage
} // namespace septim
