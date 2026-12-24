// What each function gives, from the definitions in core/BEHAVIOUR.md.
#include "Check.h"

#include "septim/core/Colour.h"
#include "septim/core/Shapes.h"

#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

using namespace septim::core;

// Saves, model files and the graphics card take the bytes as they are.
template <class T, std::size_t Size> constexpr bool IsPlain()
{
    return sizeof(T) == Size && alignof(T) == 4 && std::is_trivially_copyable<T>::value &&
           std::is_standard_layout<T>::value;
}
static_assert(IsPlain<Point2, 8>() && IsPlain<Point3, 12>() && IsPlain<Matrix, 36>() && IsPlain<Turn, 16>(), "");
static_assert(IsPlain<Placement, 52>() && IsPlain<PartialPlacement, 32>() && IsPlain<Colour, 12>(), "");
static_assert(IsPlain<ColourAlpha, 16>() && IsPlain<Ball, 16>() && IsPlain<Plane, 16>() && IsPlain<View, 28>(), "");
static_assert(IsPlain<ViewPlanes, 100>() && IsPlain<Rectangle, 16>(), "");
static_assert(offsetof(Turn, w) == 0 && offsetof(Turn, x) == 4 && offsetof(Placement, turn) == 0, "");
static_assert(offsetof(Placement, move) == 36 && offsetof(Placement, size) == 48 && offsetof(Ball, radius) == 12, "");
static_assert(offsetof(View, top) == 8 && offsetof(View, nearest) == 16 && offsetof(View, flat) == 24, "");
static_assert(offsetof(PartialPlacement, turn) == 12 && offsetof(PartialPlacement, size) == 28, "");
// Arrays of these are made without writing anything.
static_assert(std::is_trivially_default_constructible<Point3>::value &&
                  std::is_trivially_default_constructible<Matrix>::value &&
                  std::is_trivially_default_constructible<Placement>::value &&
                  std::is_trivially_default_constructible<Ball>::value,
              "");

namespace
{
constexpr float NONE = std::numeric_limits<float>::quiet_NaN();
constexpr float ENDLESS = std::numeric_limits<float>::infinity();

bool Near(float a, float b, float most = 1e-6f) { return std::fabs(a - b) <= most; }
bool Near(const Point3& a, const Point3& b, float most = 1e-6f)
{
    return Near(a.x, b.x, most) && Near(a.y, b.y, most) && Near(a.z, b.z, most);
}
bool Near(const Matrix& a, const Matrix& b, float most = 1e-6f)
{
    return Near(a.Row(0), b.Row(0), most) && Near(a.Row(1), b.Row(1), most) && Near(a.Row(2), b.Row(2), most);
}
bool Near(const Turn& a, const Turn& b, float most = 1e-6f)
{
    return Near(a.w, b.w, most) && Near(Point3{a.x, a.y, a.z}, {b.x, b.y, b.z}, most);
}
constexpr Point3 X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
} // namespace

TEST_CASE("numbers: at the borders, and for what is no number")
{
    CHECK(Asin(-1) == -HALF_PI && Asin(-7) == -HALF_PI && Asin(NONE) == -HALF_PI && Asin(7) == HALF_PI);
    CHECK(Acos(-1) == PI && Acos(-7) == PI && Acos(NONE) == PI && Acos(1) == 0 && Acos(7) == 0);
    CHECK(Near(Asin(0.5f), PI / 6) && Near(Acos(0.5f), PI / 3));
    CHECK(Sign(-3) == -1 && Sign(3) == 1 && Sign(0) == 0 && Sign(NONE) == 0);
    CHECK(Min(1, 2) == 1 && Max(1, 2) == 2);
    // Not known to the compiler: one that works it out beforehand can take 0 and -0 for the same.
    volatile float zero = 0, minus = -1;
    const float plusZero = zero, minusZero = zero * minus;
    CHECK(std::signbit(minusZero));
    CHECK(std::signbit(Min(plusZero, minusZero)));
    CHECK(!std::signbit(Min(minusZero, plusZero)));
    CHECK(std::signbit(Max(plusZero, minusZero)));
    CHECK(!std::signbit(Max(minusZero, plusZero)));
    CHECK(Min(NONE, 2) == 2 && Max(NONE, 2) == 2 && std::isnan(Min(2, NONE)) && std::isnan(Max(2, NONE)));
    CHECK(Random01(0) == 0 && Random01(32767) == 1 && RandomBothSides(0) == -1 && RandomBothSides(32767) == 1);
    CHECK(RandomBothSides(16383) == -RandomBothSides(16384));
    CHECK(SmallToZero(1e-8f) == 0 && SmallToZero(1.1e-8f) == 1.1e-8f && std::signbit(SmallToZero(-0.0f)));
}

TEST_CASE("points: lengths and directions")
{
    CHECK(Cross(X, Y) == Z && Dot(Point3{1, 2, 3}, {4, 5, 6}) == 32);
    CHECK(Length(Point3{2, 3, 6}) == 7 && LengthXY({3, 4, 9}) == 5 && Length(Point2{3, 4}) == 5);
    Point3 p{0, 0, -4};
    CHECK(Normalize(p) == 4 && p == -Z);
    // Hardly any length, and none at all.
    for (const Point3& none : {Point3{1e-6f, 0, 0}, Point3{0, 0, 0}, Point3{NONE, 1, 1}})
    {
        p = none;
        CHECK(Normalize(p) == 0 && (p == Point3{0, 0, 0}));
    }
    p = {2e-6f, 0, 0};
    CHECK(Normalize(p) == 2e-6f && Near(p, X));
    Point2 flat{0, 5};
    CHECK(Normalize(flat) == 5 && (flat == Point2{0, 1}));

    CHECK(Direction({0, 0, 0}) == (Point3{0, 0, 0}));
    for (const float length : {1e-44f, 1e-30f, 1e-6f, 1.0f, 1.1f, 1e6f, 1e30f, 3e38f})
        CHECK(Near(Direction({0, length, 0}), Y));
    CHECK(Near(CrossDirection({3, 0, 0}, {5, 2, 0}), Z));
    CHECK(CrossDirection({3, 0, 0}, {5, 0, 0}) == (Point3{0, 0, 0}));
    for (const Point3& any : {X, Y, Z, Point3{1, -2, 3}, Point3{-1e6f, 1, 1}, Point3{1, 1, 1}})
    {
        const Point3 square = Perpendicular(any);
        CHECK(Near(Length(square), 1) && Near(Dot(square, Direction(any)), 0));
    }
}

TEST_CASE("matrices: a positive angle turns the way of the game")
{
    CHECK(Near(AboutZ(HALF_PI) * X, -Y) && Near(AboutX(HALF_PI) * Y, -Z) && Near(AboutY(HALF_PI) * Z, -X));
    const Matrix x = AboutX(0.3f), y = AboutY(-1.1f), z = AboutZ(2.5f);
    CHECK(Near(FromAnglesXYZ(0.3f, -1.1f, 2.5f), x * y * z));
    CHECK(Near(FromAnglesXZY(0.3f, -1.1f, 2.5f), x * z * y));
    CHECK(Near(FromAnglesZXY(0.3f, -1.1f, 2.5f), z * x * y));
    CHECK(Near(FromAnglesZYX(0.3f, -1.1f, 2.5f), z * y * x));
    CHECK(Near(FromAngleAxis(0.3f, X), x) && Near(FromAngleAxis(-1.1f, Y), y) && Near(FromAngleAxis(2.5f, Z), z));
    CHECK(Near((x * y) * Point3{1, 2, 3}, x * (y * Point3{1, 2, 3}), 2e-6f));
}

TEST_CASE("matrices: back to angles")
{
    int wrong = 0;
    for (int i = -12; i <= 12; ++i)
        for (int j = -12; j <= 12; ++j)
            for (int k = -12; k <= 12; ++k)
            {
                const float a = static_cast<float>(i) * 0.26f, b = static_cast<float>(j) * 0.1308f,
                            c = static_cast<float>(k) * 0.26f;
                const Matrix xyz = FromAnglesXYZ(a, b, c), zxy = FromAnglesZXY(b, a, c);
                const Angles d = ToAnglesXYZ(xyz), e = ToAnglesZXY(zxy);
                wrong +=
                    !Near(FromAnglesXYZ(d.x, d.y, d.z), xyz, 2e-6f) || !Near(FromAnglesZXY(e.x, e.y, e.z), zxy, 2e-6f);
                wrong += d.isOnlyOne && (!Near(d.y, b, 2e-5f) || !Near(d.x, a, 2e-4f));
            }
    CHECK_EQ(wrong, 0);
    // At the end of the middle angle the first one does all the turning.
    const Matrix up = {{{0, 0, -1}, {std::sin(0.5f), std::cos(0.5f), 0}, {std::cos(0.5f), -std::sin(0.5f), 0}}};
    const Angles a = ToAnglesXYZ(up);
    CHECK(!a.isOnlyOne && a.y == HALF_PI && a.z == 0 && Near(a.x, 0.5f) && Near(FromAnglesXYZ(a.x, a.y, a.z), up));
}

TEST_CASE("matrices: the inverse, and the rest")
{
    const Matrix a = {{{2, 0, 1}, {0, 3, 0}, {1, 0, 1}}};
    Matrix b;
    CHECK(Invert(a, b) && Near(a * b, Identity()));
    CHECK(TurnedBack(a, b) == Transpose(a) * b && TurnedBack(a, X) == Transpose(a) * X);
    b = a;
    CHECK(Invert(b, b) && Near(a * b, Identity())); // In place.
    const Matrix flat = {{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}}};
    CHECK(!Invert(flat, b) && b == flat * 0.0f);
    CHECK(!Invert(Identity() * 0.01f, b)); // Sound, but its determinant is too small. The game counts on it.
    CHECK((FromColumns(X, {4, 5, 6}, Z).Column(1) == Point3{4, 5, 6}) && flat.m[0][1] == 2);
    CHECK(flat + flat == flat * 2.0f && flat - flat == flat * 0.0f);

    Point3 points[2] = {{1, 2, 3}, {0, 0, 1}};
    PlacePoints(flat, {10, 20, 30}, points, points, 2);
    CHECK((points[0] == Point3{24, 52, 80}) && (points[1] == Point3{13, 26, 39}));
    points[0] = X;
    TurnBackDirections(flat, points, points, 1);
    CHECK((points[0] == Point3{1, 2, 3}));
}

TEST_CASE("matrices: principal axes")
{
    const Matrix list[] = {{{{3, 0, 0}, {0, 1, 0}, {0, 0, 2}}},
                           {{{2, 1, 0}, {1, 2, 0}, {0, 0, 5}}},
                           {{{-2, 7, 0.3f}, {7, 6, 8}, {0.3f, 8, 1}}},
                           {{{0, 0, 0}, {0, 0, 0}, {0, 0, 0}}},
                           Identity()};
    for (const Matrix& a : list)
    {
        const Axes r = PrincipalAxes(a);
        for (int i = 0; i < 3; ++i)
            CHECK(Near(a * r.axes[i], r.axes[i] * r.sizes[i], 5e-6f) && Near(Length(r.axes[i]), 1));
        CHECK(Near(Cross(r.axes[0], r.axes[1]), r.axes[2]));
    }
    PrincipalAxes(Identity() * NONE); // Comes to an end.
}

TEST_CASE("turns: as in the books, and so the other way than the matrices about an axis")
{
    const Turn q = TurnAboutX(0.8f);
    CHECK(Near(ToMatrix(q), AboutX(-0.8f)) && Near(ToMatrix(q) * Y, {0, std::cos(0.8f), std::sin(0.8f)}));
    const Turn other = Normalized({0.2f, -0.5f, 0.1f, 0.7f});
    CHECK(Near(ToMatrix(q * other), ToMatrix(q) * ToMatrix(other)));
    CHECK(Near(other * Inverse(other), {1, 0, 0, 0}));

    // w comes out positive when it is over one half, and otherwise the largest of the others.
    CHECK(Near(FromMatrix(ToMatrix(-q)), q));
    const Turn far = Normalized({-0.2f, 0.5f, 0.1f, 0.7f});
    for (const Turn& t : {far, Normalized({0.1f, 0.9f, -0.3f, 0}), Normalized({0.1f, -0.2f, 0.9f, 0.1f})})
        CHECK(Near(FromMatrix(ToMatrix(t)), t) && Near(FromMatrix(ToMatrix(-t)), t));

    const AngleAxis a = ToAngleAxis(FromMatrix(FromAngleAxis(0.8f, X)));
    CHECK(Near(a.angle, 0.8f) && Near(a.axis, -X)); // The opposite axis: callers count on it.
    const AngleAxis none = ToAngleAxis({1, 0.0009f, 0, 0});
    CHECK(none.angle == 0 && none.axis == (Point3{0, 0, 0}));
    CHECK(Near(Exp(Log(other)), other) && Near(Log(q), {0, 0.4f, 0, 0}));
    CHECK(Near(Exp({0, 0.0005f, 0, 0}), {1, 0.0005f, 0, 0}));
    CHECK(Normalized({0, 0, 0, 0}) == (Turn{0, 0, 0, 0}));
    CHECK(Near(Normalized({0, 1e-18f, 0, 0}), {0, 1, 0, 0}));
}

TEST_CASE("turns: between two at even speed")
{
    for (const float degrees : {0.0f, 0.1f, 1.5f, 1.7f, 30.0f, 90.0f, 170.0f})
    {
        const float angle = degrees * PI / 180;
        const Turn p = TurnAboutX(0.3f), q = TurnAboutX(0.3f + angle);
        for (int i = 0; i <= 10; ++i)
        {
            const float t = static_cast<float>(i) / 10;
            CHECK(Near(Between(t, p, q), TurnAboutX(0.3f + angle * t), 1e-6f));
        }
    }
    // The bent way begins and ends at its keys, and is straight when the helpers are the keys themselves.
    const Turn p = TurnAboutX(0), q = TurnAboutX(1), a = Normalized({0.9f, 0.1f, 0.2f, 0}),
               b = Normalized({0.8f, 0.3f, 0, 0.1f});
    CHECK(Near(BetweenBent(0, p, a, b, q), p) && Near(BetweenBent(1, p, a, b, q), q));
    CHECK(Near(BetweenBent(0.3f, p, p, q, q), TurnAboutX(0.3f)));
    // Keys at even distances need no helper beside them.
    CHECK(Near(Helper(TurnAboutX(0), TurnAboutX(0.5f), TurnAboutX(1)), TurnAboutX(0.5f)));
}

TEST_CASE("turns: between two that are opposite there is always a turn")
{
    const Turn turns[] = {
        {1, 0, 0, 0}, TurnAboutX(1.3f), Normalized({0.2f, -0.5f, 0.1f, 0.7f}), Normalized({0.1f, 0.2f, 0.3f, -0.4f})};
    int wrong = 0;
    for (const Turn& p : turns)
    {
        const Matrix same = ToMatrix(p);
        // Exactly opposite, and so nearly that only rounding is left.
        for (const float aside : {0.0f, 1e-7f, 3e-7f})
        {
            const Turn q = -(p + Turn{0, 0, aside, 0});
            for (int i = 0; i <= 1000; ++i)
            {
                const Turn r = Between(static_cast<float>(i) / 1000, p, q);
                wrong += !Near(Dot(r, r), 1, 1e-6f);
                wrong += aside == 0 && !Near(ToMatrix(r), same, 1e-4f);
            }
        }
        CHECK(Between(0.5f, p, -p) == p);
        wrong += !Near(Dot(BetweenBent(0.5f, p, p, -p, -p), p) * Dot(BetweenBent(0.5f, p, p, -p, -p), p), 1);
    }
    CHECK_EQ(wrong, 0);
    CHECK(Between(0.5f, {0, 0, 0, 0}, {0, 0, 0, 0}) == (Turn{0, 0, 0, 0}));
}

TEST_CASE("points: the direction square to two that are nearly parallel, short or long")
{
    for (const float size : {2e-3f, 1.0f, 1000.0f, 1e8f, 1e12f})
        for (const float aside : {1.0f, 0.01f, 0.001f})
        {
            const Point3 a = Point3{1, 0.7f, 0} * size, b = Point3{1, 0.7f + aside, 0} * size;
            CHECK(Near(CrossDirection(a, b), size * size * aside > 1e-6f ? Z : Point3{0, 0, 0}));
        }
    CHECK(CrossDirection({1e-3f, 0, 0}, {0, 0.9e-3f, 0}) == (Point3{0, 0, 0}));
    CHECK(Near(CrossDirection({1e-3f, 0, 0}, {0, 1.1e-3f, 0}), Z));
}

TEST_CASE("placements: whole ones")
{
    const Placement a = {AboutZ(0.7f), {10, 20, 30}, 2}, b = {AboutX(-0.4f), {1, 2, 3}, 0.5f};
    const Point3 p{3, 1, 4};
    CHECK(Near((a * b) * p, a * (b * p), 1e-5f) && Near(Inverse(a) * (a * p), p, 1e-5f));
    CHECK((a * Point3{0, 0, 1} == Point3{10, 20, 32}) && a == a && a != b);
    Placement none = a;
    none.size = 0;
    CHECK(std::isinf(Inverse(none).size));
}

TEST_CASE("placements: with missing parts")
{
    PartialPlacement a, b;
    CHECK(!a.HasMove() && !a.HasTurn() && !a.HasSize());
    CHECK(!JoinUnder(a, b).HasMove() && !AddUp(a, b).HasSize() && !InverseUnder(a).HasTurn());
    a.SetMove({10, 0, 0});
    a.SetTurn(TurnAboutX(HALF_PI));
    a.SetSize(2);
    b.SetMove({0, 1, 0});
    b.SetSize(3);
    // Without a turn in the outcome the move of b is not turned. Its size is that of the outcome, 6.
    PartialPlacement r = JoinUnder(a, b);
    CHECK((r.move == Point3{10, 6, 0}) && !r.HasTurn() && r.size == 6);
    b.SetTurn(TurnAboutX(HALF_PI));
    r = JoinUnder(a, b);
    CHECK(Near(r.move, {10, 0, 6}, 2e-6f) && Near(r.turn, TurnAboutX(PI)));
    CHECK((AddUp(a, b).move == Point3{10, 1, 0}));
    r = InverseUnder(b);
    CHECK(Near(r.move, {0, 0, 1 / 3.0f}) && r.size == 1 / 3.0f && Near(r.turn, TurnAboutX(-HALF_PI)));
    CHECK((InverseParts(b).move == Point3{0, -1, 0}));
    // What is no number is not taken over.
    a.SetSize(ENDLESS);
    a.SetMove({0, NONE, 0});
    a.SetTurn({1, 0, 0, -ENDLESS});
    CHECK(a.size == 2 && a.move.x == 10 && Near(a.turn, TurnAboutX(HALF_PI)));
}

TEST_CASE("colours")
{
    CHECK((Limited({2, 0.5f, -3}) == Colour{1, 0.5f, -3}));
    CHECK(Near(Brightness({1, 1, 1}), 0.99f) && Brightness({0, 1, 0}) == 0.36f);
    CHECK(Black().a == 1 && ColourAlpha().a == 0 &&
          White() * 0.5f + Black() * 0.5f == (ColourAlpha{0.5f, 0.5f, 0.5f, 1}));
}

TEST_CASE("shapes: planes and balls")
{
    const Plane ground = ThroughPoint(Z, {5, 5, 2});
    CHECK(ground.constant == 2 && Distance(ground, {0, 0, 5}) == 3);
    CHECK(SideOf(ground, Point3{0, 0, 2}) == Side::Neither && SideOf(ground, Point3{0, 0, 1}) == Side::Negative);
    CHECK(SideOf(ground, Ball{{0, 0, 3}, 1}) == Side::Positive && SideOf(ground, Ball{{0, 0, 1}, 1}) == Side::Negative);
    CHECK(SideOf(ground, Ball{{0, 0, 2.5f}, 1}) == Side::Neither);

    const Point3 points[] = {{0, 0, 0}, {4, 0, 0}, {1, 2, 0}};
    const Ball around = BallAround(points, 3);
    CHECK((around.middle == Point3{2, 1, 0}) && Near(around.radius, std::sqrt(5.0f)));
    CHECK(BallAround(nullptr, 0).radius == 0);

    const Ball a{{0, 0, 0}, 1}, b{{10, 0, 0}, 3};
    for (const Ball& both : {Join(a, b), Join(b, a)})
        CHECK(both.radius == 7 && Near(both.middle, {6, 0, 0}));
    const Ball inside = Join(b, {{11, 0, 0}, 1});
    CHECK(inside.middle == b.middle && inside.radius == 3);
    const Ball placed = Placement{Identity(), {1, 1, 1}, 2} * a;
    CHECK((placed.middle == Point3{1, 1, 1}) && placed.radius == 2);
}

TEST_CASE("shapes: two balls that move")
{
    const Ball a{{0, 0, 0}, 1}, b{{10, 0, 0}, 2};
    const Meeting m = Meet(2, a, {5, 0, 0}, b, {0, 0, 0});
    CHECK(m.meet && Near(m.time, 1.4f) && Near(m.point, {8, 0, 0}) && Near(m.normalA, X) && Near(m.normalB, -X));
    CHECK(Meet(1.3f, a, {5, 0, 0}, b, {0, 0, 0}).meet == false);
    CHECK(Meet(100, a, {-5, 0, 0}, b, {0, 0, 0}).meet == false);
    CHECK(Meet(100, a, {0, 0, 0}, b, {0, 0, 0}).meet == false);
    CHECK(Meet(100, a, {5, 5, 0}, b, {0, 0, 0}).meet == false);
    const Meeting now = Meet(1, a, {-5, 0, 0}, {{2, 0, 0}, 2}, {0, 0, 0});
    CHECK(now.meet && now.time == 0 && (now.point == Point3{1, 0, 0}));
    CHECK(Meet(1, a, {0, 0, 0}, {{3, 0, 0}, 2}, {0, 0, 0}).meet); // Just touching.
}

TEST_CASE("shapes: what a camera sees")
{
    // Along x, with y up and z to the right.
    const Point3 place{100, 200, 300};
    for (const bool flat : {false, true})
    {
        const View view{-1, 2, 1, -0.5f, 10, 1000, flat};
        const ViewPlanes seen = PlanesOf(view, Identity(), place);
        CHECK_EQ(seen.used, 0x3Fu);
        const auto isSeen = [&](const Point3& p)
        {
            for (const Plane& plane : seen.planes)
                if (Distance(plane, place + p) < 0)
                    return false;
            return true;
        };
        const float at = flat ? 1.0f : 100.0f; // How far the sides are at a distance of 100.
        for (const Plane& plane : seen.planes)
            CHECK(Near(Length(plane.normal), 1));
        CHECK(isSeen({100, 0, 0}) && !isSeen({9, 0, 0}) && !isSeen({1001, 0, 0}) && !isSeen({-100, 0, 0}));
        CHECK(isSeen({100, 0, 1.9f * at}) && !isSeen({100, 0, 2.1f * at}));
        CHECK(isSeen({100, 0, -0.9f * at}) && !isSeen({100, 0, -1.1f * at}));
        CHECK(isSeen({100, 0.9f * at, 0}) && !isSeen({100, 1.1f * at, 0}));
        CHECK(isSeen({100, -0.4f * at, 0}) && !isSeen({100, -0.6f * at, 0}));
        CHECK(Distance(seen.planes[0], place + X * 15) == 5); // The nearest comes first.
        CHECK(Distance(seen.planes[2], place + Point3{100, 0, -1.1f * at}) < 0);
        CHECK(Distance(seen.planes[4], place + Point3{100, 1.1f * at, 0}) < 0);
    }
}
