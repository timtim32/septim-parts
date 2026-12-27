// Sums that strange numbers do not harm.
#ifndef SEPTIM_WEATHER_SRC_SUMS_H
#define SEPTIM_WEATHER_SRC_SUMS_H

#include <algorithm>
#include <cmath>
#include <limits>

namespace septim::weather
{
// Finite, also when both limits are not.
inline double Held(double x, double least, double most) noexcept
{
    const double held = std::isnan(x) ? least : std::min(std::max(x, least), most);
    return std::isfinite(held) ? held : 0;
}
// As a finite short number.
inline float Short(double x) noexcept
{
    constexpr double MOST = std::numeric_limits<float>::max();
    return std::isnan(x) ? 0 : static_cast<float>(std::min(std::max(x, -MOST), MOST));
}
inline double Share(double x) noexcept { return Held(x, 0, 1); }
inline float OfByte(std::uint8_t byte) noexcept { return static_cast<float>(byte) / 255; }
inline double HourOfDay(double hour) noexcept { return std::isfinite(hour) ? Held(hour, 0, 24) : 0; }
// Always from 0 up to `most`, without it.
inline double Round(double x, double most) noexcept
{
    const double rest = std::isfinite(x) ? std::fmod(x, most) : 0;
    const double up = rest < 0 ? rest + most : rest;
    return up < most ? up : 0;
}
// 0 up to `from`, 1 from `to` on, straight between. Without a length it jumps.
inline double Ramp(double x, double from, double to) noexcept
{
    return to > from ? Share((x - from) / (to - from)) : (x >= from ? 1 : 0);
}
} // namespace septim::weather

#endif
