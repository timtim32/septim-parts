#include "septim/shadows/Shadows.h"

namespace septim
{
namespace shadows
{
CutOff CutOffFor(Test test, std::uint8_t value) noexcept
{
    // The borders lie halfway between two whole steps.
    const float under = (static_cast<float>(value) - 0.5f) / 255, over = common::CutOffFor(value);
    switch (test)
    {
    case Test::Above:
        return {value == 255 ? Kept::Nothing : Kept::Holes, over};
    case Test::AtOrAbove:
        return {value == 0 ? Kept::Everything : Kept::Holes, under};
    case Test::Same:
        return {Kept::HolesSame, static_cast<float>(value) / 255};
    case Test::NotSame:
        return {Kept::HolesNotSame, static_cast<float>(value) / 255};
    case Test::Below:
        return {value == 0 ? Kept::Nothing : Kept::HolesBelow, under};
    case Test::AtOrBelow:
        return {value == 255 ? Kept::Everything : Kept::HolesBelow, over};
    case Test::Never:
        return {Kept::Nothing, 0};
    case Test::Always:
        break;
    }
    return {Kept::Everything, 0};
}

Viewport ViewportFor(std::int32_t x, std::int32_t y, std::uint32_t width, std::uint32_t height) noexcept
{
    const float wide = static_cast<float>(width), high = static_cast<float>(height);
    return {static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f + high, wide, -high, 0, 1};
}
} // namespace shadows
} // namespace septim
