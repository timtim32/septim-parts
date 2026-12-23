// Colours of three numbers, or four with alpha. A new one is black, with alpha 0.
#ifndef SEPTIM_CORE_COLOUR_H
#define SEPTIM_CORE_COLOUR_H

#include "septim/core/Numbers.h"

namespace septim
{
namespace core
{
struct Colour
{
    float r = 0, g = 0, b = 0;
};
struct ColourAlpha
{
    float r = 0, g = 0, b = 0, a = 0;
};

inline ColourAlpha Black() { return {0, 0, 0, 1}; }
inline ColourAlpha White() { return {1, 1, 1, 1}; }

inline Colour operator+(const Colour& a, const Colour& b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
inline Colour operator*(const Colour& a, const Colour& b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
inline Colour operator*(const Colour& a, float s) { return {a.r * s, a.g * s, a.b * s}; }
inline Colour operator/(const Colour& a, float s) { return {a.r / s, a.g / s, a.b / s}; }
inline bool operator==(const Colour& a, const Colour& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
inline bool operator!=(const Colour& a, const Colour& b) { return !(a == b); }

inline ColourAlpha operator+(const ColourAlpha& a, const ColourAlpha& b)
{
    return {a.r + b.r, a.g + b.g, a.b + b.b, a.a + b.a};
}
inline ColourAlpha operator*(const ColourAlpha& a, const ColourAlpha& b)
{
    return {a.r * b.r, a.g * b.g, a.b * b.b, a.a * b.a};
}
inline ColourAlpha operator*(const ColourAlpha& a, float s) { return {a.r * s, a.g * s, a.b * s, a.a * s}; }
inline ColourAlpha operator/(const ColourAlpha& a, float s) { return {a.r / s, a.g / s, a.b / s, a.a / s}; }
inline bool operator==(const ColourAlpha& a, const ColourAlpha& b)
{
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
inline bool operator!=(const ColourAlpha& a, const ColourAlpha& b) { return !(a == b); }

// Above 1 becomes 1. Below 0 stays.
inline Colour Limited(const Colour& c) { return {Min(1, c.r), Min(1, c.g), Min(1, c.b)}; }

// White is 0.99.
inline float Brightness(const Colour& c) { return 0.31f * c.r + 0.36f * c.g + 0.32f * c.b; }
} // namespace core
} // namespace septim

#endif
