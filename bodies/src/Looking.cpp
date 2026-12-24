// What a ray or a moving shape hits first.
#include "Inside.h"

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

namespace septim
{
namespace bodies
{
namespace
{
class Chosen final : public JPH::BodyFilter
{
public:
    Chosen(const World::Inside& its, const Choice* which) : inside(its), choice(which) {}
    bool ShouldCollideLocked(const JPH::Body& body) const override
    {
        return !body.IsSensor() && inside.Mine(body) && (choice == nullptr || choice->Sees(inside.Of(body).name));
    }

private:
    const World::Inside& inside;
    const Choice* choice;
};

Found Tell(const World::Inside& inside, const JPH::Body& body, JPH::SubShapeID where, JPH::Vec3 point, JPH::Vec3 away,
           float share)
{
    Found found;
    found.who = inside.Of(body).name;
    World::Inside::Describe(body, where, found.part, found.material);
    found.point = From(point, inside.settings.unit);
    found.away = From(away);
    found.share = share;
    return found;
}
} // namespace

Found World::Ray(const Vec& from, const Vec& to, const Choice* choice) const
{
    const float unit = inside->settings.unit;
    if (!Sane(from) || !Sane(to))
        return {};
    const JPH::RRayCast ray(To(from, unit), To(to, unit) - To(from, unit));
    if (ray.mDirection == JPH::Vec3::sZero())
        return {};
    // A mesh has a side for each way (see Shape.cpp), so the back of a triangle need not count.
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> first;
    inside->system.GetNarrowPhaseQueryNoLock().CastRay(ray, JPH::RayCastSettings(), first, {}, {},
                                                       Chosen(*inside, choice));
    if (!first.HadHit())
        return {};
    const JPH::RayCastResult& hit = first.mHit;
    const JPH::Body& body = *inside->Find(hit.mBodyID);
    const JPH::Vec3 point = ray.GetPointOnRay(hit.mFraction);
    const JPH::Vec3 away =
        hit.mFraction > 0 ? body.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point) : -ray.mDirection.Normalized();
    return Tell(*inside, body, hit.mSubShapeID2, point, away, hit.mFraction);
}

Found World::Sweep(const Shape& shape, const Place& from, const Vec& to, const Choice* choice) const
{
    const float unit = inside->settings.unit;
    if (!shape || shape.Inside()->hasMesh || shape.Inside()->unit != unit || !Sane(from) || !Sane(to))
        return {};
    const JPH::Vec3 start = To(from.at, unit), way = To(to, unit) - start;
    // About the start, for the sake of the last digits.
    const JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(
        shape.Inside()->shape, JPH::Vec3::sOne(), JPH::Mat44::sRotationTranslation(To(from.turn), start), way);
    JPH::ShapeCastSettings settings;
    settings.mReturnDeepestPoint = true;
    JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> first;
    inside->system.GetNarrowPhaseQueryNoLock().CastShape(cast, settings, start, first, {}, {}, Chosen(*inside, choice));
    if (!first.HadHit())
        return {};
    const JPH::ShapeCastResult& hit = first.mHit;
    const JPH::Vec3 away = -hit.mPenetrationAxis.NormalizedOr(way.NormalizedOr(JPH::Vec3::sAxisZ()));
    return Tell(*inside, *inside->Find(hit.mBodyID2), hit.mSubShapeID2, start + hit.mContactPointOn2, away,
                hit.mFraction);
}
} // namespace bodies
} // namespace septim
