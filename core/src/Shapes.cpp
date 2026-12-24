#include "septim/core/Shapes.h"

namespace septim
{
namespace core
{
Ball BallAround(const Point3* points, std::size_t count) noexcept
{
    if (count == 0)
        return {{0, 0, 0}, 0};
    Point3 low = points[0], high = points[0];
    for (std::size_t i = 1; i < count; ++i)
    {
        const Point3& p = points[i];
        low = {Min(p.x, low.x), Min(p.y, low.y), Min(p.z, low.z)};
        high = {Max(p.x, high.x), Max(p.y, high.y), Max(p.z, high.z)};
    }
    const Point3 middle = (low + high) * 0.5f;
    float most = 0;
    for (std::size_t i = 0; i < count; ++i)
        most = Max(LengthSquared(points[i] - middle), most);
    return {middle, std::sqrt(most)};
}

Ball Join(const Ball& a, const Ball& b) noexcept
{
    const Point3 way = a.middle - b.middle;
    const float squared = LengthSquared(way), difference = a.radius - b.radius;
    if (difference * difference >= squared)
        return difference >= 0 ? a : b;
    const float distance = std::sqrt(squared);
    const float radius = 0.5f * (distance + b.radius + a.radius);
    if (!(distance > SHORTEST))
        return {a.middle, radius};
    // From b, because then the last digit is the one that was measured.
    const Point3 step = way * ((distance + difference) / (2 * distance));
    return {b.middle + step, radius};
}

Meeting Meet(float time, const Ball& a, const Point3& speedA, const Ball& b, const Point3& speedB) noexcept
{
    const double x = double{b.middle.x} - a.middle.x, y = double{b.middle.y} - a.middle.y,
                 z = double{b.middle.z} - a.middle.z;
    const double vx = double{speedB.x} - speedA.x, vy = double{speedB.y} - speedA.y, vz = double{speedB.z} - speedA.z;
    const double radii = double{a.radius} + b.radius;
    const double apart = x * x + y * y + z * z - radii * radii; // Below 0 when they touch.
    double when = 0;
    if (!(apart <= 0))
    {
        // The first moment at which the distance is the sum of the radii.
        const double speed = vx * vx + vy * vy + vz * vz, closing = -(x * vx + y * vy + z * vz);
        const double under = closing * closing - speed * apart;
        if (!(closing > 0) || !(under >= 0))
            return {};
        when = apart / (closing + std::sqrt(under));
        if (!(when <= time))
            return {};
    }
    Meeting r;
    r.meet = true;
    r.time = static_cast<float>(when);
    const Point3 atA = a.middle + speedA * r.time, atB = b.middle + speedB * r.time;
    r.normalA = atB - atA;
    Normalize(r.normalA);
    r.normalB = -r.normalA;
    r.point = apart > 0 ? atA + r.normalA * a.radius : (atA + atB) * 0.5f;
    return r;
}

ViewPlanes PlanesOf(const View& view, const Matrix& turn, const Point3& place) noexcept
{
    const Point3 forward = turn.Column(0), up = turn.Column(1), right = turn.Column(2);
    ViewPlanes r;
    const float along = Dot(forward, place);
    r.planes[0] = {forward, along + view.nearest};
    r.planes[1] = {-forward, -(along + view.farthest)};
    if (view.flat)
    {
        const float across = Dot(right, place), height = Dot(up, place);
        r.planes[2] = {right, across + view.left};
        r.planes[3] = {-right, -(across + view.right)};
        r.planes[4] = {-up, -(height + view.top)};
        r.planes[5] = {up, height + view.bottom};
        return r;
    }
    // Through the camera, and through the border at a distance of 1.
    const auto through = [&](const Point3& inwards, float border)
    { return ThroughPoint(Direction(inwards + forward * border), place); };
    r.planes[2] = through(right, -view.left);
    r.planes[3] = through(-right, view.right);
    r.planes[4] = through(-up, view.top);
    r.planes[5] = through(up, -view.bottom);
    return r;
}
} // namespace core
} // namespace septim
