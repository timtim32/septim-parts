#include "septim/shadows/Shadows.h"

#include <cstring>

namespace septim
{
namespace shadows
{
CutOff CutOffFor(Test test, std::uint8_t value) noexcept
{
    // More than a card is off when it reads a picture, and far less than a step.
    constexpr float BESIDE = 1.0f / 64;
    switch (test)
    {
    case Test::Above:
        return {value == 255 ? Kept::Nothing : Kept::Holes, (value + BESIDE) / 255};
    case Test::AtOrAbove:
        return {value == 0 ? Kept::Everything : Kept::Holes, (value - BESIDE) / 255};
    case Test::Same:
        break;
    }
    return {Kept::HolesSame, value / 255.0f};
}

BoneRows::BoneRows(void* memory, std::size_t bytes) noexcept
    : data(static_cast<unsigned char*>(memory)), size(memory ? bytes : 0)
{
}

std::uint32_t BoneRows::Put(const float* rows, std::uint32_t bones) noexcept
{
    const std::size_t bytes = std::size_t{bones} * BONE_BYTES;
    if (!rows || bones == 0 || bones > MOST_BONES || size - used < bytes)
        return NONE;
    const std::size_t row = used / 16;
    if (row >= NONE - 3 * MOST_BONES)
        return NONE;
    std::memcpy(data + used, rows, bytes);
    used += bytes;
    return static_cast<std::uint32_t>(row);
}

Viewport ViewportFor(std::int32_t x, std::int32_t y, std::uint32_t width, std::uint32_t height) noexcept
{
    const float wide = static_cast<float>(width), high = static_cast<float>(height);
    return {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f + high, wide, -high, 0, 1};
}
} // namespace shadows
} // namespace septim
