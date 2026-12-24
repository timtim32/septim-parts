// Between the numbers of the game and those of Jolt.
#ifndef SEPTIM_BODIES_CONVERT_H
#define SEPTIM_BODIES_CONVERT_H

#include "septim/bodies/Shape.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/PhysicsMaterial.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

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
    bool hasMesh = false;
    float rounding = 0; // The largest of its triangles, in metres.
    float unit = 1;
};
} // namespace bodies
} // namespace septim

#endif
