// What the rules count with. The game counts with numbers of about 7 digits, and so do these: a price or a chance can
// hang on the last one. Whatever goes in, a finite number comes out.
#ifndef SEPTIM_RULES_SUMS_H
#define SEPTIM_RULES_SUMS_H

#include <algorithm>
#include <cmath>
#include <limits>

namespace septim::rules
{
// The end of every sum: no number becomes 0, and an endless one the largest there is.
inline float Out(float x)
{
    constexpr float MOST = std::numeric_limits<float>::max();
    return std::isnan(x) ? 0 : std::min(std::max(x, -MOST), MOST);
}
// Finite too, also when a limit is not.
inline float Held(float x, float least, float most)
{
    return Out(std::isnan(x) ? least : std::min(std::max(x, least), most));
}
inline float AtLeast(float x, float least) { return std::isnan(x) ? least : std::max(x, least); }

// Throws away what is behind the point.
inline float Cut(float x) { return std::trunc(Out(x)); }
// The same as a whole number, as far as one goes.
inline int Whole(float x)
{
    x = Cut(x);
    return x >= 2147483648.0f ? 2147483647 : x <= -2147483648.0f ? -2147483647 - 1 : static_cast<int>(x);
}
inline int WholeUp(float x) { return Whole(std::ceil(Out(x))); }

// 0 for a part of nothing.
inline float Part(float of, float all) { return all == 0 ? 0 : Out(of / all); }
// 0 where there is no such power.
inline float Power(float x, float to) { return Out(std::pow(x, to)); }
inline float Root(float x) { return x > 0 ? std::sqrt(x) : 0; }
} // namespace septim::rules

#endif
