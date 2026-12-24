// Sight, camera, ray and box, from the definitions in core/SIGHT.md.
#include "Check.h"

#include "septim/core/Camera.h"

#include <cmath>
#include <cstdint>
#include <random>
#include <type_traits>

using namespace septim::core;

static_assert(sizeof(Box) == 24 && sizeof(ToScreen) == 64 && std::is_trivially_copyable<Box>::value, "");

namespace
{
bool Near(float a, float b, float limit = 1e-5f) { return std::fabs(a - b) <= limit; }
bool Near(const Point3& a, const Point3& b, float limit = 1e-5f)
{
    return Near(a.x, b.x, limit) && Near(a.y, b.y, limit) && Near(a.z, b.z, limit);
}

struct Chance
{
    std::mt19937 random;
    explicit Chance(std::uint32_t seed) : random(seed) {}
    // The same numbers with every library.
    float Between(float low, float high)
    {
        return low + (high - low) * (static_cast<float>(random() >> 8) / 16777216.0f);
    }
    Point3 Point(float size) { return {Between(-size, size), Between(-size, size), Between(-size, size)}; }
};

const Placement STRAIGHT{Identity(), {0, 0, 0}, 1};
const View WIDE{-1, 1, 0.5f, -0.5f, 1, 100, false}, FLAT{-20, 40, 30, -10, 5, 105, true};

// Where a point of the world comes on the screen.
Point3 Put(const ToScreen& s, const Point3& p, float* w = nullptr)
{
    float r[4];
    for (int i = 0; i < 4; ++i)
        r[i] = s.m[i][0] * p.x + s.m[i][1] * p.y + s.m[i][2] * p.z + s.m[i][3];
    if (w)
        *w = r[3];
    return {r[0] / r[3], r[1] / r[3], r[2] / r[3]};
}
Point3 InWorld(const Placement& camera, float ahead, float up, float right)
{
    return camera.move + camera.turn * Point3{ahead, up, right};
}
} // namespace

TEST_CASE("sight: planes go off, and only those that are on take part")
{
    const ViewPlanes view = PlanesOf(WIDE, STRAIGHT.turn, STRAIGHT.move);
    std::uint32_t used = view.used;
    CHECK(InSight(view, {{50, 0, 0}, 1}, used));
    CHECK_EQ(used, 0u); // Wholly within.
    used = 0x3F;
    CHECK(InSight(view, {{1.5f, 0, 0}, 1}, used));
    CHECK_EQ(used & 1u, 1u);
    CHECK_EQ(used & 2u, 0u);
    used = 0x3F;
    CHECK(!InSight(view, {{-5, 0, 0}, 1}, used));
    used = 0x3E; // Without the nearest one it may be behind the camera, but it is still beside the others.
    CHECK(!InSight(view, {{-5, 0, 0}, 1}, used));
    used = 0x02;
    CHECK(InSight(view, {{-5, 0, 0}, 1}, used));
    CHECK_EQ(used, 0u);
    used = 0;
    CHECK(InSight(view, {{-5000, 0, 0}, 1}, used));
    // Touching from outside is out of sight, and touching from inside is wholly within.
    used = 0x01;
    CHECK(!InSight(view, {{0, 0, 0}, 1}, used));
    used = 0x01;
    CHECK(InSight(view, {{2, 0, 0}, 1}, used));
    CHECK_EQ(used, 0u);

    // Nothing that can be seen is ever called out of sight.
    Chance chance(1);
    for (int i = 0; i < 20000; ++i)
    {
        const float ahead = chance.Between(1.01f, 99);
        const Point3 seen{ahead, chance.Between(-0.49f, 0.49f) * ahead, chance.Between(-0.99f, 0.99f) * ahead};
        Point3 way = chance.Point(1);
        Normalize(way);
        const float radius = chance.Between(0.1f, 50);
        used = 0x3F;
        if (!InSight(view, {seen + way * (radius * 0.99f), radius}, used))
            return void(CHECK(false));
    }
}

TEST_CASE("sight: two views that share space")
{
    const View view{-0.5f, 0.5f, 0.5f, -0.5f, 1, 100, false};
    const auto at = [](const Point3& place, const Matrix& turn) { return Placement{turn, place, 1}; };
    const Matrix back{{{-1, 0, 0}, {0, 1, 0}, {0, 0, -1}}};
    CHECK(Overlap(view, STRAIGHT, view, STRAIGHT));
    CHECK(Overlap(view, STRAIGHT, view, at({50, 0, 0}, Identity())));   // One within the other.
    CHECK(Overlap(view, at({50, 0, 0}, Identity()), view, STRAIGHT));   // And the other way.
    CHECK(!Overlap(view, STRAIGHT, view, at({-1, 0, 0}, back)));        // Back to back.
    CHECK(Overlap(view, STRAIGHT, view, at({150, 0, 0}, back)));        // Face to face.
    CHECK(!Overlap(view, STRAIGHT, view, at({201, 0, 0}, back)));       // Too far away.
    CHECK(!Overlap(view, STRAIGHT, view, at({0, 101, 0}, Identity()))); // Beside each other.
    CHECK(Overlap(view, STRAIGHT, view, at({0, 99, 0}, Identity())));
    // Thin ones that cross, without a corner of either in the other.
    const View thin{-0.01f, 0.01f, 0.01f, -0.01f, 1, 100, false};
    const Matrix aside{{{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}}; // Looks along y.
    CHECK(Overlap(thin, STRAIGHT, thin, at({50, -50, 0}, aside)));
    CHECK(!Overlap(thin, STRAIGHT, thin, at({50, -50, 2}, aside)));

    // Whoever finds a point in both must hear yes.
    Chance chance(2);
    int found = 0, no = 0;
    for (int i = 0; i < 3000; ++i)
    {
        const View a{-chance.Between(0.1f, 1.5f), 0, 0, 0, 1, chance.Between(10, 200), false}, b = a;
        View one = a, other = b;
        one.right = -one.left;
        one.top = chance.Between(0.1f, 1.5f);
        one.bottom = -one.top;
        other.left = -chance.Between(0.1f, 1.5f);
        other.right = -other.left;
        other.top = one.right;
        other.bottom = -other.top;
        const Point3 angles = chance.Point(3), more = chance.Point(3), move = chance.Point(5000);
        const Placement first{FromAnglesXYZ(angles.x, angles.y, angles.z), move, 1},
            second{FromAnglesXYZ(more.x, more.y, more.z), move + chance.Point(200), 1};
        const bool yes = Overlap(one, first, other, second);
        CHECK(yes == Overlap(other, second, one, first));
        no += !yes;
        for (int k = 0; k < 60; ++k)
        {
            const float ahead = chance.Between(0, one.farthest);
            const Point3 p = InWorld(first, ahead, chance.Between(one.bottom, one.top) * ahead,
                                     chance.Between(one.left, one.right) * ahead);
            const Point3 in = TurnedBack(second.turn, p - second.move);
            if (in.x > 0 && in.x < other.farthest && std::fabs(in.y) < other.top * in.x &&
                std::fabs(in.z) < other.right * in.x)
            {
                ++found;
                if (!yes)
                    return void(CHECK(false));
            }
        }
    }
    CHECK(found > 1000 && no > 300);
}

TEST_CASE("camera: how near it may see, and closing in on a ball")
{
    View v = LimitNear({-1, 1, 1, -1, -5, 20000, false});
    CHECK(v.nearest == 2 && v.farthest == 20000 && v.left == -1);
    CHECK_EQ(LimitNear({-1, 1, 1, -1, 0, 10, false}).nearest, 0.1f);
    CHECK_EQ(LimitNear({-1, 1, 1, -1, 3, 10, false}).nearest, 3.0f);
    CHECK_EQ(LimitNear({-1, 1, 1, -1, 3, 10, false}, {5, 100}).nearest, 5.0f);

    v = WIDE;
    CHECK(FitToBall(v, STRAIGHT, {{50, 400, 0}, 10}));
    CHECK(v.nearest == 40 && v.farthest == 60);
    CHECK(FitToBall(v, STRAIGHT, {{5, 0, 0}, 10}));
    CHECK(v.nearest == 0.1f && v.farthest == 15);
    CHECK(FitToBall(v, STRAIGHT, {{-5, 0, 0}, 10})); // Its middle is behind the camera.
    CHECK(v.nearest == 0.1f && v.farthest == 5);
    CHECK(!FitToBall(v, STRAIGHT, {{-10, 0, 0}, 10}));
    CHECK(v.nearest == 0.1f && v.farthest == 5);
}

TEST_CASE("camera: looking at a point")
{
    Matrix m = Identity();
    CHECK(LookAt({1, 2, 3}, {1, 7, 3}, {3, 4, 0}, m));
    CHECK(Near(m.Column(0), {0, 1, 0}) && Near(m.Column(1), {1, 0, 0}) && Near(m.Column(2), {0, 0, -1}));
    const Matrix before = m;
    CHECK(!LookAt({1, 2, 3}, {1, 2, 3}, {0, 0, 1}, m));
    CHECK(!LookAt({1, 2, 3}, {1, 2, 9}, {0, 0, -4}, m));
    CHECK(!LookAt({1, 2, 3}, {1, 7, 9}, {0, 0, 0}, m));
    CHECK(m == before);
    Chance chance(3);
    for (int i = 0; i < 2000; ++i)
    {
        const Point3 place = chance.Point(100000), point = place + chance.Point(300);
        if (!CHECK(LookAt(place, point, {0, 0, 1}, m)))
            return;
        Point3 way = point - place;
        Normalize(way);
        const Matrix square = TurnedBack(m, m);
        bool good = Near(m.Column(0), way, 1e-6f) && m.m[2][1] >= 0 &&
                    Near(Cross(m.Column(0), m.Column(1)), m.Column(2), 1e-6f);
        for (int r = 0; r < 3; ++r)
            good = good && Near(square.Row(r), Identity().Row(r), 1e-6f);
        if (!good)
            return void(CHECK(false));
    }
}

TEST_CASE("camera: from the world to the screen, with perspective and flat")
{
    const Placement camera{FromAnglesXYZ(0.3f, -1.1f, 2.0f), {120, -40, 77}, 1};
    for (const View& v : {WIDE, FLAT, View{-0.2f, 0.7f, 0.9f, -0.4f, 2, 50, false}})
    {
        const ToScreen s = ToScreenOf(v, camera);
        for (const float ahead : {v.nearest, v.farthest})
            for (int corner = 0; corner < 4; ++corner)
            {
                const float away = v.flat ? 1 : ahead;
                const float right = corner & 1 ? v.right : v.left, up = corner & 2 ? v.top : v.bottom;
                float w = 0;
                const Point3 p = Put(s, InWorld(camera, ahead, up * away, right * away), &w);
                CHECK(Near(p, {corner & 1 ? 1.0f : -1.0f, corner & 2 ? 1.0f : -1.0f, ahead == v.nearest ? 0.0f : 1.0f},
                           2e-4f));
                CHECK(Near(w, away, 1e-3f));
            }
    }
}

TEST_CASE("camera: the rectangle of a ball holds all that can be seen of it, and is not much larger")
{
    Corners r = OnScreen(WIDE, STRAIGHT, {{50, 0, 0}, 5});
    // The lines that touch the ball: 5 / sqrt(50 * 50 - 5 * 5) at distance 1.
    CHECK(Near(r.high.x, 0.100504f) && Near(r.low.x, -0.100504f) && Near(r.high.y, 0.201008f));
    r = OnScreen(WIDE, STRAIGHT, {{4, 0, 0}, 5});
    CHECK(r.low == (Point3{-1, -1, 0}) && r.high == (Point3{1, 1, 1}));
    r = OnScreen(FLAT, STRAIGHT, {{55, 10, 10}, 6});
    CHECK(Near(r.low, {-0.2f, -0.3f, 0.44f}) && Near(r.high, {0.2f, 0.3f, 0.56f}));

    Chance chance(4);
    for (int i = 0; i < 1500; ++i)
    {
        const View& v = i % 5 == 0 ? FLAT : WIDE;
        const Point3 angles = chance.Point(3);
        const Placement camera{FromAnglesXYZ(angles.x, angles.y, angles.z), chance.Point(100), 1};
        const Ball ball{InWorld(camera, chance.Between(-5, 60), chance.Between(-40, 40), chance.Between(-40, 40)),
                        chance.Between(0.5f, 30)};
        const ToScreen s = ToScreenOf(v, camera);
        const Corners c = OnScreen(v, camera, ball);
        for (int k = 0; k < 300; ++k)
        {
            Point3 way = chance.Point(1);
            Normalize(way);
            float w = 0;
            const Point3 p = Put(s, ball.middle + way * ball.radius, &w);
            if (w <= 0 || std::fabs(p.x) > 1 || std::fabs(p.y) > 1 || p.z < 0 || p.z > 1)
                continue;
            constexpr float LESS = 1e-4f; // The rounding of this test itself.
            if (p.x < c.low.x - LESS || p.y < c.low.y - LESS || p.z < c.low.z - LESS || p.x > c.high.x + LESS ||
                p.y > c.high.y + LESS || p.z > c.high.z + LESS)
                return void(CHECK(false));
        }
    }
}

TEST_CASE("camera: a ray through the view, and a pixel")
{
    const Placement camera{FromAnglesXYZ(0.3f, -1.1f, 2.0f), {120, -40, 77}, 1};
    for (const View& v : {WIDE, FLAT})
    {
        const Point2 corner = FromPixel(v, {640, 0}, {640, 480});
        CHECK(corner == (Point2{v.right, v.top}));
        const Point2 place = FromPixel(v, {160, 360}, {640, 480});
        const Ray ray = RayThrough(v, camera, place);
        CHECK(Near(Length(ray.direction), 1, 1e-6f));
        const Point3 p = Put(ToScreenOf(v, camera), ray.start + ray.direction * 50);
        CHECK(Near(p.x, -0.5f, 1e-4f) && Near(p.y, -0.5f, 1e-4f));
        CHECK(v.flat || ray.start == camera.move);
    }
}

TEST_CASE("rays: against a ball")
{
    const Ball ball{{10, 0, 0}, 3};
    CHECK(Meets({{0, 0, 0}, {0.001f, 0, 0}}, ball));
    CHECK(!Meets({{0, 0, 0}, {-1, 0, 0}}, ball));
    CHECK(!Meets({{0, 0, 0}, {0, 1, 0}}, ball));
    CHECK(!Meets({{0, 0, 0}, {0, 0, 0}}, ball));
    CHECK(Meets({{0, 3, 0}, {5, 0, 0}}, ball)); // Just touching.
    CHECK(!Meets({{0, 3.001f, 0}, {5, 0, 0}}, ball));
    CHECK(Meets({{9, 0, 0}, {0, 0, 0}}, ball)); // Within, whatever the direction.
    CHECK(Meets({{13, 0, 0}, {1, 0, 0}}, ball));
}

TEST_CASE("rays: against a triangle")
{
    const Point3 a{0, 0, 0}, b{4, 0, 0}, c{0, 4, 0}; // The front looks along z.
    TriangleHit hit{};
    CHECK(Meets({{1, 2, 10}, {0, 0, -2}}, a, b, c, true, hit));
    CHECK(Near(hit.point, {1, 2, 0}) && hit.along == 5 && hit.shareB == 0.25f && hit.shareC == 0.5f);
    CHECK(Meets({{1, 2, -10}, {0, 0, 1}}, a, b, c, false, hit));
    CHECK(hit.along == 10 && hit.shareB == 0.25f && hit.shareC == 0.5f);
    hit.along = 7;
    CHECK(!Meets({{1, 2, -10}, {0, 0, 1}}, a, b, c, true, hit)); // From behind.
    CHECK(!Meets({{1, 2, 10}, {0, 0, 1}}, a, b, c, false, hit)); // It lies behind the start.
    CHECK(!Meets({{3, 3, 10}, {0, 0, -1}}, a, b, c, false, hit));
    CHECK(!Meets({{1, 2, 0}, {1, 0, 0}}, a, b, c, false, hit));                          // Along it.
    CHECK(!Meets({{0, 0, 5}, {0, 0, -1}}, a, {1e-3f, 0, 0}, {0, 1e-3f, 0}, false, hit)); // Too small.
    CHECK_EQ(hit.along, 7.0f);
    CHECK(Meets({{0.003f, 0.003f, 5}, {0, 0, -1}}, a, {0.0142f, 0, 0}, {0, 0.0142f, 0}, true, hit)); // 0.0001 is not.
    // Sides, corners, and a start in the triangle itself.
    for (const Point3& p : {a, b, c, Point3{2, 0, 0}, Point3{0, 2, 0}, Point3{2, 2, 0}})
    {
        CHECK(Meets({p + Point3{0, 0, 3}, {0, 0, -1}}, a, b, c, true, hit));
        CHECK(Meets({p, {0, 0, -1}}, a, b, c, true, hit));
        CHECK_EQ(hit.along, 0.0f);
    }
}

TEST_CASE("rays: no gap between two triangles that share a side")
{
    Chance chance(5);
    int gaps = 0, both = 0;
    for (int i = 0; i < 300000; ++i)
    {
        // Far from the middle of the world, where rounding is large.
        const float size = i % 3 == 0 ? 1.0f : i % 3 == 1 ? 100.0f : 5000.0f;
        const Point3 middle = chance.Point(100000), b = middle + chance.Point(size), c = middle + chance.Point(size);
        const Point3 side = c - b, at = b + side * chance.Between(0.05f, 0.95f);
        // One corner at each side of the shared one, seen from the start.
        const Point3 start = at + chance.Point(size * 3), way = at - start;
        const Point3 aside = CrossDirection(way, side) * size;
        const Point3 a = at + aside + chance.Point(size * 0.3f), d = at - aside + chance.Point(size * 0.3f);
        if (LengthSquared(side) < size * size * 0.01f || LengthSquared(way) < size * size * 0.01f ||
            LengthSquared(aside) < size * size * 0.01f || std::fabs(Dot(Direction(way), Direction(side))) > 0.95f)
            continue;
        TriangleHit hit;
        const bool one = Meets({start, way}, a, b, c, false, hit), other = Meets({start, way}, d, c, b, false, hit);
        gaps += !one && !other;
        both += one && other;
    }
    CHECK_EQ(gaps, 0);
    CHECK(both < 100000);
}

TEST_CASE("rays: in the space of a thing the place along the ray stays the same")
{
    const Placement thing{FromAnglesXYZ(1, 2, 3), {30, 20, -10}, 2.5f};
    const Point3 a{0, 0, 0}, b{4, 0, 0}, c{0, 4, 0};
    const Ray ray{thing * Point3{1, 1, 6}, thing.turn * Point3{0, 0, -3}};
    TriangleHit within{}, outside{};
    CHECK(Meets(InSpaceOf(thing, ray), a, b, c, true, within));
    CHECK(Meets(ray, thing * a, thing * b, thing * c, true, outside));
    CHECK(Near(within.along, outside.along, 1e-4f) && Near(thing * within.point, outside.point, 1e-4f));
}

TEST_CASE("boxes: the lowest and the highest corner")
{
    const Corners c = CornersOf(Box{{1, 2, 3}, {4, 5, -6}});
    CHECK(c.low == (Point3{-3, -3, 9}) && c.high == (Point3{5, 7, -3}));
}
