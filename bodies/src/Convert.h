// Between the numbers of the game and those of Jolt.
#ifndef SEPTIM_BODIES_CONVERT_H
#define SEPTIM_BODIES_CONVERT_H

#include "septim/bodies/Shape.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/PhysicsMaterial.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

#include <algorithm>
#include <cmath>

namespace septim
{
namespace bodies
{
inline bool Finite(const Vec& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

inline bool Finite(const Turn& t)
{
    const float length = t.x * t.x + t.y * t.y + t.z * t.z + t.w * t.w;
    return std::isfinite(length) && length > 1e-12f;
}

inline bool Finite(const Place& p) { return Finite(p.at) && Finite(p.turn); }

inline JPH::Vec3 To(const Vec& v, float unit = 1) { return JPH::Vec3(v.x, v.y, v.z) * unit; }
inline JPH::Quat To(const Turn& t) { return JPH::Quat(t.x, t.y, t.z, t.w).Normalized(); }

inline Vec From(JPH::Vec3 v, float unit = 1)
{
    v /= unit;
    return {v.GetX(), v.GetY(), v.GetZ()};
}
inline Turn From(JPH::Quat q) { return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()}; }

// A direction as one number that is never 0, right to a ten thousandth. The ball is folded onto a square: its upper
// half inside, the lower one outside.
inline std::uint32_t Pack(JPH::Vec3 way)
{
    way /= std::abs(way.GetX()) + std::abs(way.GetY()) + std::abs(way.GetZ());
    float x = way.GetX(), y = way.GetY();
    if (way.GetZ() < 0)
    {
        x = (1 - std::abs(way.GetY())) * (way.GetX() < 0 ? -1.0f : 1.0f);
        y = (1 - std::abs(way.GetX())) * (way.GetY() < 0 ? -1.0f : 1.0f);
    }
    const auto number = [](float share)
    { return static_cast<std::uint32_t>(std::lround((std::clamp(share, -1.0f, 1.0f) + 1) * 16383.0f)); };
    return 1u << 31 | number(x) << 15 | number(y);
}
inline JPH::Vec3 Unpack(std::uint32_t packed)
{
    const auto share = [](std::uint32_t number) { return static_cast<float>(number & 0x7fff) / 16383.0f - 1; };
    const float x = share(packed >> 15), y = share(packed), z = 1 - std::abs(x) - std::abs(y);
    if (z >= 0)
        return JPH::Vec3(x, y, z).Normalized();
    return JPH::Vec3((1 - std::abs(y)) * (x < 0 ? -1.0f : 1.0f), (1 - std::abs(x)) * (y < 0 ? -1.0f : 1.0f), z)
        .Normalized();
}

// The game's number of a material, and for triangles how far they are rounded, in metres. All else is rounded in its
// shape.
class Material final : public JPH::PhysicsMaterial
{
public:
    explicit Material(std::uint32_t its, float round = 0) : number(its), rounding(round) {}
    const std::uint32_t number;
    const float rounding;
};

struct Shape::Data
{
    JPH::RefConst<JPH::Shape> shape;     // The user data of each piece is its number.
    JPH::Vec3 core = JPH::Vec3::sZero(); // The middle of its largest piece, in metres: a place that is inside.
    float inner = 0;                     // The largest ball about that place that fits in that piece, in metres.
    bool hasMesh = false;
    float rounding = 0; // The largest of its triangles, in metres.
    float unit = 1;
};
} // namespace bodies
} // namespace septim

#endif
