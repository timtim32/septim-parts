// Floors in the game are many bodies beside each other. Jolt looks at a thing with one of them at a time, so what rolls
// or slides over a level floor would trip over the edge of each next piece. Its own help against that stays within one
// body, and knows an edge only by corners that two faces share.
#include "Inside.h"

#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseQuery.h>

namespace septim
{
namespace bodies
{
namespace
{
constexpr float LEVEL = 0.1f;         // Game units: what stands out less than this over a floor is level with it.
constexpr float SAME_WAY = 0.999848f; // The cosine of one degree.
// Units a second. What comes slower is not looked at: a thing that lies still costs nothing.
constexpr float COMES = 1;

// Where something touches a piece of what stands still. All is seen from the middle of the thing.
struct Side
{
    const JPH::Body& body;
    JPH::SubShapeID piece;
    JPH::Vec3 point, away; // `away` goes out of the piece.
};

// Whether the piece of `one` lies under the plane in which `other` is touched, as far as the thing can come within a
// step: at the far end of a large floor the last digits of `away` would count as a slope.
bool Under(const Side& one, const Side& other, JPH::Vec3 middle, float near, float rounding, float unit)
{
    JPH::Shape::SupportingFace highest;
    one.body.GetTransformedShape().GetSupportingFace(one.piece, -other.away, middle, highest);
    for (const JPH::Vec3& corner : highest)
    {
        const JPH::Vec3 along = corner - one.point;
        const JPH::Vec3 closer = one.point + along * std::min(near / std::max(along.Length(), 1e-6f), 1.0f);
        if ((closer - other.point).Dot(other.away) + rounding > LEVEL * unit)
            return false;
    }
    return !highest.empty(); // Of a ball Jolt tells no face.
}
} // namespace

// A thing that lies on a plane has all of itself above it, for each of its pieces has no hollows. So a piece of the
// world that lies wholly under that plane cannot be in its way, and a touch with it at its edge or its side is none.
bool World::Inside::Covered(const JPH::Body& body, const JPH::Body& other, const JPH::CollideShapeResult& hit) const
{
    if (!body.IsDynamic() || !other.IsStatic() || other.IsSensor() || !Mine(body) || !Mine(other))
        return false;
    const JPH::Vec3 middle = body.GetCenterOfMassPosition();
    const Side its{other, hit.mSubShapeID2, hit.mContactPointOn2,
                   -hit.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero())};
    // Coming down on a level top is landing. That is most of all touches, and saves the search below.
    const JPH::Vec3 down = system.GetGravity();
    if (its.away.Dot(down) < -SAME_WAY * down.Length())
        return false;
    // What lies is pulled into its floor in each half step. That is not coming.
    const JPH::Vec3 pulled = down * body.GetMotionProperties()->GetGravityFactor() * (STEP / PARTS);
    if ((body.GetPointVelocityCOM(its.point) - pulled).Dot(its.away) > -COMES * settings.unit)
        return false;

    JPH::AABox box = body.GetWorldSpaceBounds();
    box.ExpandBy(JPH::Vec3::sReplicate(LOOKS_FURTHEST + roundest));
    JPH::AllHitCollisionCollector<JPH::CollideShapeBodyCollector> around;
    system.GetBroadPhaseQuery().CollideAABox(box, around,
                                             JPH::SpecifiedBroadPhaseLayerFilter(JPH::BroadPhaseLayer(STILL)),
                                             JPH::SpecifiedObjectLayerFilter(STILL));

    // Looks for a plane on which the same piece of the thing lies, and that the other is under. When each is under the
    // plane of the other, as the two sides of a ridge are, both stay.
    class Planes final : public JPH::CollideShapeCollector
    {
    public:
        Planes(const Inside& in, const Side& touched, JPH::SubShapeID piece, JPH::Vec3 from, JPH::Vec3 goes,
               float around)
            : inside(in), its(touched), of(piece), middle(from), speed(goes), near(around)
        {
        }
        void AddHit(const JPH::CollideShapeResult& found) override
        {
            const Side floor{*body, found.mSubShapeID2, found.mContactPointOn2,
                             -found.mPenetrationAxis.NormalizedOr(JPH::Vec3::sZero())};
            if (covered || found.mSubShapeID1 != of || floor.away.Dot(its.away) > SAME_WAY)
                return;
            const float unit = inside.settings.unit;
            // Not when it comes down on it: then the touch holds an end that swings down.
            if ((speed - speed.Dot(floor.away) * floor.away).Dot(its.away) > -COMES * unit)
                return;
            covered = Under(its, floor, middle, near, inside.RoundingOf(its.body, its.piece), unit) &&
                      !Under(floor, its, middle, near, inside.RoundingOf(floor.body, floor.piece), unit);
            if (covered)
                ForceEarlyOut();
        }
        const JPH::Body* body = nullptr;
        bool covered = false;

    private:
        const Inside& inside;
        const Side& its;
        const JPH::SubShapeID of;
        const JPH::Vec3 middle, speed;
        const float near;
    };
    Planes planes(*this, its, hit.mSubShapeID1, middle, body.GetLinearVelocity(), 2 * Of(body).reach + LOOKS_FURTHEST);
    const Stops stops(body);
    for (const JPH::BodyID& id : around.mHits)
    {
        const JPH::Body& floor = *Find(id);
        // Within one piece of triangles Jolt does it itself.
        if (!Mine(floor) || !stops.ShouldCollideLocked(floor) ||
            (&floor == &other && floor.GetShape()->GetType() != JPH::EShapeType::Compound))
            continue;
        JPH::CollideShapeSettings how;
        how.mCollectFacesMode = JPH::ECollectFacesMode::CollectFaces;
        how.mActiveEdgeMovementDirection = body.GetLinearVelocity();
        planes.body = &floor;
        Collide(body, floor, JPH::Mat44::sRotation(body.GetRotation()),
                floor.GetCenterOfMassTransform().PostTranslated(-middle), how, planes, JPH::ShapeFilter());
        if (planes.covered)
            return true;
    }
    return false;
}
} // namespace bodies
} // namespace septim
