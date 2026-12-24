#include "septim/core/Points.h"

namespace septim
{
namespace core
{
namespace
{
constexpr double LONGEST = 1e100; // Longer than any three floats, unless one of them is endless.

// In doubles the square of the smallest float is still far from 0.
Point3 AtLength1(double x, double y, double z, double shortest)
{
    const double length = std::sqrt(x * x + y * y + z * z);
    if (!(length > shortest && length <= LONGEST))
        return {0, 0, 0};
    return {static_cast<float>(x / length), static_cast<float>(y / length), static_cast<float>(z / length)};
}
} // namespace

Point3 DirectionOfAny(const Point3& p) noexcept { return AtLength1(p.x, p.y, p.z, 0); }

Point3 CrossDirection(const Point3& a, const Point3& b) noexcept
{
    const double ax = a.x, ay = a.y, az = a.z, bx = b.x, by = b.y, bz = b.z;
    return AtLength1(ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx, SHORTEST);
}

Point3 Perpendicular(const Point3& p) noexcept
{
    const float x = std::fabs(p.x), y = std::fabs(p.y), z = std::fabs(p.z);
    // Times the axis along which it is smallest: there the outcome is the longest.
    if (x <= y && x <= z)
        return AtLength1(0, p.z, -static_cast<double>(p.y), 0);
    if (y <= z)
        return AtLength1(-static_cast<double>(p.z), 0, p.x, 0);
    return AtLength1(p.y, -static_cast<double>(p.x), 0, 0);
}
} // namespace core
} // namespace septim
