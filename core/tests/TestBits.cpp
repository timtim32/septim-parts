// The functions of which the outcome gets into a save or a script give the same bits on every machine of one kind.
// Which bits these have to be was found with core_compare; this test only sees to it that nobody changes them
// unknowingly.
#include "Check.h"

#include "septim/core/Shapes.h"

#include <cstdint>
#include <cstring>

using namespace septim::core;

namespace
{
struct Chance
{
    std::uint32_t state = 1;
    float operator()(float size)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (static_cast<float>(state >> 8) / 8388608.0f - 1) * size;
    }
    Point3 Point(float size)
    {
        const float x = (*this)(size), y = (*this)(size), z = (*this)(size);
        return {x, y, z};
    }
    Turn AnyTurn()
    {
        const float w = (*this)(1), x = (*this)(1), y = (*this)(1), z = (*this)(1);
        return Normalized({w, x, y, z});
    }
    Placement Place()
    {
        const Matrix turn = ToMatrix(AnyTurn());
        const Point3 move = Point(80000);
        return {turn, move, 1.5f + (*this)(1)};
    }
};

struct Sum
{
    std::uint32_t value = 2166136261u; // FNV-1a.
    template <class T> void Add(const T& t)
    {
        unsigned char bytes[sizeof(T)];
        std::memcpy(bytes, &t, sizeof(T));
        for (const unsigned char b : bytes)
            value = (value ^ b) * 16777619u;
    }
};
} // namespace

TEST_CASE("bits: the functions behind saves and scripts give what they always gave")
{
    Chance chance;
    Sum points, matrices, turns, placements, balls;
    for (int i = 0; i < 2000; ++i)
    {
        Point3 a = chance.Point(1000), b = chance.Point(10);
        points.Add(Dot(a, b));
        points.Add(Cross(a, b));
        points.Add(LengthXY(a));
        points.Add(a / b.x);
        points.Add(Normalize(a));
        points.Add(a);
        points.Add(RandomBothSides(i * 16) + Random01(i * 16));

        const Placement p = chance.Place(), q = chance.Place();
        matrices.Add(p.turn * q.turn);
        matrices.Add(TurnedBack(p.turn, q.turn));
        matrices.Add(p.turn * b);
        matrices.Add(TurnedBack(p.turn, b));
        Matrix back;
        matrices.Add(Invert(p.turn * q.size + q.turn, back) ? 1 : 0);
        matrices.Add(back);
        PlacePoints(p.turn, p.move, &b, &b, 1);
        matrices.Add(b);

        turns.Add(FromMatrix(p.turn));
        turns.Add(ToMatrix(chance.AnyTurn()));

        placements.Add(p * q);
        placements.Add(Inverse(p));
        placements.Add(p * b);

        Point3 cloud[5];
        for (Point3& c : cloud)
            c = chance.Point(300);
        const Ball first = BallAround(cloud, 5), second = {chance.Point(300), 150 + chance(149)};
        balls.Add(first);
        balls.Add(Join(first, second));
        balls.Add(p * second);
    }
#if defined(__x86_64__) || defined(_M_X64)
    CHECK_EQ(points.value, 2481261479u);
    CHECK_EQ(matrices.value, 3678780689u);
    CHECK_EQ(turns.value, 3834978715u);
    CHECK_EQ(placements.value, 2588710514u);
    CHECK_EQ(balls.value, 2701833121u);
#elif defined(__aarch64__) && defined(__clang__)
    // Here a product and a sum in one expression are rounded once.
    CHECK_EQ(points.value, 808054095u);
    CHECK_EQ(matrices.value, 870417317u);
    CHECK_EQ(turns.value, 1422860754u);
    CHECK_EQ(placements.value, 784775151u);
    CHECK_EQ(balls.value, 1663789353u);
#endif
}
