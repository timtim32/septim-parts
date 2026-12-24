#include "Touching.h"

#include "Inside.h"

#include <algorithm>

namespace septim
{
namespace bodies
{
namespace
{
constexpr std::uint32_t FORGET = 2; // Steps without each other after which two have parted.
constexpr float STAYS = 0.1f; // Game units: who is in a zone goes out only when he is this far from it. Else somebody
                              // who stands at its edge and breathes would come in again and again.

JPH::Vec3 SpeedAt(const JPH::Body& body, JPH::Vec3 point)
{
    return body.IsStatic() ? JPH::Vec3::sZero() : body.GetPointVelocity(point);
}

// How fast the two come together, when `normal` goes from a to b.
float Towards(const JPH::Body& a, const JPH::Body& b, JPH::Vec3 point, JPH::Vec3 normal)
{
    return (SpeedAt(a, point) - SpeedAt(b, point)).Dot(normal);
}

bool Before(const Touch& a, const Touch& b)
{
    if (a.one.who.body != b.one.who.body)
        return a.one.who.body.value < b.one.who.body.value;
    if (a.other.who.body != b.other.who.body)
        return a.other.who.body.value < b.other.who.body.value;
    return !a.begins && b.begins;
}
} // namespace

std::uint64_t Touching::Key(const JPH::Body& a, const JPH::Body& b)
{
    return static_cast<std::uint64_t>(a.GetID().GetIndexAndSequenceNumber()) << 32 |
           b.GetID().GetIndexAndSequenceNumber();
}

// Jolt gives the body with the lower number first.
void Touching::Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where)
{
    if (!inside.Mine(a) || !inside.Mine(b))
        return;
    const std::uint64_t key = Key(a, b);
    Table& table = TableOf(key);
    const std::lock_guard<std::mutex> lock(table.lock);
    const auto known = table.pairs.find(key);
    if (known != table.pairs.end())
    {
        known->second.seen = inside.steps;
        known->second.puts = inside.Of(a).puts + inside.Of(b).puts;
        return;
    }

    JPH::Vec3 point = JPH::Vec3::sZero();
    for (const JPH::Vec3 p : where.mRelativeContactPointsOn1)
        point += p;
    point = where.mBaseOffset + point / static_cast<float>(std::max<size_t>(where.mRelativeContactPointsOn1.size(), 1));
    const float towards = Towards(a, b, point, where.mWorldSpaceNormal);
    // Jolt also tells of what is near and may pass by.
    if (where.mPenetrationDepth < 0 && where.mPenetrationDepth + towards * STEP / PARTS < 0)
        return;
    Begin(table.pairs[key], a, b, where.mSubShapeID1, where.mSubShapeID2, point, where.mWorldSpaceNormal);
}

void Touching::Begin(Pair& pair, const JPH::Body& a, const JPH::Body& b, JPH::SubShapeID partA, JPH::SubShapeID partB,
                     JPH::Vec3 point, JPH::Vec3 normal) const
{
    pair.seen = inside.steps;
    pair.puts = inside.Of(a).puts + inside.Of(b).puts;
    Touch& touch = pair.touch;
    const float unit = inside.settings.unit;
    touch.one.who = inside.Of(a).name;
    touch.other.who = inside.Of(b).name;
    inside.Describe(a, partA, touch.one.part, touch.one.material);
    inside.Describe(b, partB, touch.other.part, touch.other.material);
    touch.one.speed = From(SpeedAt(a, point), unit);
    touch.other.speed = From(SpeedAt(b, point), unit);
    touch.zone = inside.Of(a).zone || inside.Of(b).zone;
    touch.point = From(point, unit);
    touch.away = From(-normal);
    touch.speed = std::max(Towards(a, b, point, normal), 0.0f) / unit;
}

// Not left to Jolt, which forgets what sleeps and what stands still.
void Touching::Watch()
{
    for (const JPH::BodyID& id : inside.zones)
    {
        const JPH::Body& zone = *inside.Find(id);
        if (!zone.IsInBroadPhase())
            continue;
        JPH::AABox box = zone.GetWorldSpaceBounds();
        box.ExpandBy(JPH::Vec3::sReplicate(STAYS * inside.settings.unit + inside.Of(zone).rounding + inside.roundest));
        JPH::AllHitCollisionCollector<JPH::CollideShapeBodyCollector> around;
        inside.system.GetBroadPhaseQuery().CollideAABox(box, around);
        for (const JPH::BodyID& other : around.mHits)
        {
            const JPH::Body& body = *inside.Find(other);
            // What can never move is no guest, and another zone neither.
            if (inside.Mine(body) && !inside.Of(body).zone && body.CanBeKinematicOrDynamic() &&
                inside.asking->MayMeet(id.GetIndex(), other.GetIndex()))
                Look(zone, body);
        }
    }
}

void Touching::Look(const JPH::Body& zone, const JPH::Body& body)
{
    if (zone.GetShape()->MustBeStatic() && body.GetShape()->MustBeStatic())
        return; // Triangles do not see triangles.
    const float unit = inside.settings.unit, stays = STAYS * unit;
    JPH::CollideShapeSettings close;
    close.mMaxSeparationDistance = stays + inside.Of(zone).rounding + inside.Of(body).rounding;
    JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> found;
    const JPH::Vec3 base = body.GetCenterOfMassPosition(); // For the sake of the last digits.
    body.GetTransformedShape().CollideShape(zone.GetShape(), JPH::Vec3::sOne(), zone.GetCenterOfMassTransform(), close,
                                            base, found);
    const JPH::CollideShapeResult* deepest = nullptr;
    float deep = -stays;
    for (const JPH::CollideShapeResult& hit : found.mHits)
    {
        const float its = hit.mPenetrationDepth + inside.RoundingOf(zone, hit.mSubShapeID1) +
                          inside.RoundingOf(body, hit.mSubShapeID2);
        if (its > deep)
        {
            deep = its;
            deepest = &hit;
        }
    }
    if (deepest == nullptr)
        return;

    const bool first = zone.GetID() < body.GetID();
    const JPH::Body &a = first ? zone : body, &b = first ? body : zone;
    const std::uint64_t key = Key(a, b);
    Table& table = TableOf(key);
    const auto known = table.pairs.find(key);
    if (known != table.pairs.end())
        known->second.seen = inside.steps;
    else if (deep > 0)
    {
        const JPH::Vec3 normal = deepest->mPenetrationAxis.NormalizedOr(JPH::Vec3::sAxisZ()) * (first ? 1.0f : -1.0f);
        Begin(table.pairs[key], a, b, first ? deepest->mSubShapeID1 : deepest->mSubShapeID2,
              first ? deepest->mSubShapeID2 : deepest->mSubShapeID1, base + deepest->mContactPointOn2, normal);
    }
}

void Touching::Tell(std::vector<Touch>& touches)
{
    touches.clear();
    for (Table& table : tables)
        for (auto at = table.pairs.begin(); at != table.pairs.end();)
        {
            Pair& pair = at->second;
            if (!pair.told)
            {
                pair.told = true;
                touches.push_back(pair.touch);
            }
            const JPH::Body* a = inside.Find(pair.touch.one.who.body);
            const JPH::Body* b = inside.Find(pair.touch.other.who.body);
            const bool there = a != nullptr && b != nullptr && a->IsInBroadPhase() && b->IsInBroadPhase();
            // Of what sleeps nothing is heard, and it stays where it is. In zones it is looked for each time.
            const bool zone = pair.touch.zone;
            const bool sleeps = there && !zone && !a->IsActive() && !b->IsActive() &&
                                pair.puts == inside.Of(*a).puts + inside.Of(*b).puts;
            if (there && (sleeps || inside.steps - pair.seen <= (zone ? 0 : FORGET)))
            {
                if (sleeps)
                    pair.seen = inside.steps;
                ++at;
                continue;
            }
            Touch end;
            end.begins = false;
            end.one.who = pair.touch.one.who;
            end.other.who = pair.touch.other.who;
            end.zone = pair.touch.zone;
            touches.push_back(end);
            at = table.pairs.erase(at);
        }
    std::sort(touches.begin(), touches.end(), Before);
}

bool Asking::CanCollide(const JPH::CollisionGroup& one, const JPH::CollisionGroup& other) const
{
    if (std::max(one.GetGroupID(), other.GetGroupID()) >= inside.kept.size())
        return true; // One is of another part: see Mine.
    const World::Inside::Kept& a = inside.kept[one.GetGroupID()];
    const World::Inside::Kept& b = inside.kept[other.GetGroupID()];
    // Two that nothing moves have nothing to tell each other. For zones see Watch.
    if (a.zone || b.zone || (a.motion != Motion::Loose && b.motion == Motion::Still) ||
        (b.motion != Motion::Loose && a.motion == Motion::Still))
        return false;
    return MayMeet(one.GetGroupID(), other.GetGroupID());
}

bool Asking::MayMeet(std::uint32_t one, std::uint32_t other) const
{
    const World::Inside::Kept &a = inside.kept[one], &b = inside.kept[other];
    // Two that hang together, unless their joint says that they touch.
    const std::vector<std::uint32_t>& fewest = a.joints.size() < b.joints.size() ? a.joints : b.joints;
    const std::vector<std::uint32_t>& most = a.joints.size() < b.joints.size() ? b.joints : a.joints;
    for (const std::uint32_t joint : fewest)
        if (std::find(most.begin(), most.end(), joint) != most.end() && !inside.joints.at(joint).joint.meet)
            return false;
    return inside.settings.meetings == nullptr || inside.settings.meetings->MayMeet(a.name, b.name);
}
} // namespace bodies
} // namespace septim
