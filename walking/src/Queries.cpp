#include "Queries.h"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

#include <algorithm>

namespace septim
{
namespace walking
{
namespace
{
const JPH::BroadPhaseLayerFilter allBroadPhase{};
const JPH::ObjectLayerFilter allLayers{};
const JPH::BodyFilter allBodies{};

template <typename T> const T& Or(const T* one, const T& other) { return one != nullptr ? *one : other; }

// The shapes of Jolt stand along y, and here z is up.
JPH::RMat44 Upright(JPH::RVec3Arg middle)
{
    const float half = std::sqrt(0.5f);
    return JPH::RMat44::sRotationTranslation(JPH::Quat(half, 0, 0, half), middle);
}

// The nearest hit whose normal points far enough up.
class NearestGround final : public JPH::CastShapeCollector
{
public:
    explicit NearestGround(float up) : minimumUp(up) {}
    void AddHit(const JPH::ShapeCastResult& result) override
    {
        if (-result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero()).GetZ() < minimumUp)
            return;
        const float early = result.GetEarlyOutFraction();
        if (found && early >= hit.GetEarlyOutFraction())
            return;
        found = true;
        hit = result;
        UpdateEarlyOutFraction(early);
    }
    bool found = false;
    JPH::ShapeCastResult hit;

private:
    float minimumUp;
};
} // namespace

Hit Queries::Cast(const JPH::Shape& shape, const Vec& middle, const Vec& way) const
{
    const JPH::RVec3 base = ToJolt(middle);
    const JPH::RShapeCast cast =
        JPH::RShapeCast::sFromWorldTransform(&shape, JPH::Vec3::sReplicate(1), Upright(base), JPH::Vec3(ToJolt(way)));
    JPH::ShapeCastSettings settings;
    JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> hits;
    world.query->CastShape(cast, settings, base, hits, Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers),
                           Or(world.filter, allBodies));
    Hit hit;
    if (!hits.HadHit())
        return hit;
    hit.found = true;
    hit.part = hits.mHit.mFraction;
    hit.point = middle + ToGame(hits.mHit.mContactPointOn2);
    const JPH::Vec3 normal = -hits.mHit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sAxisZ());
    hit.normal = {normal.GetX(), normal.GetY(), normal.GetZ()};
    hit.body = hits.mHit.mBodyID2;
    hit.id = hits.mHit.mSubShapeID2;
    return hit;
}

Hit Queries::CastDown(const JPH::Shape& shape, const Vec& middle, float way, float minimumUp) const
{
    const JPH::RVec3 base = ToJolt(middle);
    const JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(&shape, JPH::Vec3::sReplicate(1), Upright(base),
                                                                      JPH::Vec3(ToJolt({0, 0, -way})));
    JPH::ShapeCastSettings settings;
    NearestGround ground(minimumUp);
    world.query->CastShape(cast, settings, base, ground, Or(world.broadPhase, allBroadPhase),
                           Or(world.layers, allLayers), Or(world.filter, allBodies));
    Hit hit;
    if (!ground.found)
        return hit;
    hit.found = true;
    hit.part = ground.hit.mFraction;
    hit.point = middle + ToGame(ground.hit.mContactPointOn2);
    const JPH::Vec3 normal = -ground.hit.mPenetrationAxis.Normalized();
    hit.normal = {normal.GetX(), normal.GetY(), normal.GetZ()};
    hit.body = ground.hit.mBodyID2;
    hit.id = ground.hit.mSubShapeID2;
    return hit;
}

Hit Queries::Ray(const Vec& from, const Vec& way) const
{
    const JPH::RRayCast ray(ToJolt(from), JPH::Vec3(ToJolt(way)));
    JPH::RayCastSettings settings; // Leaves out the backs of triangles.
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> hits;
    world.query->CastRay(ray, settings, hits, Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers),
                         Or(world.filter, allBodies));
    Hit hit;
    if (!hits.HadHit())
        return hit;
    hit.found = true;
    hit.part = hits.mHit.mFraction;
    hit.point = from + way * hit.part;
    hit.body = hits.mHit.mBodyID;
    hit.id = hits.mHit.mSubShapeID2;
    hit.normal = {0, 0, 1};
    const JPH::BodyLockRead lock(*world.bodies, hit.body);
    if (lock.Succeeded())
    {
        const JPH::Vec3 normal = lock.GetBody().GetWorldSpaceSurfaceNormal(hit.id, ray.GetPointOnRay(hit.part));
        hit.normal = {normal.GetX(), normal.GetY(), normal.GetZ()};
    }
    return hit;
}

bool Queries::PushOut(const JPH::Shape& shape, const Vec& middle, float most, Vec& out) const
{
    out = {};
    for (int round = 0; round < 8; ++round)
    {
        const JPH::RVec3 base = ToJolt(middle + out);
        JPH::CollideShapeSettings settings;
        JPH::ClosestHitCollisionCollector<JPH::CollideShapeCollector> hits; // The deepest.
        world.query->CollideShape(
            &shape, JPH::Vec3::sReplicate(1), Upright(base).PreTranslated(shape.GetCenterOfMass()), settings, base,
            hits, Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers), Or(world.filter, allBodies));
        const float deep = hits.HadHit() ? hits.mHit.mPenetrationDepth / world.unit : 0;
        if (deep < 0.02f)
            return true;
        const JPH::Vec3 normal = -hits.mHit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
        // Sideways only. Against a floor or a ceiling the nearest way is up or down, so there it goes from the point.
        Vec side{normal.GetX(), normal.GetY(), 0};
        float length = Length(side), step = 0;
        if (length > 0.3f)
            step = deep / length;
        else
        {
            const Vec point = ToGame(hits.mHit.mContactPointOn2);
            side = {-point.x, -point.y, 0};
            length = Length(side);
            step = 1;
        }
        if (length < 1e-3f)
            return false;
        out = out + side * ((step + 0.02f) / length);
        if (Length(out) > most)
            return false;
    }
    return false;
}
} // namespace walking
} // namespace septim
