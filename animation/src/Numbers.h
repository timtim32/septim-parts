// How the values of a channel lie in the memory of an animation, and small helpers for both sides of it.
#ifndef SEPTIM_ANIMATION_NUMBERS_H
#define SEPTIM_ANIMATION_NUMBERS_H

#include "septim/animation/AnimationData.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>

namespace septim::animation::detail
{
template <typename V> inline constexpr std::size_t WIDTH = 1;
template <> inline constexpr std::size_t WIDTH<Vec3> = 3;
template <> inline constexpr std::size_t WIDTH<Turn> = 4;

template <typename V> using Parts = std::array<double, WIDTH<V>>;

inline Parts<float> Split(float v) { return {v}; }
inline Parts<Vec3> Split(const Vec3& v) { return {v.x, v.y, v.z}; }
inline Parts<Turn> Split(const Turn& v) { return {v.w, v.x, v.y, v.z}; }

// A double beyond the range of a float must not be cast to one.
inline float ToFloat(double v)
{
    constexpr double MOST = std::numeric_limits<float>::max();
    return static_cast<float>(std::min(std::max(v, -MOST), MOST));
}

// A key of a Curve has its value and two numbers more for each part: the slopes that arrive and leave, or for a turn
// the two helpers.
inline constexpr std::size_t CURVE_WIDTH = 3;

// How finely the length along a path is worked out: so many steps for each piece of its curve.
inline constexpr std::size_t PATH_STEPS = 16;
} // namespace septim::animation::detail

#endif
