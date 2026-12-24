#include "septim/core/Camera.h"

namespace septim
{
namespace core
{
namespace
{
Wide3 Wide(const Point3& p) { return {p.x, p.y, p.z}; }
Wide3 operator*(const Wide3& p, double s) { return {p.x * s, p.y * s, p.z * s}; }
Wide3 operator+(const Wide3& a, const Wide3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Point3 Narrow(const Wide3& p) { return {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)}; }
double Limited(double v, double least, double most) { return v > least ? (v < most ? v : most) : least; }

// The three directions of a camera.
struct Ways
{
    Wide3 ahead, up, right;
};
Ways WaysOf(const Matrix& a) { return {Wide(a.Column(0)), Wide(a.Column(1)), Wide(a.Column(2))}; }
} // namespace

bool FitToBall(View& view, const Placement& camera, const Ball& ball, const NearLimits& limits) noexcept
{
    const double distance = Dot(Wide(camera.turn.Column(0)), WideStep(camera.move, ball.middle));
    const float farthest = static_cast<float>(distance + ball.radius);
    if (!(farthest > 0))
        return false;
    view.farthest = farthest;
    view.nearest = static_cast<float>(distance - ball.radius);
    view = LimitNear(view, limits);
    return true;
}

bool LookAt(const Point3& place, const Point3& point, const Point3& up, Matrix& turn) noexcept
{
    constexpr double NEAREST = 1e-5, SMALLEST_SINE = 1e-6;
    const Wide3 way = WideStep(place, point), high = Wide(up);
    const double distance = std::sqrt(Dot(way, way)), height = std::sqrt(Dot(high, high));
    if (!(distance >= NEAREST) || !(height > 0))
        return false;
    const Wide3 ahead = way * (1 / distance), across = Cross(ahead, high * (1 / height));
    const double sine = std::sqrt(Dot(across, across));
    if (!(sine > SMALLEST_SINE))
        return false;
    const Wide3 right = across * (1 / sine);
    turn = FromColumns(Narrow(ahead), Narrow(Cross(right, ahead)), Narrow(right));
    return true;
}

ToScreen ToScreenOf(const View& view, const Placement& camera) noexcept
{
    const Ways ways = WaysOf(camera.turn);
    const Wide3 place = Wide(camera.move);
    ToScreen r;
    const auto set = [&](int row, const Wide3& way, double more)
    {
        r.m[row][0] = static_cast<float>(way.x);
        r.m[row][1] = static_cast<float>(way.y);
        r.m[row][2] = static_cast<float>(way.z);
        r.m[row][3] = static_cast<float>(more - Dot(way, place));
    };
    // The middle of the view lies at 0. With perspective it moves with the distance.
    const double wide = 1 / (double{view.right} - view.left), high = 1 / (double{view.top} - view.bottom),
                 deep = 1 / (double{view.farthest} - view.nearest);
    const double middleX = -(double{view.left} + view.right) * wide, middleY = -(double{view.bottom} + view.top) * high;
    if (view.flat)
    {
        set(0, ways.right * (2 * wide), middleX);
        set(1, ways.up * (2 * high), middleY);
        set(2, ways.ahead * deep, -double{view.nearest} * deep);
        set(3, {0, 0, 0}, 1);
        return r;
    }
    set(0, ways.right * (2 * wide) + ways.ahead * middleX, 0);
    set(1, ways.up * (2 * high) + ways.ahead * middleY, 0);
    set(2, ways.ahead * (view.farthest * deep), -double{view.nearest} * view.farthest * deep);
    set(3, ways.ahead, 0);
    return r;
}

Corners OnScreen(const View& view, const Placement& camera, const Ball& ball) noexcept
{
    const Ways ways = WaysOf(camera.turn);
    const Wide3 way = WideStep(camera.move, ball.middle);
    const double ahead = Dot(way, ways.ahead), radius = ball.radius;
    if (!view.flat && !(ahead > radius))
        return {{-1, -1, 0}, {1, 1, 1}};

    // Rounding must not make it smaller.
    constexpr double MORE = 1e-6;
    Corners r;
    const auto across = [&](const Wide3& direction, double from, double to, float& low, float& high)
    {
        const double aside = Dot(way, direction);
        double least = aside - radius, most = aside + radius;
        if (!view.flat)
        {
            // Seen from the side the ball is a circle. The two lines through the camera that touch it say how far it
            // reaches at distance 1.
            const double squared = radius * radius, under = 1 / (ahead * ahead - squared);
            const double reach = radius * std::sqrt(ahead * ahead + aside * aside - squared);
            least = (ahead * aside - reach) * under;
            most = (ahead * aside + reach) * under;
        }
        const double scale = 2 / (to - from);
        low = static_cast<float>(Limited((least - from) * scale - 1 - MORE, -1, 1));
        high = static_cast<float>(Limited((most - from) * scale - 1 + MORE, -1, 1));
    };
    across(ways.right, view.left, view.right, r.low.x, r.high.x);
    across(ways.up, view.bottom, view.top, r.low.y, r.high.y);
    const auto depth = [&](double distance)
    {
        const double share = (distance - view.nearest) / (double{view.farthest} - view.nearest);
        return view.flat ? share : share * view.farthest / distance;
    };
    r.low.z = static_cast<float>(Limited(depth(ahead - radius) - MORE, 0, 1));
    r.high.z = static_cast<float>(Limited(depth(ahead + radius) + MORE, 0, 1));
    return r;
}

Ray RayThrough(const View& view, const Placement& camera, const Point2& place) noexcept
{
    const Ways ways = WaysOf(camera.turn);
    const Wide3 aside = ways.right * place.x + ways.up * place.y;
    if (view.flat)
        return {Narrow(Wide(camera.move) + aside), camera.turn.Column(0)};
    const Wide3 way = ways.ahead + aside;
    return {camera.move, Narrow(way * (1 / std::sqrt(Dot(way, way))))};
}

namespace
{
// What a camera sees from its own place up to `farthest`: a pyramid with its top in the camera.
struct Pyramid
{
    Wide3 points[5];  // The top first, and then round.
    Wide3 normals[5]; // Of its faces, of any length.
    Wide3 edges[6];   // The directions of its edges.
};
Pyramid PyramidOf(const View& view, const Placement& camera, const Point3& from)
{
    const Ways ways = WaysOf(camera.turn);
    Pyramid r;
    r.points[0] = WideStep(from, camera.move);
    const float x[4] = {view.left, view.right, view.right, view.left},
                y[4] = {view.top, view.top, view.bottom, view.bottom};
    for (int i = 0; i < 4; ++i)
    {
        r.edges[i] = ways.ahead + ways.right * x[i] + ways.up * y[i];
        r.points[i + 1] = r.points[0] + r.edges[i] * view.farthest;
    }
    r.edges[4] = ways.right;
    r.edges[5] = ways.up;
    for (int i = 0; i < 4; ++i)
        r.normals[i] = Cross(r.edges[i], r.edges[(i + 1) % 4]);
    r.normals[4] = ways.ahead;
    return r;
}
// Whether everything of one lies before everything of the other in this direction, with more than `gap` between them.
bool Apart(const Pyramid& a, const Pyramid& b, const Wide3& direction, double gap)
{
    double lowA = Dot(a.points[0], direction), highA = lowA, lowB = Dot(b.points[0], direction), highB = lowB;
    for (int i = 1; i < 5; ++i)
    {
        const double atA = Dot(a.points[i], direction), atB = Dot(b.points[i], direction);
        lowA = atA < lowA ? atA : lowA;
        highA = atA > highA ? atA : highA;
        lowB = atB < lowB ? atB : lowB;
        highB = atB > highB ? atB : highB;
    }
    const double between = lowA - highB > lowB - highA ? lowA - highB : lowB - highA;
    return between > 0 && between * between > gap * gap * Dot(direction, direction);
}
float LargestOf(const Point3& p) { return Max(std::fabs(p.x), Max(std::fabs(p.y), std::fabs(p.z))); }
} // namespace

bool Overlap(const View& a, const Placement& cameraA, const View& b, const Placement& cameraB) noexcept
{
    // Two bodies without hollows are apart only when they are so along the normal of a face, or square to an edge of
    // each.
    const Pyramid one = PyramidOf(a, cameraA, cameraA.move), other = PyramidOf(b, cameraB, cameraA.move);
    const double gap = 1e-6 * Max(Max(LargestOf(cameraA.move), LargestOf(cameraB.move)), Max(a.farthest, b.farthest));
    for (int i = 0; i < 5; ++i)
        if (Apart(one, other, one.normals[i], gap) || Apart(one, other, other.normals[i], gap))
            return false;
    for (const Wide3& edge : one.edges)
        for (const Wide3& with : other.edges)
            if (Apart(one, other, Cross(edge, with), gap))
                return false;
    return true;
}
} // namespace core
} // namespace septim
