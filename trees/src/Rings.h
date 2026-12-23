// The line that a trunk or branch follows.
#ifndef SEPTIM_TREES_RINGS_H
#define SEPTIM_TREES_RINGS_H

#include <cmath>
#include <cstdint>
#include <vector>

namespace septim::trees::detail
{
// A point or a direction, with z up and the foot of the tree at 0.
struct Place
{
    double x = 0, y = 0, z = 0;
};

inline double Dot(const Place& a, const Place& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Place Cross(const Place& a, const Place& b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline Place operator+(const Place& a, const Place& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Place operator-(const Place& a, const Place& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Place operator*(const Place& a, double by) { return {a.x * by, a.y * by, a.z * by}; }

struct Ring
{
    double along = 0; // Where it stands, from 0 at the foot to 1 at the end.
    Place centre;
    // Where the trunk or branch goes from here, and two directions of length 1 at right angles to it and to each other.
    // They turn along with every bend. The first point of a ring lies toward `side`, the next ones away from `front`.
    Place forward, front, side;
    double radius = 0; // Without bulges. Can be a little below 0 at the end, when it varies there.
};

// A trunk or a branch.
struct Stem
{
    static constexpr std::uint32_t NONE = 0xffffffff;

    std::uint32_t parent = NONE; // The number of the branch it grows on, or none for the trunk and what grows on it.
    std::uint32_t level = 0;     // 0 is the trunk, 1 grows on it, 2 on those, and so on.
    std::uint32_t seed = 0;
    double onParent = 0; // Where it starts, from 0 at the foot of its parent to 1 at the end.
    double length = 0;
    double direction = 0;  // In which it leaves its parent, from -180 to 180 degrees.
    double wind = 0;       // How strongly it follows the wind by itself.
    double windBefore = 0; // The weight of its parent where it starts.
    double inside = 1;     // How deep in the crown it starts: 1 where the crown begins at the trunk, 0 at the tips.
    double darkAtFoot = 0; // How dark its bark is where it starts, from 0 to 1. Not used for the trunk.
    std::uint8_t windGroup = 0;
    std::vector<Ring> rings;

    // The surface, without the ends and divided by pi.
    double Surface() const
    {
        double sum = 0;
        for (std::size_t i = 1; i < rings.size(); ++i)
        {
            const Place d = rings[i].centre - rings[i - 1].centre;
            sum += std::sqrt(Dot(d, d)) * (std::fabs(rings[i].radius) + std::fabs(rings[i - 1].radius));
        }
        return sum;
    }
};
} // namespace septim::trees::detail

#endif
