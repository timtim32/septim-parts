// Loose numbers. Everything here is a float of 32 bits, and angles are in radians.
//
// All headers of this part can be read by C++14. Many functions have to give the same bits as before; there the order
// of a sum is chosen with care, so do not write it another way without running core_compare on both processors.
#ifndef SEPTIM_CORE_NUMBERS_H
#define SEPTIM_CORE_NUMBERS_H

#include <cmath>

namespace septim
{
namespace core
{
constexpr float PI = 3.14159265358979f;
constexpr float HALF_PI = 1.57079632679490f;
constexpr float TWO_PI = 6.28318530717959f;
constexpr float LARGEST = 3.402823466e+38f; // The game means "endless" by it.

inline float Sign(float v) { return v > 0 ? 1.0f : v < 0 ? -1.0f : 0.0f; }

// When neither is the smaller or the larger, as with 0 and -0 or with no number, it is b.
inline float Min(float a, float b) { return a < b ? a : b; }
inline float Max(float a, float b) { return a > b ? a : b; }

// 0.00000001 or less in size becomes 0. Minus zero stays.
inline float SmallToZero(float v) { return v != 0 && std::fabs(v) <= 1e-8f ? 0.0f : v; }

// Outside -1 to 1 as at the nearest border, and what is no number as -1.
inline float Asin(float v) { return !(v > -1) ? -HALF_PI : v < 1 ? std::asin(v) : HALF_PI; }
inline float Acos(float v) { return !(v > -1) ? PI : v < 1 ? std::acos(v) : 0.0f; }

struct SineCosine
{
    float sine, cosine;
};
inline SineCosine SinCos(float angle)
{
    // Side by side, so that a library that has one function for both can use it.
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    return {sine, cosine};
}

// From one number of the game's own `rand`, 0 to 32767. Both ends are possible.
constexpr int LARGEST_RANDOM = 32767;
inline float Random01(int number) { return static_cast<float>(number) / LARGEST_RANDOM; }
inline float RandomBothSides(int number) { return static_cast<float>(2 * number - LARGEST_RANDOM) / LARGEST_RANDOM; }
} // namespace core
} // namespace septim

#endif
