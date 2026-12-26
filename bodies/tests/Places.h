// Made-up places and things for the tests.
#ifndef SEPTIM_BODIES_TESTS_PLACES_H
#define SEPTIM_BODIES_TESTS_PLACES_H

#include "Check.h"
#include "septim/bodies/World.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

namespace places
{
using namespace septim::bodies;

constexpr float BAD = std::numeric_limits<float>::quiet_NaN();

inline float Length(Vec v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }
inline Vec Less(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline float Far(const Place& a, const Place& b) { return Length(Less(a.at, b.at)); }
inline Turn About(Vec axis, float degrees)
{
    const float half = degrees * 3.14159265f / 360, s = std::sin(half) / Length(axis);
    return {axis.x * s, axis.y * s, axis.z * s, std::cos(half)};
}

inline Piece Box(Vec half)
{
    Piece piece;
    piece.half = half;
    return piece;
}

// A thin floor of triangles at 0, or a slope that rises with y. Each second triangle faces down.
inline Piece Floor(float half, int cells, float degrees = 0)
{
    Piece mesh;
    mesh.kind = Piece::Kind::Mesh;
    const float up = std::sin(degrees * 3.14159265f / 180), along = std::cos(degrees * 3.14159265f / 180);
    const std::uint32_t side = static_cast<std::uint32_t>(cells) + 1;
    for (std::uint32_t y = 0; y < side; ++y)
        for (std::uint32_t x = 0; x < side; ++x)
        {
            const float at = 2 * half * static_cast<float>(y) / static_cast<float>(cells) - half;
            mesh.points.push_back(
                {2 * half * static_cast<float>(x) / static_cast<float>(cells) - half, at * along, at * up});
        }
    for (std::uint32_t y = 0; y + 1 < side; ++y)
        for (std::uint32_t x = 0; x + 1 < side; ++x)
        {
            const std::uint32_t a = y * side + x, b = a + 1, c = a + side, d = c + 1;
            for (const std::uint32_t corner : {a, b, d, a, c, d}) // The second one the other way round.
                mesh.corners.push_back(corner);
        }
    return mesh;
}

// How low it comes. Of what is round, the middle of its lowest end.
inline float Lowest(const Piece& piece, const Place& place)
{
    std::vector<Vec> points;
    if (piece.kind == Piece::Kind::Hull || piece.kind == Piece::Kind::Mesh)
        points = piece.points;
    if (piece.kind == Piece::Kind::Box)
        for (int i = 0; i < 8; ++i)
            points.push_back({i & 1 ? piece.half.x : -piece.half.x, i & 2 ? piece.half.y : -piece.half.y,
                              i & 4 ? piece.half.z : -piece.half.z});
    if (piece.kind == Piece::Kind::Capsule || piece.kind == Piece::Kind::Cylinder)
        points = {piece.ends[0], piece.ends[1]};
    if (piece.kind == Piece::Kind::Sphere)
        points = {{0, 0, 0}};
    const Turn& t = place.turn;
    float lowest = 1e9f;
    for (const Vec& p : points)
        lowest = std::min(lowest, 2 * (t.x * t.z - t.w * t.y) * p.x + 2 * (t.y * t.z + t.w * t.x) * p.y +
                                      (1 - 2 * (t.x * t.x + t.y * t.y)) * p.z);
    return place.at.z + lowest;
}

inline BodyId AddStill(World& world, const Piece& piece, Vec at = {})
{
    Body body;
    std::string wrong;
    body.shape = Shape::Make({piece}, Shape::For::Still, &wrong);
    CHECK_EQ(wrong, "");
    body.place.at = at;
    return world.Add(body);
}

inline Body Thing(const std::vector<Piece>& pieces, Vec at, float weight = 1)
{
    Body body;
    std::string wrong;
    body.shape = Shape::Make(pieces, Shape::For::Loose, &wrong);
    CHECK_EQ(wrong, "");
    body.place.at = at;
    body.weight = weight;
    body.awake = true;
    return body;
}

inline void Steps(World& world, int count, const std::function<void()>& each = nullptr)
{
    for (int i = 0; i < count; ++i)
    {
        CHECK(world.Step());
        if (each)
            each();
    }
}

inline bool Told(const World& world, BodyId body)
{
    return std::any_of(world.Moved().begin(), world.Moved().end(),
                       [&](const State& state) { return state.body == body; });
}
} // namespace places

#endif
