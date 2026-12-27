// Sums that strange numbers do not harm.
#ifndef SEPTIM_CONTROLS_SRC_SUMS_H
#define SEPTIM_CONTROLS_SRC_SUMS_H

#include <algorithm>
#include <cmath>
#include <limits>

namespace septim::controls
{
constexpr double DEGREE = 3.14159265358979323846 / 180;

// `least` when x is no number.
inline double Held(double x, double least, double most) noexcept
{
    return std::isnan(x) ? least : std::min(std::max(x, least), most);
}
// As a finite short number.
inline float Short(double x) noexcept
{
    constexpr double MOST = std::numeric_limits<float>::max();
    return std::isnan(x) ? 0 : static_cast<float>(std::min(std::max(x, -MOST), MOST));
}
// The time of a picture. No picture lasts longer than a day.
inline double Seconds(double seconds) noexcept { return Held(seconds, 0, 86400); }
// Always from 0 up to `most`, without it.
inline double Round(double x, double most) noexcept
{
    const double rest = std::isfinite(x) ? std::fmod(x, most) : 0;
    const double up = rest < 0 ? rest + most : rest;
    return up < most ? up : 0;
}
} // namespace septim::controls

#endif
