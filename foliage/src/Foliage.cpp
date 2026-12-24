#include "septim/foliage/Foliage.h"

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
