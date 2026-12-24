// Compares this part with answers that were measured with the present program: core_compare FOLDER. The folder holds
// files with lines "function,sort,input,answer,answer on x86_64 if different". Some functions have to give the same
// bits, the others may be off a little; the limits stand in core/BEHAVIOUR.md and core/SIGHT.md. Ends with 1 when
// something is beyond them. When the folder has a borders.csv, "file,line,function,what does not count", those lines
// are passed over (`all`), or only their yes or no counts (`numbers`).
#include "septim/core/Camera.h"
#include "septim/core/Colour.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace septim::core;

namespace
{
using List = std::vector<float>;

float FromBits(std::uint32_t bits)
{
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}
std::uint32_t ToBits(float v)
{
    std::uint32_t bits;
    std::memcpy(&bits, &v, 4);
    return bits;
}

// One case: its numbers, one after another.
struct In
{
    List v;
    std::size_t at = 0;
    float F() { return at < v.size() ? v[at++] : 0; }
    Point2 P2() { return Take<Point2, 2>(); }
    Point3 P() { return Take<Point3, 3>(); }
    Matrix M() { return Take<Matrix, 9>(); }
    Turn Q() { return Take<Turn, 4>(); }
    Placement Place() { return Take<Placement, 13>(); }
    Ball B() { return Take<Ball, 4>(); }
    Plane Pl()
    {
        const Point3 n = P();
        return {n, F()};
    }
    Colour C() { return {F(), F(), F()}; }
    View V() { return {F(), F(), F(), F(), F(), F(), F() != 0}; }
    NearLimits Limits() { return {F(), F()}; }
    PartialPlacement Parts();

private:
    template <class T, std::size_t N> T Take()
    {
        static_assert(sizeof(T) == N * 4, "no gaps");
        T t;
        float numbers[N];
        for (float& n : numbers)
            n = F();
        std::memcpy(&t, numbers, sizeof(T));
        return t;
    }
};
bool IsMissing(float v) { return v == NOTHING; }
PartialPlacement In::Parts()
{
    // A missing part is one word in the file.
    PartialPlacement p;
    p.move.x = F();
    if (p.HasMove())
    {
        p.move.y = F();
        p.move.z = F();
    }
    const float w = F();
    if (!IsMissing(w))
        p.turn = {w, F(), F(), F()};
    p.size = F();
    return p;
}

List Out(float v) { return {v}; }
List Out(bool v) { return {v ? 1.0f : 0.0f}; }
List Out(Side v) { return {static_cast<float>(v)}; }
template <class T> List Out(const T& t)
{
    List l(sizeof(T) / 4);
    std::memcpy(l.data(), &t, l.size() * 4);
    return l;
}
void Append(List& to, const List& more)
{
    for (const float v : more) // Not `insert`: GCC warns there of something that does not happen.
        to.push_back(v);
}
List Out(const View& v) { return {v.left, v.right, v.top, v.bottom, v.nearest, v.farthest, v.flat ? 1.0f : 0.0f}; }
List Out(const PartialPlacement& p)
{
    List l;
    if (p.HasMove())
        Append(l, Out(p.move));
    else
        l.push_back(NOTHING);
    if (p.HasTurn())
        Append(l, Out(p.turn));
    else
        l.push_back(NOTHING);
    l.push_back(p.size);
    return l;
}
template <class... T> List Out(const List& first, const T&... rest)
{
    List l = first;
    for (const List& r : {rest...})
        Append(l, r);
    return l;
}

enum class How
{
    Bits,
    Near,      // One in a million of the largest number.
    Direction, // One in a million; the last three numbers, or all but the first, 0.000001.
    Radians,   // 0.000015, and pi is -pi.
    Axes,      // Any order and sign.
    Own,       // A check of its own.
};
struct Function
{
    How how;
    std::function<List(In&)> call;
};

const std::map<std::string, Function>& Functions()
{
    using L = List;
    constexpr How BITS = How::Bits, NEAR = How::Near;
    static const std::map<std::string, Function> ALL = {
        {"numbers pi", {BITS, [](In&) { return Out(PI); }}},
        {"numbers half_pi", {BITS, [](In&) { return Out(HALF_PI); }}},
        {"numbers two_pi", {BITS, [](In&) { return Out(TWO_PI); }}},
        {"numbers largest", {BITS, [](In&) { return Out(LARGEST); }}},
        {"numbers sqrt", {BITS, [](In& i) { return Out(std::sqrt(i.F())); }}},
        {"numbers asin", {BITS, [](In& i) { return Out(Asin(i.F())); }}},
        {"numbers acos", {BITS, [](In& i) { return Out(Acos(i.F())); }}},
        {"numbers sign", {BITS, [](In& i) { return Out(Sign(i.F())); }}},
        {"numbers sincos", {BITS, [](In& i) { return Out(SinCos(i.F())); }}},
        {"numbers sin", {BITS, [](In& i) { return Out(std::sin(i.F())); }}},
        {"numbers cos", {BITS, [](In& i) { return Out(std::cos(i.F())); }}},
        {"numbers atan2", {BITS, [](In& i) { const float y = i.F(); return Out(std::atan2(y, i.F())); }}},
        {"numbers min", {BITS, [](In& i) { const float a = i.F(); return Out(Min(a, i.F())); }}},
        {"numbers max", {BITS, [](In& i) { const float a = i.F(); return Out(Max(a, i.F())); }}},
        {"numbers random_0_1", {BITS, [](In& i) { return Out(Random01(static_cast<int>(i.F()))); }}},
        {"numbers random_-1_1", {BITS, [](In& i) { return Out(RandomBothSides(static_cast<int>(i.F()))); }}},

        {"points2 dot", {BITS, [](In& i) { const Point2 a = i.P2(); return Out(Dot(a, i.P2())); }}},
        {"points2 length", {BITS, [](In& i) { return Out(Length(i.P2())); }}},
        {"points2 length_squared", {BITS, [](In& i) { return Out(LengthSquared(i.P2())); }}},
        {"points2 normalise", {BITS, [](In& i) { Point2 p = i.P2(); const float l = Normalize(p); return L{p.x, p.y, l}; }}},
        {"points2 divide", {BITS, [](In& i) { const Point2 a = i.P2(); return Out(a / i.F()); }}},
        {"points2 add", {BITS, [](In& i) { const Point2 a = i.P2(); return Out(a + i.P2()); }}},
        {"points2 subtract", {BITS, [](In& i) { const Point2 a = i.P2(); return Out(a - i.P2()); }}},
        {"points2 equal", {BITS, [](In& i) { const Point2 a = i.P2(); return Out(a == i.P2()); }}},

        {"points3 add", {BITS, [](In& i) { const Point3 a = i.P(); return Out(a + i.P()); }}},
        {"points3 subtract", {BITS, [](In& i) { const Point3 a = i.P(); return Out(a - i.P()); }}},
        {"points3 scale", {BITS, [](In& i) { const Point3 a = i.P(); return Out(a * i.F()); }}},
        {"points3 divide", {BITS, [](In& i) { const Point3 a = i.P(); return Out(a / i.F()); }}},
        {"points3 divide_in_place", {BITS, [](In& i) { Point3 a = i.P(); a /= i.F(); return Out(a); }}},
        {"points3 dot", {BITS, [](In& i) { const Point3 a = i.P(); return Out(Dot(a, i.P())); }}},
        {"points3 cross", {BITS, [](In& i) { const Point3 a = i.P(); return Out(Cross(a, i.P())); }}},
        {"points3 cross_normalised", {NEAR, [](In& i) { const Point3 a = i.P(); return Out(CrossDirection(a, i.P())); }}},
        {"points3 length", {BITS, [](In& i) { return Out(Length(i.P())); }}},
        {"points3 length_xy", {BITS, [](In& i) { return Out(LengthXY(i.P())); }}},
        {"points3 length_squared", {BITS, [](In& i) { return Out(LengthSquared(i.P())); }}},
        {"points3 normalise", {BITS, [](In& i) { Point3 p = i.P(); const float l = Normalize(p); return L{p.x, p.y, p.z, l}; }}},
        {"points3 perpendicular", {How::Own, [](In& i) { return Out(Perpendicular(i.P())); }}},
        {"points3 normalise_quick", {How::Own, [](In& i) { return Out(Direction(i.P())); }}},
        {"points3 equal", {BITS, [](In& i) { const Point3 a = i.P(); return Out(a == i.P()); }}},

        {"matrices transpose", {BITS, [](In& i) { return Out(Transpose(i.M())); }}},
        {"matrices inverse", {BITS, [](In& i) { Matrix r; const bool is = Invert(i.M(), r); return Out(Out(is), Out(r)); }}},
        {"matrices to_angles_xyz", {How::Radians, [](In& i) { const Angles a = ToAnglesXYZ(i.M()); return L{a.isOnlyOne ? 1.0f : 0.0f, a.x, a.y, a.z}; }}},
        {"matrices to_angles_zxy", {How::Radians, [](In& i) { const Angles a = ToAnglesZXY(i.M()); return L{a.isOnlyOne ? 1.0f : 0.0f, a.z, a.x, a.y}; }}},
        {"matrices small_to_zero", {BITS, [](In& i) { return Out(SmallToZero(i.M())); }}},
        {"matrices multiply", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a * i.M()); }}},
        {"matrices multiply_turned_back", {BITS, [](In& i) { const Matrix a = i.M(); return Out(TurnedBack(a, i.M())); }}},
        {"matrices add", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a + i.M()); }}},
        {"matrices subtract", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a - i.M()); }}},
        {"matrices scale", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a * i.F()); }}},
        {"matrices turn_point", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a * i.P()); }}},
        {"matrices point_times_matrix", {BITS, [](In& i) { const Point3 p = i.P(); return Out(TurnedBack(i.M(), p)); }}},
        {"matrices place_points", {BITS, [](In& i) { const Matrix a = i.M(); const Point3 move = i.P(); Point3 p = i.P(); PlacePoints(a, move, &p, &p, 1); return Out(p); }}},
        {"matrices turn_back_directions", {NEAR, [](In& i) { const Matrix a = i.M(); Point3 p = i.P(); TurnBackDirections(a, &p, &p, 1); return Out(p); }}},
        {"matrices equal", {BITS, [](In& i) { const Matrix a = i.M(); return Out(a == i.M()); }}},
        {"matrices about_x", {BITS, [](In& i) { return Out(AboutX(i.F())); }}},
        {"matrices about_y", {BITS, [](In& i) { return Out(AboutY(i.F())); }}},
        {"matrices about_z", {BITS, [](In& i) { return Out(AboutZ(i.F())); }}},
        {"matrices from_angles_xyz", {BITS, [](In& i) { const Point3 a = i.P(); return Out(FromAnglesXYZ(a.x, a.y, a.z)); }}},
        {"matrices from_angles_xzy", {BITS, [](In& i) { const Point3 a = i.P(); return Out(FromAnglesXZY(a.x, a.y, a.z)); }}},
        {"matrices from_angles_zxy", {BITS, [](In& i) { const Point3 a = i.P(); return Out(FromAnglesZXY(a.x, a.y, a.z)); }}},
        {"matrices from_angles_zyx", {BITS, [](In& i) { const Point3 a = i.P(); return Out(FromAnglesZYX(a.x, a.y, a.z)); }}},
        {"matrices principal_axes", {How::Axes, [](In& i) { return Out(PrincipalAxes(i.M())); }}},

        {"turns to_matrix", {BITS, [](In& i) { return Out(ToMatrix(i.Q())); }}},
        {"turns from_matrix", {BITS, [](In& i) { return Out(FromMatrix(i.M())); }}},
        {"turns to_angle_axis", {NEAR, [](In& i) { return Out(ToAngleAxis(i.Q())); }}},
        {"turns inverse", {NEAR, [](In& i) { return Out(Inverse(i.Q())); }}},
        {"turns negate", {NEAR, [](In& i) { return Out(-i.Q()); }}},
        {"turns log", {NEAR, [](In& i) { return Out(Log(i.Q())); }}},
        {"turns exp", {NEAR, [](In& i) { return Out(Exp(i.Q())); }}},
        {"turns normalise", {NEAR, [](In& i) { return Out(Normalized(i.Q())); }}},
        {"turns normalise_quick", {How::Own, [](In& i) { return Out(Normalized(i.Q())); }}},
        {"turns small_to_zero", {NEAR, [](In& i) { return Out(SmallToZero(i.Q())); }}},
        {"turns multiply", {NEAR, [](In& i) { const Turn a = i.Q(); return Out(a * i.Q()); }}},
        {"turns add", {NEAR, [](In& i) { const Turn a = i.Q(); return Out(a + i.Q()); }}},
        {"turns subtract", {NEAR, [](In& i) { const Turn a = i.Q(); return Out(a - i.Q()); }}},
        {"turns scale", {NEAR, [](In& i) { const Turn a = i.Q(); return Out(a * i.F()); }}},
        {"turns dot", {NEAR, [](In& i) { const Turn a = i.Q(); return Out(Dot(a, i.Q())); }}},
        {"turns equal", {BITS, [](In& i) { const Turn a = i.Q(); return Out(a == i.Q()); }}},
        {"turns between", {How::Own, [](In& i) { const float t = i.F(); const Turn p = i.Q(); return Out(Between(t, p, i.Q())); }}},
        {"turns between_bent", {How::Own, [](In& i) { const float t = i.F(); const Turn p = i.Q(), a = i.Q(), b = i.Q(); return Out(BetweenBent(t, p, a, b, i.Q())); }}},
        {"turns helper", {NEAR, [](In& i) { const Turn a = i.Q(), b = i.Q(); return Out(Helper(a, b, i.Q())); }}},
        {"turns matrix_from_angle_axis", {NEAR, [](In& i) { const float a = i.F(); return Out(FromAngleAxis(a, i.P())); }}},
        {"turns about_x", {NEAR, [](In& i) { return Out(TurnAboutX(i.F())); }}},

        {"placements multiply", {BITS, [](In& i) { const Placement a = i.Place(); return Out(a * i.Place()); }}},
        {"placements place_point", {BITS, [](In& i) { const Placement a = i.Place(); return Out(a * i.P()); }}},
        {"placements inverse", {BITS, [](In& i) { return Out(Inverse(i.Place())); }}},
        {"placements different", {BITS, [](In& i) { const Placement a = i.Place(); return Out(a != i.Place()); }}},
        {"placements_parts join_under", {NEAR, [](In& i) { const PartialPlacement a = i.Parts(); return Out(JoinUnder(a, i.Parts())); }}},
        {"placements_parts add_up", {NEAR, [](In& i) { const PartialPlacement a = i.Parts(); return Out(AddUp(a, i.Parts())); }}},
        {"placements_parts inverse_under", {NEAR, [](In& i) { return Out(InverseUnder(i.Parts())); }}},
        {"placements_parts inverse_parts", {NEAR, [](In& i) { return Out(InverseParts(i.Parts())); }}},

        {"colours limit", {NEAR, [](In& i) { return Out(Limited(i.C())); }}},
        {"colours brightness", {NEAR, [](In& i) { return Out(Brightness(i.C())); }}},
        {"colours add", {NEAR, [](In& i) { const Colour a = i.C(); return Out(a + i.C()); }}},
        {"colours multiply", {NEAR, [](In& i) { const Colour a = i.C(); return Out(a * i.C()); }}},
        {"colours scale", {NEAR, [](In& i) { const Colour a = i.C(); return Out(a * i.F()); }}},
        {"colours divide", {NEAR, [](In& i) { const Colour a = i.C(); return Out(a / i.F()); }}},
        {"colours equal", {BITS, [](In& i) { const Colour a = i.C(); return Out(a == i.C()); }}},
        {"colours empty", {BITS, [](In&) { return Out(Colour()); }}},
        {"colours empty_with_alpha", {BITS, [](In&) { return Out(ColourAlpha()); }}},
        {"colours black_with_alpha", {BITS, [](In&) { return Out(Black()); }}},
        {"colours white_with_alpha", {BITS, [](In&) { return Out(White()); }}},

        {"balls ball_around", {BITS, [](In& i) { std::vector<Point3> p(static_cast<std::size_t>(i.F())); for (Point3& one : p) one = i.P(); return Out(BallAround(p.data(), p.size())); }}},
        {"balls join", {BITS, [](In& i) { const Ball a = i.B(); return Out(Join(a, i.B())); }}},
        {"balls place", {BITS, [](In& i) { const Ball b = i.B(); return Out(i.Place() * b); }}},
        {"balls side_of_plane", {NEAR, [](In& i) { const Ball b = i.B(); return Out(SideOf(i.Pl(), b)); }}},
        {"balls meet_test", {NEAR, [](In& i) { const float t = i.F(); const Ball a = i.B(); const Point3 va = i.P(); const Ball b = i.B(); return Out(Meet(t, a, va, b, i.P()).meet); }}},
        {"balls meet", {NEAR, [](In& i) { const float t = i.F(); const Ball a = i.B(); const Point3 va = i.P(); const Ball b = i.B(); const Meeting m = Meet(t, a, va, b, i.P()); return m.meet ? Out(L{1, m.time}, Out(m.point), Out(m.normalA), Out(m.normalB)) : L{0}; }}},
        {"planes through_point", {NEAR, [](In& i) { const Point3 n = i.P(); return Out(ThroughPoint(n, i.P())); }}},
        {"planes distance", {NEAR, [](In& i) { const Plane p = i.Pl(); return Out(Distance(p, i.P())); }}},
        {"planes side", {NEAR, [](In& i) { const Plane p = i.Pl(); return Out(SideOf(p, i.P())); }}},
        {"view planes", {NEAR, [](In& i) { const View v = i.V(); const Matrix m = i.M(); const ViewPlanes p = PlanesOf(v, m, i.P()); L l = Out(p); l.pop_back(); return l; }}},

        {"sight in_sight", {NEAR, [](In& i) { ViewPlanes v; for (Plane& p : v.planes) p = i.Pl(); auto used = static_cast<std::uint32_t>(i.F()); const bool is = InSight(v, i.B(), used); return is ? L{1, static_cast<float>(used)} : L{0}; }}},
        {"sight views_overlap", {NEAR, [](In& i) { const View v = i.V(); const Placement a = i.Place(); const View w = i.V(); return Out(Overlap(v, a, w, i.Place())); }}},
        {"camera limit_near", {NEAR, [](In& i) { const View v = i.V(); return Out(LimitNear(v, i.Limits())); }}},
        {"camera fit_to_ball", {NEAR, [](In& i) { View v = i.V(); const Placement p = i.Place(); const NearLimits l = i.Limits(); return FitToBall(v, p, i.B(), l) ? Out(L{1}, Out(v)) : L{0}; }}},
        {"camera look_at", {How::Direction, [](In& i) { const Point3 a = i.P(), b = i.P(); Matrix m; return LookAt(a, b, i.P(), m) ? Out(L{1}, Out(m)) : L{0}; }}},
        {"camera to_screen", {NEAR, [](In& i) { const View v = i.V(); return Out(ToScreenOf(v, i.Place())); }}},
        {"camera ray_through", {How::Direction, [](In& i) { const View v = i.V(); const Placement p = i.Place(); return Out(RayThrough(v, p, i.P2())); }}},
        {"camera ball_on_screen", {How::Own, [](In& i) { const View v = i.V(); const Placement p = i.Place(); return Out(OnScreen(v, p, i.B())); }}},
        {"rays ray_meets_ball", {NEAR, [](In& i) { const Ray r{i.P(), i.P()}; return Out(Meets(r, i.B())); }}},
        {"rays ray_meets_triangle", {How::Own, [](In& i) { const Ray r{i.P(), i.P()}; const Point3 a = i.P(), b = i.P(), c = i.P(); TriangleHit h; return Meets(r, a, b, c, i.F() != 0, h) ? Out(L{1}, Out(h)) : L{0}; }}},
        {"boxes box_corners", {BITS, [](In& i) { return Out(CornersOf(Box{i.P(), i.P()})); }}},
    };
    return ALL;
}

List Read(const std::string& text)
{
    List l;
    std::istringstream in(text);
    for (std::string w; in >> w;)
        l.push_back(w[0] == '#'   ? static_cast<float>(std::strtol(w.c_str() + 1, nullptr, 10))
                    : w == "nan"  ? std::nanf("")
                    : w == "none" ? NOTHING
                                  : FromBits(static_cast<std::uint32_t>(std::strtoul(w.c_str(), nullptr, 16))));
    return l;
}

float Largest(const List& l)
{
    float most = 0;
    for (const float v : l)
        if (std::fabs(v) < LARGEST)
            most = std::max(most, std::fabs(v));
    return most;
}
bool SameKind(float a, float b)
{
    return std::isnan(a) == std::isnan(b) && (std::isinf(a) || std::isinf(b) ? a == b : true);
}

// How far the turn a is from b, in degrees, and how far its length from 1.
double Degrees(const float* a, const float* b)
{
    double dot = 0, la = 0, lb = 0;
    for (int i = 0; i < 4; ++i)
    {
        dot += double{a[i]} * b[i];
        la += double{a[i]} * a[i];
        lb += double{b[i]} * b[i];
    }
    double apart = 0;
    for (int i = 0; i < 4; ++i)
        apart += std::pow(a[i] / std::sqrt(la) - (dot < 0 ? -1 : 1) * b[i] / std::sqrt(lb), 2);
    return 4 * std::asin(std::min(1.0, std::sqrt(apart) / 2)) * 57.29577951308232;
}
double LengthOf(const List& l)
{
    double sum = 0;
    for (const float v : l)
        sum += double{v} * v;
    return std::sqrt(sum);
}
bool IsTurn(const List& m, std::size_t at = 0)
{
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 3; ++j)
        {
            double sum = i == j ? -1 : 0;
            for (std::size_t k = 0; k < 3; ++k)
                sum += double{m[at + 3 * i + k]} * m[at + 3 * j + k];
            if (!(std::fabs(sum) < 1e-5))
                return false;
        }
    return true;
}

// Whether a rectangle on the screen holds what can be seen of the ball: many points of it are looked at, in doubles.
bool HoldsBall(const List& in, const List& got)
{
    const auto dot = [&](std::size_t column, const double* p)
    { return in[7 + column] * p[0] + in[10 + column] * p[1] + in[13 + column] * p[2]; };
    for (int i = 0; i <= 200; ++i)
        for (int j = 0; j < 200; ++j)
        {
            const double up = i / 100.0 - 1, round = j * 3.14159265358979 / 100, wide = std::sqrt(1 - up * up);
            const double p[3] = {double{in[20]} - in[16] + in[23] * wide * std::cos(round),
                                 double{in[21]} - in[17] + in[23] * wide * std::sin(round),
                                 double{in[22]} - in[18] + in[23] * up};
            const double ahead = dot(0, p), away = in[6] != 0 ? 1 : ahead;
            if (ahead < in[4] || ahead > in[5])
                continue;
            const double x = (dot(2, p) / away - in[0]) / (double{in[1]} - in[0]) * 2 - 1,
                         y = (dot(1, p) / away - in[3]) / (double{in[2]} - in[3]) * 2 - 1;
            if (std::fabs(x) <= 1 && std::fabs(y) <= 1 &&
                (x < got[0] - 1e-5 || y < got[1] - 1e-5 || x > got[3] + 1e-5 || y > got[4] + 1e-5))
                return false;
        }
    return true;
}

// The difference, of which 1 is the limit; below 0 when the case does not count.
double Off(const std::string& name, How how, const List& in, const List& want, const List& got)
{
    if (want.size() != got.size())
        return 1e9;
    double most = 0;
    if (how == How::Bits)
    {
        for (std::size_t i = 0; i < want.size(); ++i)
            most += std::isnan(want[i]) ? !std::isnan(got[i]) : ToBits(want[i]) != ToBits(got[i]);
        return most * 2;
    }
    if (how == How::Radians)
    {
        if (!IsTurn(in))
            return -1;
        for (std::size_t i = 0; i < want.size(); ++i)
        {
            const double d = std::fabs(double{want[i]} - got[i]);
            most = std::max(most, std::min(d, std::fabs(d - 2 * 3.14159265358979)) / 0.000015);
        }
        return most;
    }
    if (how == How::Axes)
    {
        // Each axis has to be one of the matrix, for its size; and the sizes the same in some order.
        const double limit = 0.00001 * std::max(Largest(in), 1e-30f);
        List a(want.begin(), want.begin() + 3), b(got.begin(), got.begin() + 3);
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        for (std::size_t i = 0; i < 3; ++i)
            most = std::max(most, std::fabs(double{a[i]} - b[i]) / limit);
        for (std::size_t s = 0; s < 3; ++s)
            for (std::size_t r = 0; r < 3; ++r)
            {
                double sum = -double{got[s]} * got[3 + 3 * s + r];
                for (std::size_t c = 0; c < 3; ++c)
                    sum += double{in[3 * r + c]} * got[3 + 3 * s + c];
                most = std::max(most, std::fabs(sum) / limit);
            }
        return IsTurn(got, 3) ? most : 1e9;
    }
    if (name == "turns between" || name == "turns between_bent")
    {
        // Two that are exactly opposite have no turn between them now, and here they do.
        if (std::isnan(want[0]))
            return std::isnan(got[0]) || (std::isfinite(LengthOf(in)) && std::fabs(LengthOf(got) - 1) < 1e-6) ? 0 : 2;
        for (std::size_t q = 1; q < in.size(); q += 4)
            if (std::fabs(LengthOf(List(in.begin() + static_cast<std::ptrdiff_t>(q),
                                        in.begin() + static_cast<std::ptrdiff_t>(q) + 4)) -
                          1) > 1e-5)
                return -1;
        const auto dot = [&](std::size_t a, std::size_t b)
        {
            return double{in[a]} * in[b] + double{in[a + 1]} * in[b + 1] + double{in[a + 2]} * in[b + 2] +
                   double{in[a + 3]} * in[b + 3];
        };
        const bool bent = in.size() > 9;
        if (!(in[0] >= 0 && in[0] <= 1) || dot(1, bent ? 13 : 5) < 0 || (bent && dot(5, 9) < 0))
            return -1;
        // Even speed against nearly even speed, three times over for the bent way.
        return std::max(Degrees(want.data(), got.data()) / (bent ? 8 : 2.45), std::fabs(LengthOf(got) - 1) / 0.0005);
    }
    // Zeros give no numbers now, and here they stay zeros.
    if (name == "turns normalise" && LengthOf(in) == 0)
        return got == List{0, 0, 0, 0} ? 0 : 2;
    if (name == "turns normalise_quick" || name == "points3 normalise_quick")
    {
        const bool turn = in.size() == 4;
        const double length = LengthOf(in);
        if (turn ? length < 0.6 : length == 0)
            return turn ? -1 : LengthOf(got) == 0 ? 0 : 2;
        for (std::size_t i = 0; i < got.size(); ++i)
            most = std::max(most, std::fabs(in[i] / length - got[i]) / 0.000001);
        return most;
    }
    if (name == "camera ball_on_screen")
    {
        // The present one gives the whole screen for many balls of which a part can be seen. A smaller rectangle that
        // holds the ball is better.
        const double inside = std::max(std::max(double{got[0]} - want[0], double{got[1]} - want[1]),
                                       std::max(double{want[3]} - got[3], double{want[4]} - got[4]));
        return !HoldsBall(in, got) ? 1e9 : inside <= 0.0001 ? std::max(inside, 0.0) / 0.0001 : -1;
    }
    if (name == "rays ray_meets_triangle")
    {
        if (want[0] != got[0])
            return 1e9;
        for (std::size_t i = 1; i < want.size(); ++i)
        {
            const double limit = i < 4 ? 0.00001 * Largest(in) : i > 4 ? 0.001 : 0.00001 * std::max(1.0f, want[4]);
            most = std::max(most, std::fabs(double{want[i]} - got[i]) / limit);
        }
        return most;
    }
    if (name == "points3 perpendicular")
    {
        const double length = LengthOf(in);
        if (length == 0 || !std::isfinite(length))
            return LengthOf(got) == 0 ? 0 : 2;
        const double dot = (double{in[0]} * got[0] + double{in[1]} * got[1] + double{in[2]} * got[2]) / length;
        return std::max(std::fabs(dot), std::fabs(LengthOf(got) - 1)) / 0.000001;
    }
    if (name == "points3 cross_normalised")
    {
        // The present program goes beyond the largest number here, and this part does not.
        if (LengthOf(in) > 1e15)
            return -1;
        const List a(in.begin(), in.begin() + 3), b(in.begin() + 3, in.end());
        double cross = 0;
        for (std::size_t i = 0; i < 3; ++i)
            cross += std::pow(double{a[(i + 1) % 3]} * b[(i + 2) % 3] - double{a[(i + 2) % 3]} * b[(i + 1) % 3], 2);
        if (std::sqrt(cross) <= 0.001 * LengthOf(a) * LengthOf(b) && LengthOf(a) * LengthOf(b) > 0)
            return -1;
    }
    if (name == "turns matrix_from_angle_axis" && std::fabs(LengthOf(List(in.begin() + 1, in.end())) - 1) > 1e-5)
        return -1;
    // Two balls of radius 0 that meet have no point there now, and here they do.
    const bool anyPoint = name == "balls meet" && want.size() > 2 && std::isnan(want[2]);
    const double limit = 0.000001 * std::max({Largest(in), Largest(want), 1.0f});
    if (how == How::Direction)
        for (std::size_t i = name == "camera look_at" ? 1 : 3; i < want.size(); ++i)
            most = std::max(most, std::fabs(double{want[i]} - got[i]) / 0.000001);
    for (std::size_t i = 0; i < want.size(); ++i)
        most = std::max(most, anyPoint && i > 1 && i < 5                 ? 0
                              : !SameKind(want[i], got[i])               ? 1e9
                              : std::isnan(want[i]) || want[i] == got[i] ? 0
                                                                         : std::fabs(double{want[i]} - got[i]) / limit);
    return most;
}
} // namespace

int main(int count, char** arguments)
{
    if (count < 2)
    {
        std::puts("core_compare FOLDER [FUNCTION]");
        return 2;
    }
#if defined(__x86_64__) || defined(_M_X64)
    constexpr bool OTHER = true;
#else
    constexpr bool OTHER = false;
#endif
    const std::string only = count > 2 ? arguments[2] : "";
    std::map<std::string, std::string> borders;
    {
        std::ifstream in(std::string(arguments[1]) + "/borders.csv");
        for (std::string file, line, name, what; std::getline(in, file, ',') && std::getline(in, line, ',') &&
                                                 std::getline(in, name, ',') && std::getline(in, what);)
            borders[file + " " + line] = what.substr(0, what.find('\r'));
    }
    int cases = 0, wrong = 0, unknown = 0;
    std::printf("%-32s %6s %6s %6s  %s\n", "", "cases", "left", "wrong", "largest, of the limit");
    for (const char* file : {"numbers", "points2", "points3", "matrices", "turns", "placements", "placements_parts",
                             "colours", "balls", "planes", "view", "sight", "camera", "rays", "boxes"})
    {
        std::ifstream in(std::string(arguments[1]) + "/" + file + ".csv");
        struct Sum
        {
            int cases = 0, left = 0, wrong = 0;
            double most = 0;
            std::string where;
        };
        std::map<std::string, Sum> sums;
        std::string line;
        std::getline(in, line);
        for (int number = 2; std::getline(in, line); ++number)
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            std::vector<std::string> field(1);
            for (const char c : line)
                if (c == ',')
                    field.emplace_back();
                else
                    field.back() += c;
            const std::string name = std::string(file) + " " + field[0];
            if (field.size() < 5 || (!only.empty() && name != only))
                continue;
            const auto found = Functions().find(name);
            if (found == Functions().end())
            {
                ++unknown;
                continue;
            }
            const List numbers = Read(field[2]);
            List want = Read(OTHER && !field[4].empty() ? field[4] : field[3]);
            In input{numbers};
            List got = found->second.call(input);
            const auto border = borders.find(std::string(file) + " " + std::to_string(number));
            const bool onBorder = border != borders.end();
            if (onBorder && border->second == "numbers")
            {
                want.resize(1);
                got.resize(1);
            }
            const double off =
                onBorder && border->second == "all" ? -1 : Off(name, found->second.how, numbers, want, got);
            if (onBorder && !only.empty() && off < 0 && want[0] != got[0])
                std::printf("line %d lies on a border and has the other answer\n", number);
            Sum& sum = sums[name];
            ++sum.cases;
            ++cases;
            sum.left += off < 0;
            sum.wrong += !(off <= 1);
            wrong += !(off <= 1);
            if (!(off <= sum.most))
            {
                sum.most = off;
                sum.where = field[2].substr(0, 60);
            }
            if (!only.empty() && !(off <= 1))
            {
                std::printf("%s\n  in  ", field[1].c_str());
                for (const List& l : {numbers, want, got})
                {
                    for (const float v : l)
                        std::printf(" %.9g", static_cast<double>(v));
                    std::printf("\n      ");
                }
                std::puts("");
            }
        }
        for (const auto& [name, sum] : sums)
            std::printf("%-32s %6d %6d %6d  %.3g %s\n", name.c_str(), sum.cases, sum.left, sum.wrong, sum.most,
                        sum.wrong ? sum.where.c_str() : "");
    }
    std::printf("%d cases compared, %d wrong; %d of functions that are not here\n", cases, wrong, unknown);
    return wrong || !cases ? 1 : 0;
}
