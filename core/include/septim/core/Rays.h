// A ray against a ball and against a triangle. It has a start and a direction, and no end. The direction need not have
// length 1: "along" counts in directions, so a hit is at start + direction * along.
#ifndef SEPTIM_CORE_RAYS_H
#define SEPTIM_CORE_RAYS_H

#include "septim/core/Shapes.h"

namespace septim
{
namespace core
{
struct Ray
{
    Point3 start, direction;
};
// In the space of a thing that stands at `placement`, so that its triangles can stay as they are. The direction does
// not get length 1 there, and "along" is then the same number in both spaces.
inline Ray InSpaceOf(const Placement& placement, const Ray& a)
{
    const float part = 1 / placement.size;
    return {TurnedBack(placement.turn, a.start - placement.move) * part,
            TurnedBack(placement.turn, a.direction) * part};
}

// Three doubles, only for within a function.
struct Wide3
{
    double x, y, z;
};
inline Wide3 WideStep(const Point3& from, const Point3& to)
{
    return {double{to.x} - from.x, double{to.y} - from.y, double{to.z} - from.z};
}
inline double Dot(const Wide3& a, const Wide3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// Exactly the opposite when a and b change places. So every product stands by itself: a compiler that joins one with
// the sum rounds only one of the two.
inline Wide3 Cross(const Wide3& a, const Wide3& b)
{
    const double yz = a.y * b.z, zy = a.z * b.y;
    const double zx = a.z * b.x, xz = a.x * b.z;
    const double xy = a.x * b.y, yx = a.y * b.x;
    return {yz - zy, zx - xz, xy - yx};
}

// Touching counts, and so does a start in the ball or on it, whatever the direction.
inline bool Meets(const Ray& a, const Ball& b)
{
    const Wide3 way = WideStep(a.start, b.middle), direction{a.direction.x, a.direction.y, a.direction.z};
    const double outside = Dot(way, way) - double{b.radius} * b.radius;
    if (outside <= 0)
        return true;
    const double ahead = Dot(way, direction);
    return ahead > 0 && ahead * ahead >= outside * Dot(direction, direction);
}

struct TriangleHit
{
    Point3 point; // Also a * (1 - shareB - shareC) + b * shareB + c * shareC.
    float along;
    float shareB, shareC;
};
// Below this size of direction * ((b - a) x (c - a)) there is no hit: the ray goes along the triangle, or that is too
// small.
constexpr double SMALLEST_TRIANGLE = 1e-5;

// The sides and corners count, and a start in the triangle too. The front is where a, b and c go round against the
// clock; with `frontOnly` a ray from the other side does not hit. A ray through a side that two triangles share always
// hits one of them. `hit` stays as it was when there is none.
inline bool Meets(const Ray& ray, const Point3& a, const Point3& b, const Point3& c, bool frontOnly, TriangleHit& hit)
{
    const Wide3 direction{ray.direction.x, ray.direction.y, ray.direction.z};
    const Wide3 sideB = WideStep(a, b), sideC = WideStep(a, c), normal = Cross(sideB, sideC);
    const double against = Dot(direction, normal); // Below 0 when it comes from the front.
    if (!(against <= -SMALLEST_TRIANGLE || (against >= SMALLEST_TRIANGLE && !frontOnly)))
        return false;
    // All that follows is counted for a ray from the back.
    const double sign = against < 0 ? -1.0 : 1.0;
    // At which side of each side of the triangle the ray goes by. Each number hangs on the two corners of that side
    // alone, and changes its sign when they change places. So two triangles always agree about a side that they share.
    const Wide3 toA = WideStep(ray.start, a), toB = WideStep(ray.start, b), toC = WideStep(ray.start, c);
    const double byA = Dot(direction, Cross(toB, toC)) * sign, byB = Dot(direction, Cross(toC, toA)) * sign,
                 byC = Dot(direction, Cross(toA, toB)) * sign, depth = Dot(toA, normal) * sign;
    // One question: which of the four says no is a matter of chance, and a processor guesses badly at that.
    if (!((depth >= 0) & (byA >= 0) & (byB >= 0) & (byC >= 0)))
        return false;
    const double part = sign / against, shareB = byB * part, shareC = byC * part;
    hit.along = static_cast<float>(depth * part);
    hit.shareB = static_cast<float>(shareB);
    hit.shareC = static_cast<float>(shareC);
    hit.point = {static_cast<float>(a.x + sideB.x * shareB + sideC.x * shareC),
                 static_cast<float>(a.y + sideB.y * shareB + sideC.y * shareC),
                 static_cast<float>(a.z + sideB.z * shareB + sideC.z * shareC)};
    return true;
}
} // namespace core
} // namespace septim

#endif
