// The questions that walking asks the world, in game units.
#ifndef SEPTIM_WALKING_QUERIES_H
#define SEPTIM_WALKING_QUERIES_H

#include "septim/walking/Person.h"

#include <cmath>

namespace septim
{
namespace walking
{
inline Vec operator+(const Vec& a, const Vec& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(const Vec& a, const Vec& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(const Vec& a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(const Vec& a) { return std::sqrt(Dot(a, a)); }
inline Vec Flat(const Vec& a) { return {a.x, a.y, 0}; }

struct Hit
{
    bool found = false;
    float part = 1; // Of the way.
    Vec point;      // Where they touch.
    Vec normal;     // From the thing to him.
    JPH::BodyID body;
    JPH::SubShapeID id;
};

class Queries
{
public:
    explicit Queries(const World& w) : world(w) {}

    // The first thing that an upright shape meets on its way. `middle` is the middle of its height.
    Hit Cast(const JPH::Shape& shape, const Vec& middle, const Vec& way) const;
    // The same, but only things whose surface is less steep than `minimumUp` says count, also those it touches at the
    // start.
    Hit CastDown(const JPH::Shape& shape, const Vec& middle, float way, float minimumUp) const;
    // The surface that a ray meets.
    Hit Ray(const Vec& from, const Vec& way) const;
    // How to move sideways out of everything that the shape is in. False when that is not possible.
    bool PushOut(const JPH::Shape& shape, const Vec& middle, float most, Vec& out) const;

private:
    JPH::RVec3 ToJolt(const Vec& v) const { return {v.x * world.unit, v.y * world.unit, v.z * world.unit}; }
    Vec ToGame(JPH::Vec3Arg v) const { return {v.GetX() / world.unit, v.GetY() / world.unit, v.GetZ() / world.unit}; }
    const World& world;
};
} // namespace walking
} // namespace septim

#endif
