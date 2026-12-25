// The questions that walking asks the world, in game units.
#ifndef SEPTIM_WALKING_QUERIES_H
#define SEPTIM_WALKING_QUERIES_H

#include "septim/walking/Person.h"

#include <cmath>
#include <vector>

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
    float deep = 0;      // How far it was in there from the start.
    bool behind = false; // Of a ray: it met the surface from behind.
    JPH::BodyID within;  // Something that his middle is in. It does not count as a hit.
};

// A surface that a line goes through.
struct Crossing
{
    float part = 0; // Of the way.
    JPH::BodyID body;
    bool leaves = false; // From behind: there the line comes out of the thing.
};

// Who counts besides things.
enum class Who
{
    Nobody,
    Standing, // Who gives no way.
    Everybody,
    GivesWay, // Only those, and no things.
    Firm,     // Only who gives no way.
};

class Queries
{
public:
    // Something is `most` deep in him when his middle is inside it. What is long has a middle up to `ahead` and as far
    // behind.
    Queries(const World& w, const float& heading, float most, const float& ahead)
        : world(w), turned(heading), length(ahead), deepest(most)
    {
    }

    // The first thing that an upright shape meets on its way. `middle` is the middle of its height.
    Hit Cast(const JPH::Shape& shape, const Vec& middle, const Vec& way, Who who = Who::Nobody) const;
    // The same, but only things whose surface is less steep than `minimumUp` says count, also those it touches at the
    // start.
    Hit CastDown(const JPH::Shape& shape, const Vec& middle, float way, float minimumUp) const;
    // The surface that a ray meets.
    Hit Ray(const Vec& from, const Vec& way) const;
    // All the surfaces of things on a way, the nearest first. Solid shapes have one where the line goes in, and one
    // where it comes out.
    void Through(const Vec& from, const Vec& way, std::vector<Crossing>& all) const;
    // How to move sideways out of everything that the shape is in. False when that is not possible.
    bool PushOut(const JPH::Shape& shape, const Vec& middle, float most, Vec& out, float gap = 0,
                 Who who = Who::Standing) const;
    // How deep the shape is in anything.
    float Depth(const JPH::Shape& shape, const Vec& middle, Who who) const;
    // Is it in anything at all?
    bool Touches(const JPH::Shape& shape, const Vec& middle, Who who) const;

    bool HasOthers() const { return world.others != nullptr; }
    Meets What(const JPH::BodyID& body) const { return world.others ? world.others->What(body) : Meets::Thing; }
    // A point that goes along with a body. False when the body is gone.
    bool OnBody(const JPH::BodyID& body, const Vec& point, JPH::Vec3& there) const;
    bool FromBody(const JPH::BodyID& body, JPH::Vec3Arg there, Vec& point) const;

private:
    Hit CastTo(const JPH::Shape& shape, const Vec& middle, const Vec& way, float minimumUp, Who who) const;
    Hit CastOnce(const JPH::Shape& shape, const Vec& middle, const Vec& way, float minimumUp, Who who) const;
    JPH::RVec3 ToJolt(const Vec& v) const { return {v.x * world.unit, v.y * world.unit, v.z * world.unit}; }
    Vec ToGame(JPH::Vec3Arg v) const { return {v.GetX() / world.unit, v.GetY() / world.unit, v.GetZ() / world.unit}; }
    const World& world;
    const float& turned; // His heading,
    const float& length; // and how long he is now.
    const float deepest;
};
} // namespace walking
} // namespace septim

#endif
