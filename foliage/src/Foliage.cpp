#include "septim/foliage/Foliage.h"

#include <algorithm>
#include <cstring>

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

void SetFog(Light& light, float from, float to) noexcept
{
    light.fogStart = from;
    light.fogRise = 1 / std::max(to - from, 1e-3f);
}

void SetLamp(TreeLight& tree, const float (&light)[3], const float (&place)[3], float reach) noexcept
{
    const bool any = reach > 0;
    for (int i = 0; i < 3; ++i)
    {
        tree.lampLight[i] = any ? light[i] : 0;
        tree.lampPlace[i] = place[i];
    }
    tree.lampFade = any ? 1 / (reach * reach) : 0;
}

void SetCrown(TreeLight& tree, const float (&middle)[3], float radius) noexcept
{
    std::copy(middle, middle + 3, tree.crown);
    tree.crownNarrow = radius > 0 ? 1 / radius : 0;
}

Rows::Rows(void* memory, std::size_t bytes) noexcept
    : data(static_cast<unsigned char*>(memory)), size(memory ? bytes : 0)
{
}

std::uint32_t Rows::Put(const void* from, std::size_t bytes) noexcept
{
    if (size - used < bytes || used / 16 >= NONE)
        return NONE;
    const std::size_t row = used / 16;
    std::memcpy(data + used, from, bytes);
    used += bytes;
    return static_cast<std::uint32_t>(row);
}
} // namespace foliage
} // namespace septim
