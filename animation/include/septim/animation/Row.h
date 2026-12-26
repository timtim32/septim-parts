// A row of values that belongs to someone else.
#ifndef SEPTIM_ANIMATION_ROW_H
#define SEPTIM_ANIMATION_ROW_H

#include <cstddef>

namespace septim::animation
{
template <typename T> struct Row
{
    const T* first = nullptr;
    std::size_t count = 0;

    const T* begin() const noexcept { return first; }
    const T* end() const noexcept { return first + count; }
    std::size_t size() const noexcept { return count; }
    const T& operator[](std::size_t i) const noexcept { return first[i]; }
};
} // namespace septim::animation

#endif
