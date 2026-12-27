// What a ray or a moving shape hits: the first thing, or everything on the way.
#include "Inside.h"

#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>

#include <tuple>

namespace septim
{
namespace bodies
{
namespace
{
// A shape that touches something slides along it when it goes in by less than this: in game units, or as a share of its
// way.
constexpr float SLIDES = 0.01f, SLIDES_ALONG = 5e-4f;
constexpr float POINT = 1e-4f; // Metres: a ball that is as good as a point.

class Chosen final : public JPH::BodyFilter
{
public:
    Chosen(const World::Inside& its, const Choice* which) : inside(its), choice(which) {}
    bool ShouldCollideLocked(const JPH::Body& body) const override
    {
        if (!inside.Mine(body))
            return false;
        const World::Inside::Kept& its = inside.Of(body);
        if (its.zone)
            return choice != nullptr && choice->SeesZone(its.name);
        return choice == nullptr || choice->Sees(its.name);
    }

private:
    const World::Inside& inside;
    const Choice* choice;
};

// Keeps the first hit or all of them, of those that `Counts` lets by.
template <class Collector, class Counts> class Keeper final : public Collector
{
public:
    using Hit = typename Collector::ResultType;
    Keeper(bool wantsAll, const Counts& its) : all(wantsAll), counts(its) {}

    void AddHit(const Hit& its) override
    {
        Hit hit = its;
        if (!counts(*this->GetContext(), hit)) // It may put its direction right.
            return;
        if (all)
            hits.push_back(hit);
        else if (hit.GetEarlyOutFraction() < this->GetEarlyOutFraction())
        {
            this->UpdateEarlyOutFraction(hit.GetEarlyOutFraction());
            hits.assign(1, hit);
        }
    }

    std::vector<Hit> hits;

private:
    const bool all;
    const Counts& counts;
};

// The triangles of a mesh may have a front: see Shape.cpp. In its body, and 0 when there is none.
JPH::Vec3 Front(const JPH::Shape& shape, JPH::SubShapeID where)
{
    JPH::SubShapeID rest;
    const JPH::Shape* piece = shape.GetLeafShape(where, rest);
    if (piece == nullptr || piece->GetSubType() != JPH::EShapeSubType::Mesh)
        return JPH::Vec3::sZero();
    const std::uint32_t front = static_cast<const JPH::MeshShape*>(piece)->GetTriangleUserData(rest);
    return front == 0 ? JPH::Vec3::sZero() : Unpack(front);
}

bool FromFront(const JPH::TransformedShape& shape, JPH::SubShapeID where, JPH::Vec3 way)
{
    const JPH::Vec3 front = Front(*shape.mShape, where);
    return front == JPH::Vec3::sZero() || (shape.mShapeRotation * front).Dot(way) < 0;
}

// Whether a shape that seems to slide along a solid piece, or to leave it, goes further in after all. Jolt stops a
// little before a face, and there it can take the edge of a thin sheet for the nearest place. How deep two solid things
// are in each other only grows until it only shrinks, so it is enough to look ever further along the way. The direction
// off the piece is then the one from where the shape is just in it.
bool GoesIn(const JPH::RShapeCast& cast, const JPH::TransformedShape& other, JPH::ShapeCastResult& hit, float slides)
{
    JPH::SubShapeID rest;
    const JPH::TransformedShape piece = other.GetSubShapeTransformedShape(hit.mSubShapeID2, rest);
    if (piece.mShape == nullptr || piece.mShape->GetType() != JPH::EShapeType::Convex)
        return false;
    const float length = cast.mDirection.Length(),
                before = hit.mFraction > 0 ? 0 : std::max(hit.mPenetrationDepth, 0.0f);
    const float left = length * (1 - hit.mFraction);
    for (float gone = std::min(slides * 4, left); gone > 0; gone = gone < left ? std::min(gone * 2, left) : 0)
    {
        const JPH::Vec3 further = cast.mDirection * (hit.mFraction + gone / length);
        JPH::ClosestHitCollisionCollector<JPH::CollideShapeCollector> deepest;
        piece.CollideShape(cast.mShape, cast.mScale, cast.mCenterOfMassStart.PostTranslated(further),
                           JPH::CollideShapeSettings(), cast.mCenterOfMassStart.GetTranslation(), deepest);
        if (deepest.HadHit() && deepest.mHit.mPenetrationDepth > before + slides)
        {
            hit.mPenetrationAxis = deepest.mHit.mPenetrationAxis;
            return true;
        }
    }
    return false;
}

Found Tell(const World::Inside& inside, const JPH::Body& body, JPH::SubShapeID where, JPH::Vec3 point, JPH::Vec3 away,
           float share)
{
    Found found;
    found.who = inside.Of(body).name;
    World::Inside::Describe(body, where, found.part, found.material);
    found.zone = inside.Of(body).zone;
    found.point = From(point, inside.settings.unit);
    found.away = From(away);
    found.share = share;
    return found;
}

// From near to far, and of each piece only the nearest.
void Sort(std::vector<Found>& all)
{
    const auto piece = [](const Found& f) { return std::make_tuple(f.who.body.value, f.part, f.share); };
    std::sort(all.begin(), all.end(), [&](const Found& a, const Found& b) { return piece(a) < piece(b); });
    all.erase(std::unique(all.begin(), all.end(), [](const Found& a, const Found& b)
                          { return a.who.body.value == b.who.body.value && a.part == b.part; }),
              all.end());
    std::stable_sort(all.begin(), all.end(), [](const Found& a, const Found& b) { return a.share < b.share; });
}

// In the whole world, or in one body only.
void LookRay(const World::Inside& inside, const Vec& from, const Vec& to, const Choice* choice, bool all,
             std::vector<Found>& found, const JPH::Body* only = nullptr)
{
    const float unit = inside.settings.unit;
    if (!Sane(from) || !Sane(to))
        return;
    const JPH::RRayCast ray(To(from, unit), To(to, unit) - To(from, unit));
    if (ray.mDirection == JPH::Vec3::sZero())
        return;
    // A mesh has a side for each way (see Shape.cpp), so the back of a triangle need not count. Neither does that of a
    // solid piece: who begins inside goes out freely.
    JPH::RayCastSettings settings;
    settings.mTreatConvexAsSolid = false;
    const auto counts = [&](const JPH::TransformedShape& shape, const JPH::RayCastResult& hit)
    { return FromFront(shape, hit.mSubShapeID2, ray.mDirection); };
    Keeper<JPH::CastRayCollector, decltype(counts)> keeper(all, counts);
    if (only != nullptr)
        only->GetTransformedShape().CastRay(ray, settings, keeper);
    else
        inside.system.GetNarrowPhaseQueryNoLock().CastRay(ray, settings, keeper, {}, {}, Chosen(inside, choice));
    for (const JPH::RayCastResult& hit : keeper.hits)
    {
        const JPH::Body& body = *inside.Find(hit.mBodyID);
        const JPH::Vec3 point = ray.GetPointOnRay(hit.mFraction);
        const JPH::Vec3 away =
            hit.mFraction > 0 ? body.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, point) : -ray.mDirection.Normalized();
        found.push_back(Tell(inside, body, hit.mSubShapeID2, point, away, hit.mFraction));
    }
}

void LookSweep(const World::Inside& inside, const Shape& shape, const Place& from, const Vec& to, const Choice* choice,
               bool all, std::vector<Found>& found)
{
    const float unit = inside.settings.unit;
    if (!shape || shape.Inside()->hasMesh || shape.Inside()->unit != unit || !Sane(from) || !Sane(to))
        return;
    const JPH::Vec3 start = To(from.at, unit), way = To(to, unit) - start;
    // About the start, for the sake of the last digits.
    const JPH::RShapeCast cast = JPH::RShapeCast::sFromWorldTransform(
        shape.Inside()->shape, JPH::Vec3::sOne(), JPH::Mat44::sRotationTranslation(To(from.turn), start), way);
    const JPH::Vec3 middle = cast.mCenterOfMassStart.GetTranslation() - start;
    const auto away = [&](const JPH::ShapeCastResult& hit)
    { return -hit.mPenetrationAxis.NormalizedOr(way.NormalizedOr(JPH::Vec3::sAxisZ())); };
    const float slides = std::max(SLIDES * unit, SLIDES_ALONG * way.Length());
    const auto slidesAlong = [&](const JPH::TransformedShape& other, const JPH::ShapeCastResult& hit)
    {
        JPH::Vec3 out = away(hit);
        // Behind it already. Of a triangle that it touches and leaves, Jolt can tell the wrong side.
        if (out.Dot(middle + hit.mFraction * way - hit.mContactPointOn2) < 0)
            return true;
        if (hit.mFraction == 0)
        {
            // The way out is right to a degree; the surface itself is exact.
            const JPH::Vec3 flat = other.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, start + hit.mContactPointOn2);
            if (flat.Dot(out) > 0.999f)
                out = flat;
        }
        return -out.Dot(way) <= slides;
    };
    const auto counts = [&](const JPH::TransformedShape& other, JPH::ShapeCastResult& hit)
    { return way == JPH::Vec3::sZero() || !slidesAlong(other, hit) || GoesIn(cast, other, hit, slides); };
    JPH::ShapeCastSettings settings;
    settings.mReturnDeepestPoint = true;
    // Jolt would leave out what the shape seems to leave, and near a thin edge it is wrong in that: see GoesIn.
    settings.mBackFaceModeConvex = JPH::EBackFaceMode::CollideWithBackFaces;
    Keeper<JPH::CastShapeCollector, decltype(counts)> keeper(all, counts);
    inside.system.GetNarrowPhaseQueryNoLock().CastShape(cast, settings, start, keeper, {}, {}, Chosen(inside, choice));
    for (const JPH::ShapeCastResult& hit : keeper.hits)
        found.push_back(Tell(inside, *inside.Find(hit.mBodyID2), hit.mSubShapeID2, start + hit.mContactPointOn2,
                             away(hit), hit.mFraction));
}
} // namespace

Vec World::FrontOf(const JPH::Body& body, const JPH::SubShapeID& piece) const
{
    return inside->Mine(body) ? From(body.GetRotation() * Front(*body.GetShape(), piece)) : Vec();
}

Found World::Ray(const Vec& from, const Vec& to, const Choice* choice) const
{
    std::vector<Found> found;
    LookRay(*inside, from, to, choice, false, found);
    return found.empty() ? Found() : found.front();
}

Found World::Sweep(const Shape& shape, const Place& from, const Vec& to, const Choice* choice) const
{
    std::vector<Found> found;
    LookSweep(*inside, shape, from, to, choice, false, found);
    return found.empty() ? Found() : found.front();
}

Found World::RayOn(BodyId body, const Vec& from, const Vec& to) const
{
    const JPH::Body* its = inside->Find(body);
    std::vector<Found> found;
    if (its != nullptr && its->IsInBroadPhase())
        LookRay(*inside, from, to, nullptr, false, found, its);
    return found.empty() ? Found() : found.front();
}

Found World::Nearest(const Vec& point, float reach, const Choice* choice) const
{
    const float unit = inside->settings.unit;
    if (!Sane(point) || !Size(reach) || reach > LARGEST)
        return {};
    JPH::SphereShape ball(POINT);
    ball.SetEmbedded();
    const JPH::Vec3 at = To(point, unit);
    JPH::CollideShapeSettings settings;
    settings.mMaxSeparationDistance = reach * unit;
    settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
    JPH::ClosestHitCollisionCollector<JPH::CollideShapeCollector> nearest;
    // About the point, for the sake of the last digits.
    inside->system.GetNarrowPhaseQueryNoLock().CollideShape(&ball, JPH::Vec3::sOne(), JPH::Mat44::sTranslation(at),
                                                            settings, at, nearest, {}, {}, Chosen(*inside, choice));
    if (!nearest.HadHit())
        return {};
    const JPH::CollideShapeResult& hit = nearest.mHit;
    const JPH::Vec3 away = -hit.mPenetrationAxis.NormalizedOr(-JPH::Vec3::sAxisZ());
    const float far = hit.mPenetrationDepth > POINT ? 0 : hit.mContactPointOn2.Length() / unit;
    return Tell(*inside, *inside->Find(hit.mBodyID2), hit.mSubShapeID2, at + hit.mContactPointOn2, away,
                reach > 0 ? std::min(far / reach, 1.0f) : 0);
}

void World::RayThrough(const Vec& from, const Vec& to, std::vector<Found>& all, const Choice* choice) const
{
    all.clear();
    LookRay(*inside, from, to, choice, true, all);
    Sort(all);
}

void World::SweepThrough(const Shape& shape, const Place& from, const Vec& to, std::vector<Found>& all,
                         const Choice* choice) const
{
    all.clear();
    LookSweep(*inside, shape, from, to, choice, true, all);
    Sort(all);
}
} // namespace bodies
} // namespace septim
