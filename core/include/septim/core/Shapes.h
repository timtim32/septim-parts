// Balls, planes, and what a camera sees.
#ifndef SEPTIM_CORE_SHAPES_H
#define SEPTIM_CORE_SHAPES_H

#include "septim/core/Placement.h"

#include <cstdint>

namespace septim
{
namespace core
{
enum class Side
{
    Neither = 0,
    Positive = 1, // Where the normal points.
    Negative = 2,
};

// Dot(normal, p) - constant is the distance of p. Mind the minus.
struct Plane
{
    Point3 normal{0, 0, 0};
    float constant = 0;
};
inline Plane ThroughPoint(const Point3& normal, const Point3& p) { return {normal, Dot(normal, p)}; }
inline float Distance(const Plane& a, const Point3& p) { return Dot(a.normal, p) - a.constant; }
inline Side SideOf(const Plane& a, const Point3& p)
{
    const float distance = Distance(a, p);
    return distance > 0 ? Side::Positive : distance < 0 ? Side::Negative : Side::Neither;
}

struct Ball
{
    Point3 middle;
    float radius;
};
inline Side SideOf(const Plane& a, const Ball& b)
{
    const float distance = Distance(a, b.middle);
    return distance <= -b.radius ? Side::Negative : distance >= b.radius ? Side::Positive : Side::Neither;
}

// About the middle of the smallest upright box around the points. Zeros without points.
Ball BallAround(const Point3* points, std::size_t count) noexcept;
inline Ball operator*(const Placement& a, const Ball& b) { return {a * b.middle, b.radius * a.size}; }
// The smallest ball around both.
Ball Join(const Ball& a, const Ball& b) noexcept;

// Whether two balls that move at an even speed touch between now and `time`.
struct Meeting
{
    bool meet = false;
    float time = 0;                            // 0 when they touch already.
    Point3 point{0, 0, 0};                     // On the ball a, or halfway between the middles when they touch already.
    Point3 normalA{0, 0, 0}, normalB{0, 0, 0}; // From a to b, and the opposite.
};
Meeting Meet(float time, const Ball& a, const Point3& speedA, const Ball& b, const Point3& speedB) noexcept;

// What a camera sees. The first four are at a distance of 1, or as they are in a flat view.
struct View
{
    float left, right, top, bottom, nearest, farthest;
    bool flat;
};
struct ViewPlanes
{
    // Nearest, farthest, left, right, top, bottom, with the normals inwards.
    Plane planes[6];
    std::uint32_t used = 0x3F; // A bit for each.
};
// The camera looks along column 0 of its matrix. Up is column 1 and right is column 2.
ViewPlanes PlanesOf(const View& view, const Matrix& turn, const Point3& place) noexcept;

// Whether anything of the ball can be seen. Of `used`, a bit for each plane as in ViewPlanes, only those that are on
// take part. A plane that has the whole ball on its inner side goes off, because it has everything within the ball
// there too.
//
// From the top of the scene down: each thing gets a copy of the `used` of what it hangs under, and gives it on to what
// hangs under it. When the answer is no, `used` means nothing any more, and nothing under the thing is in sight either.
inline bool InSight(const ViewPlanes& view, const Ball& ball, std::uint32_t& used)
{
    for (std::uint32_t i = 0, left = used & 0x3F; left != 0; ++i, left >>= 1)
    {
        if ((left & 1) == 0)
            continue;
        const float distance = Distance(view.planes[i], ball.middle);
        if (distance <= -ball.radius)
            return false;
        if (distance >= ball.radius)
            used &= ~(1u << i);
    }
    return true;
}

// Upright, as it stands in a model file. Half a size can be below 0: then low and high change places.
struct Box
{
    Point3 middle, half;
};
struct Corners
{
    Point3 low, high;
};
inline Corners CornersOf(const Box& a) { return {a.middle - a.half, a.middle + a.half}; }

struct Rectangle
{
    float left, right, top, bottom;
};
} // namespace core
} // namespace septim

#endif
