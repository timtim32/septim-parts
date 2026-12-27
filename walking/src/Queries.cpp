#include "Queries.h"

#include <Jolt/Physics/Body/Body.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/TransformedShape.h>

#include <algorithm>
#include <cmath>

namespace septim
{
namespace walking
{
namespace
{
const JPH::BroadPhaseLayerFilter allBroadPhase{};
const JPH::ObjectLayerFilter allLayers{};

template <typename T> const T& Or(const T* one, const T& other) { return one != nullptr ? *one : other; }

// The shapes of Jolt stand along y, and here z is up. Their -z looks along his heading.
JPH::RMat44 Upright(JPH::RVec3Arg middle, float heading)
{
    const float half = std::sqrt(0.5f);
    JPH::Quat turn(half, 0, 0, half);
    if (heading != 0)
        turn = JPH::Quat::sRotation(JPH::Vec3::sAxisZ(), -heading) * turn;
    return JPH::RMat44::sRotationTranslation(turn, middle);
}

// The filter of the game, and who counts.
class Counts final : public JPH::BodyFilter
{
public:
    Counts(const World& w, Who some) : world(w), who(some) {}
    bool ShouldCollide(const JPH::BodyID& body) const override
    {
        if (world.filter != nullptr && !world.filter->ShouldCollide(body))
            return false;
        const Meets what = world.others != nullptr ? world.others->What(body) : Meets::Thing;
        switch (who)
        {
        case Who::Nobody:
            return what == Meets::Thing;
        case Who::Standing:
            return what != Meets::GivesWay;
        case Who::GivesWay:
            return what == Meets::GivesWay;
        case Who::Firm:
            return what == Meets::Stands;
        case Who::Everybody:
            break;
        }
        return true;
    }
    bool ShouldCollideLocked(const JPH::Body& body) const override
    {
        return world.filter == nullptr || world.filter->ShouldCollideLocked(body);
    }

private:
    const World& world;
    const Who who;
};

// Whether a line that goes this way comes on a surface from behind. The front that the game tells only chooses a side:
// for the ground it is up, and on a slope a line can go up and still come from outside.
bool FromBehind(const World& world, const JPH::Body& body, JPH::SubShapeID where, JPH::Vec3Arg normal, JPH::Vec3Arg way)
{
    constexpr float SAYS = 1e-3f; // As a cosine. When it lies in the surface, it says nothing about its sides.
    if (world.fronts != nullptr)
    {
        const Vec front = world.fronts->FrontOf(body, where);
        const float like = JPH::Vec3(front.x, front.y, front.z).NormalizedOr(JPH::Vec3::sZero()).Dot(normal);
        if (std::abs(like) > SAYS)
            return normal.Dot(way) * like > 0;
    }
    return normal.Dot(way) > 0;
}

constexpr float SAME = 0.9998f; // The cosine of a degree. Two directions that are this near to each other are one.

// The triangles about a point, and which of two directions out of them can be. Where a triangle goes up from the point
// towards such a direction, whoever comes from there would have met it first.
class About final : public JPH::CollideShapeCollector
{
public:
    About(JPH::Vec3Arg one, JPH::Vec3Arg other, float near) : first(one), second(other), point(near) {}
    void AddHit(const JPH::CollideShapeResult& hit) override
    {
        constexpr float FLAT = 0.05f; // As the sine of an angle: nearly level counts as level.
        if (hit.mShape2Face.size() != 3)
            return;
        const JPH::Vec3 a = hit.mShape2Face[0], b = hit.mShape2Face[1], c = hit.mShape2Face[2]; // From the point.
        const JPH::Vec3 face = (b - a).Cross(c - a).NormalizedOr(JPH::Vec3::sZero());
        if (face.IsNearZero())
            return;
        first.Meets(face, Rises(hit.mShape2Face, face, first.way) > FLAT);
        second.Meets(face, Rises(hit.mShape2Face, face, second.way) > FLAT);
    }
    // The first when it can be, and otherwise the second. When neither can be, he meets the triangle that is nearest to
    // the second: not just the one that the hit names, for at an edge that differs with their order.
    JPH::Vec3 Best() const
    {
        if (!first.over)
            return first.Exact();
        return second.over ? second.face : second.Exact();
    }

private:
    // How steeply the triangle goes up from the point towards a direction, where it goes up most: the sine of it. Only
    // the sides that the point lies on end the triangle there. How far away its corners are does not count.
    float Rises(const JPH::CollideShapeResult::Face& corners, JPH::Vec3Arg face, JPH::Vec3Arg up) const
    {
        JPH::Vec3 along[3], in[3];
        int ends = 0;
        for (int i = 0; i < 3; ++i)
        {
            const JPH::Vec3 side = (corners[(i + 1) % 3] - corners[i]).NormalizedOr(JPH::Vec3::sZero());
            const JPH::Vec3 inwards = face.Cross(side);
            if (-inwards.Dot(corners[i]) > point)
                continue;
            along[ends] = side;
            in[ends++] = inwards;
        }
        const auto has = [&](JPH::Vec3Arg way)
        { return std::all_of(in, in + ends, [&](JPH::Vec3Arg inwards) { return way.Dot(inwards) > -1e-4f; }); };
        const JPH::Vec3 steepest = up - face * up.Dot(face);
        if (has(steepest))
            return steepest.Length();
        float most = 0;
        for (int i = 0; i < ends; ++i)
        {
            const JPH::Vec3 way = up.Dot(along[i]) < 0 ? -along[i] : along[i];
            if (has(way))
                most = std::max(most, up.Dot(way));
        }
        return most;
    }

    struct Direction
    {
        explicit Direction(JPH::Vec3Arg to) : way(to), face(to) {}
        void Meets(JPH::Vec3Arg triangle, bool rises)
        {
            over = over || rises;
            const float like = triangle.Dot(way);
            if (std::abs(like) <= nearest)
                return;
            nearest = std::abs(like);
            face = like < 0 ? -triangle : triangle;
        }
        // That of a triangle that is nearly the same, if there is one.
        JPH::Vec3 Exact() const { return nearest > SAME ? face : way; }
        JPH::Vec3 way, face; // The triangle that is nearest to it.
        float nearest = 0;
        bool over = false; // A triangle rises above it.
    };
    Direction first, second;
    float point; // So near to a side of a triangle it lies on that side.
};

// The nearest hit that is in the way: what he only touches and leaves is not. With the normal towards him, also from
// the back of a surface, and that normal points far enough up.
class Nearest final : public JPH::CastShapeCollector
{
public:
    Nearest(const JPH::RShapeCast& his, JPH::RVec3Arg middle, JPH::Vec3Arg goes, float up, float most,
            JPH::Vec3Arg front, float unit)
        : cast(his), base(middle), way(goes), ahead(front), minimumUp(up), deepest(most), point(POINT * unit)
    {
        point.SetEmbedded();
    }
    void AddHit(const JPH::ShapeCastResult& result) override
    {
        const float early = result.GetEarlyOutFraction();
        if (found && early >= hit.GetEarlyOutFraction())
            return;
        if (result.mFraction == 0 && result.mPenetrationDepth > deepest)
        {
            // His middle is inside it. It does not hold him, so that he can get out.
            within = result.mBodyID2;
            return;
        }
        JPH::Vec3 towards = -result.mPenetrationAxis.NormalizedOr(JPH::Vec3::sAxisZ());
        // What he meets on his way is against that way. What he touches already is seen from the middle of him that is
        // nearest to it.
        JPH::Vec3 from = -way;
        if (result.mFraction <= 0)
        {
            from = -result.mContactPointOn2;
            const float along = ahead.LengthSq();
            if (along > 0)
                from -= ahead * JPH::Clamp(from.Dot(ahead) / along, -1.0f, 1.0f);
        }
        if (towards.Dot(from) < 0)
            towards = -towards;
        towards = OfSurface(result, towards, from);
        if (towards.Dot(way) > -1e-4f * way.Length() || towards.GetZ() < minimumUp)
            return;
        found = true;
        hit = result;
        normal = towards;
        UpdateEarlyOutFraction(early);
    }
    bool found = false;
    JPH::BodyID within;
    JPH::ShapeCastResult hit;
    JPH::Vec3 normal = JPH::Vec3::sAxisZ();

private:
    // On the edge of a triangle the direction is that from the edge to him. In a flat floor there is no edge, though it
    // is made of many triangles, and then it is that of the triangle. Jolt can tell the two apart as well, but it
    // looks at the edge from the front of the triangle: in a world in which every triangle is there twice, once for
    // each side, it says of every edge that it is hollow. So what lies about the point decides, whichever way it faces.
    JPH::Vec3 OfSurface(const JPH::ShapeCastResult& result, JPH::Vec3Arg towards, JPH::Vec3Arg from) const
    {
        const JPH::TransformedShape& other = *GetContext();
        JPH::SubShapeID rest;
        const JPH::Shape* leaf = other.mShape->GetLeafShape(result.mSubShapeID2, rest);
        if (leaf == nullptr || leaf->GetType() != JPH::EShapeType::Mesh)
            return towards;
        const JPH::RVec3 at = base + result.mContactPointOn2;
        JPH::Vec3 face = other.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, at);
        if (face.Dot(from) < 0)
            face = -face;
        // Where his side touches, that side says it best: what Jolt finds when two things just touch may be far off,
        // and differs with the order of the corners of a triangle.
        const JPH::Vec3 his(cast.mCenterOfMassStart.InversedRotationTranslation() *
                            (base + result.mContactPointOn1 - result.mFraction * way));
        const JPH::Vec3 side =
            -cast.mCenterOfMassStart.Multiply3x3(cast.mShape->GetSurfaceNormal(result.mSubShapeID1, his));
        if (std::abs(face.Dot(side)) > SAME)
            return face;
        JPH::CollideShapeSettings settings;
        settings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideWithAll;
        settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
        settings.mCollectFacesMode = JPH::ECollectFacesMode::CollectFaces;
        About about(side, towards, point.GetRadius());
        other.CollideShape(&point, JPH::Vec3::sReplicate(1), JPH::RMat44::sTranslation(at), settings, at, about);
        return about.Best();
    }

    static constexpr float POINT = 0.05f; // In game units: what is this near to a point lies at it.
    const JPH::RShapeCast& cast;
    const JPH::RVec3 base;
    JPH::Vec3 way, ahead;
    float minimumUp, deepest;
    JPH::SphereShape point;
};
} // namespace

Hit Queries::Cast(const JPH::Shape& shape, const Vec& middle, const Vec& way, Who who) const
{
    return CastTo(shape, middle, way, -2, who);
}

Hit Queries::CastDown(const JPH::Shape& shape, const Vec& middle, float way, float minimumUp) const
{
    return CastTo(shape, middle, {0, 0, -way}, minimumUp, Who::Nobody);
}

Hit Queries::CastTo(const JPH::Shape& shape, const Vec& middle, const Vec& way, float minimumUp, Who who) const
{
    Hit hit = CastOnce(shape, middle, way, minimumUp, who);
    const float far = Length(way);
    if (!hit.found || hit.part > 0 || Dot(hit.normal, way) > -0.9999f * far)
        return hit;
    // Straight against him from the start: so it says of what he only touches, too. From a little back it knows better.
    constexpr float BACK = 0.1f;
    const Vec before = way * (BACK / far);
    hit = CastOnce(shape, middle - before, way + before, minimumUp, who);
    hit.part = std::max(0.0f, (hit.part * (far + BACK) - BACK) / far);
    return hit;
}

Hit Queries::CastOnce(const JPH::Shape& shape, const Vec& middle, const Vec& way, float minimumUp, Who who) const
{
    const JPH::RVec3 base = ToJolt(middle);
    const JPH::Vec3 goes(ToJolt(way));
    const JPH::RShapeCast cast =
        JPH::RShapeCast::sFromWorldTransform(&shape, JPH::Vec3::sReplicate(1), Upright(base, turned), goes);
    JPH::ShapeCastSettings settings;
    settings.mBackFaceModeTriangles = JPH::EBackFaceMode::CollideWithBackFaces;
    settings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideWithAll; // Nearest finds out itself what is an edge.
    settings.mReturnDeepestPoint = true;
    const float ahead = length * world.unit;
    Nearest nearest(cast, base, goes, minimumUp, deepest * world.unit,
                    ahead > 0 ? JPH::Vec3(std::sin(turned) * ahead, std::cos(turned) * ahead, 0) : JPH::Vec3::sZero(),
                    world.unit);
    world.query->CastShape(cast, settings, base, nearest, Or(world.broadPhase, allBroadPhase),
                           Or(world.layers, allLayers), Counts(world, who));
    Hit hit;
    hit.within = nearest.within;
    if (!nearest.found)
        return hit;
    hit.found = true;
    hit.part = nearest.hit.mFraction;
    hit.point = middle + ToGame(nearest.hit.mContactPointOn2);
    hit.normal = {nearest.normal.GetX(), nearest.normal.GetY(), nearest.normal.GetZ()};
    hit.body = nearest.hit.mBodyID2;
    hit.id = nearest.hit.mSubShapeID2;
    if (hit.part <= 0)
        hit.deep = nearest.hit.mPenetrationDepth / world.unit;
    return hit;
}

Hit Queries::Ray(const Vec& from, const Vec& way) const
{
    const JPH::RRayCast ray(ToJolt(from), JPH::Vec3(ToJolt(way)));
    JPH::RayCastSettings settings;
    settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces); // Many floors in the models face down.
    JPH::ClosestHitCollisionCollector<JPH::CastRayCollector> hits;
    world.query->CastRay(ray, settings, hits, Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers),
                         Counts(world, Who::Nobody));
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
        hit.behind = FromBehind(world, lock.GetBody(), hit.id, normal, ray.mDirection);
        if (Dot(hit.normal, way) > 0)
            hit.normal = hit.normal * -1;
    }
    return hit;
}

void Queries::Through(const Vec& from, const Vec& way, std::vector<Crossing>& all) const
{
    all.clear();
    const JPH::RRayCast ray(ToJolt(from), JPH::Vec3(ToJolt(way)));
    JPH::RayCastSettings settings;
    settings.SetBackFaceMode(JPH::EBackFaceMode::CollideWithBackFaces);
    settings.mTreatConvexAsSolid = false;
    JPH::AllHitCollisionCollector<JPH::CastRayCollector> hits;
    world.query->CastRay(ray, settings, hits, Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers),
                         Counts(world, Who::Nobody));
    hits.Sort();
    const float same = 0.01f / std::max(Length(way), 0.01f);
    for (const JPH::RayCastResult& hit : hits.mHits)
    {
        const JPH::BodyLockRead lock(*world.bodies, hit.mBodyID);
        if (!lock.Succeeded())
            continue;
        const JPH::Vec3 normal =
            lock.GetBody().GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, ray.GetPointOnRay(hit.mFraction));
        const Crossing now{hit.mFraction, hit.mBodyID,
                           FromBehind(world, lock.GetBody(), hit.mSubShapeID2, normal, ray.mDirection)};
        // On the edge between two triangles it meets both, and in some worlds each triangle is there twice.
        bool twice = false;
        for (std::size_t i = all.size(); i > 0 && now.part - all[i - 1].part < same; --i)
            twice = twice || (all[i - 1].body == now.body && all[i - 1].leaves == now.leaves);
        if (!twice)
            all.push_back(now);
    }
}

bool Queries::PushOut(const JPH::Shape& shape, const Vec& middle, float most, Vec& out, float gap, Who who) const
{
    out = {};
    for (int round = 0; round < 8; ++round)
    {
        const JPH::RVec3 base = ToJolt(middle + out);
        JPH::CollideShapeSettings settings;
        settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
        settings.mMaxSeparationDistance = gap / 2 * world.unit;
        JPH::ClosestHitCollisionCollector<JPH::CollideShapeCollector> hits; // The deepest.
        world.query->CollideShape(&shape, JPH::Vec3::sReplicate(1),
                                  Upright(base, turned).PreTranslated(shape.GetCenterOfMass()), settings, base, hits,
                                  Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers), Counts(world, who));
        if (!hits.HadHit())
            return true;
        float deep = hits.mHit.mPenetrationDepth / world.unit;
        // Of what he only just does not touch Jolt sometimes says that it is deep in him, and he would leap away.
        if (gap > 0 && deep > gap)
            deep = std::min(deep, Depth(shape, middle + out, who));
        const JPH::Vec3 normal = -hits.mHit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero());
        // Beside a wall he gets the whole gap back: of two shapes that just touch, a cast does not know the normal.
        if (gap > 0 && std::abs(normal.GetZ()) < 0.1f)
            deep += gap;
        else if (deep < 0.02f)
            return true;
        // Sideways only. Against a floor or a ceiling the nearest way is up or down, so there it goes from the point.
        Vec side{normal.GetX(), normal.GetY(), 0};
        float flat = Length(side), step = 0;
        if (flat > 0.3f)
            step = deep / flat;
        else
        {
            const Vec point = ToGame(hits.mHit.mContactPointOn2);
            side = {-point.x, -point.y, 0};
            flat = Length(side);
            step = 1;
        }
        if (flat < 1e-3f)
            return false;
        out = out + side * ((step + 0.02f) / flat);
        if (Length(out) > most)
            return false;
    }
    return false;
}

float Queries::Depth(const JPH::Shape& shape, const Vec& middle, Who who) const
{
    const JPH::RVec3 base = ToJolt(middle);
    JPH::CollideShapeSettings settings;
    settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
    JPH::ClosestHitCollisionCollector<JPH::CollideShapeCollector> hits;
    world.query->CollideShape(&shape, JPH::Vec3::sReplicate(1),
                              Upright(base, turned).PreTranslated(shape.GetCenterOfMass()), settings, base, hits,
                              Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers), Counts(world, who));
    return hits.HadHit() ? hits.mHit.mPenetrationDepth / world.unit : 0;
}

bool Queries::Touches(const JPH::Shape& shape, const Vec& middle, Who who) const
{
    const JPH::RVec3 base = ToJolt(middle);
    JPH::CollideShapeSettings settings;
    settings.mBackFaceMode = JPH::EBackFaceMode::CollideWithBackFaces;
    JPH::AnyHitCollisionCollector<JPH::CollideShapeCollector> hits;
    world.query->CollideShape(&shape, JPH::Vec3::sReplicate(1),
                              Upright(base, turned).PreTranslated(shape.GetCenterOfMass()), settings, base, hits,
                              Or(world.broadPhase, allBroadPhase), Or(world.layers, allLayers), Counts(world, who));
    return hits.HadHit();
}

bool Queries::OnBody(const JPH::BodyID& body, const Vec& point, JPH::Vec3& there) const
{
    if (body.IsInvalid())
        return false;
    const JPH::BodyLockRead lock(*world.bodies, body);
    // A loose thing shoots away from under him, and does not take him along.
    if (!lock.Succeeded() || lock.GetBody().IsDynamic())
        return false;
    there = JPH::Vec3(lock.GetBody().GetWorldTransform().InversedRotationTranslation() * ToJolt(point));
    return true;
}

bool Queries::FromBody(const JPH::BodyID& body, JPH::Vec3Arg there, Vec& point) const
{
    if (body.IsInvalid())
        return false;
    const JPH::BodyLockRead lock(*world.bodies, body);
    if (!lock.Succeeded())
        return false;
    const JPH::RVec3 now = lock.GetBody().GetWorldTransform() * there;
    const float u = world.unit;
    point = {static_cast<float>(now.GetX()) / u, static_cast<float>(now.GetY()) / u,
             static_cast<float>(now.GetZ()) / u};
    return true;
}
} // namespace walking
} // namespace septim
