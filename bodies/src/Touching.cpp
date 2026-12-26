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

// Jolt asks this before it takes a touch, also for one that it finds on the way of a fast body.
JPH::ValidateResult Touching::OnContactValidate(const JPH::Body& a, const JPH::Body& b, JPH::RVec3Arg,
                                                const JPH::CollideShapeResult& hit)
{
    if (!a.IsDynamic() || !b.IsStatic()) // Jolt gives what stands still last.
        return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
    return inside.Covered(a, b, hit) ? JPH::ValidateResult::RejectContact : JPH::ValidateResult::AcceptContact;
}

void Touching::Hit(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings& how)
{
    Meet(a, b, where);
    inside.Soften(a, b, where, how);
    inside.Bounce(a, b, where, how);
}

void Touching::OnContactSolved(const JPH::Body& a, const JPH::Body& b, const JPH::SolvedContactManifold& answer)
{
    inside.Answered(a, b, answer);
}

// Jolt gives the body with the lower number first.
void Touching::Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where)
{
    if (a.IsStatic() || b.IsStatic())
        inside.Deepen(a.IsStatic() ? b : a, where.mPenetrationDepth);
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

void Touching::RemoveZone(JPH::BodyID zone)
{
    zones.erase(std::remove_if(zones.begin(), zones.end(), [&](const Zone& one) { return one.body == zone; }),
                zones.end());
}

// What can never move is no guest, and another zone neither.
bool Touching::IsGuest(const JPH::Body& body) const
{
    return body.IsInBroadPhase() && inside.Mine(body) && !inside.Of(body).zone && body.CanBeKinematicOrDynamic();
}

// Not left to Jolt, which forgets what sleeps and what stands still.
void Touching::Watch()
{
    if (zones.empty())
    {
        changed.clear();
        return;
    }
    movers.clear();
    for (const JPH::BodyID& body : changed)
        Move(body);
    for (const JPH::BodyID& body : inside.movedLast)
        Move(body);
    changed.clear();

    for (Zone& zone : zones)
    {
        const JPH::Body& its = *inside.Find(zone.body);
        if (!its.IsInBroadPhase())
        {
            zone.anew = true;
            continue;
        }
        if (zone.anew || inside.Of(its).changed == inside.steps)
            LookAround(zone, its);
        else
            LookAtMovers(zone);
        zone.anew = false;

        for (Guest& guest : zone.guests)
        {
            // The game may answer otherwise than in the step before, so it is asked each time.
            if (!inside.asking->MayMeet(zone.body.GetIndex(), guest.body.GetIndex()))
                continue;
            const JPH::Body& body = *inside.Find(guest.body);
            if (guest.is == Is::Unknown)
                guest.is = Look(its, body);
            else if (guest.is != Is::Out)
            {
                const std::uint64_t key = its.GetID() < body.GetID() ? Key(its, body) : Key(body, its);
                Table& table = TableOf(key);
                const auto known = table.pairs.find(key);
                if (known != table.pairs.end())
                    known->second.seen = inside.steps;
                else if (guest.is == Is::In)
                    Look(its, body);
            }
        }
    }
}

void Touching::Move(JPH::BodyID body)
{
    const JPH::Body* its = inside.Find(body);
    if (its == nullptr || inside.Of(*its).changed == inside.steps)
        return;
    inside.Of(*its).changed = inside.steps;
    if (!IsGuest(*its))
        return;
    JPH::AABox box = its->GetWorldSpaceBounds();
    box.ExpandBy(JPH::Vec3::sReplicate(inside.Of(*its).rounding));
    movers.push_back({body, box});
}

// The zone is new or somewhere else: everybody near it is a guest that nothing is known of.
void Touching::LookAround(Zone& zone, const JPH::Body& its)
{
    zone.guests.clear();
    zone.box = its.GetWorldSpaceBounds();
    zone.box.ExpandBy(JPH::Vec3::sReplicate(STAYS * inside.settings.unit + inside.Of(its).rounding));
    JPH::AABox box = zone.box;
    box.ExpandBy(JPH::Vec3::sReplicate(inside.roundest));
    JPH::AllHitCollisionCollector<JPH::CollideShapeBodyCollector> around;
    inside.system.GetBroadPhaseQuery().CollideAABox(box, around);
    for (const JPH::BodyID& other : around.mHits)
        if (IsGuest(*inside.Find(other)))
            zone.guests.push_back({other, Is::Unknown});
}

void Touching::LookAtMovers(Zone& zone)
{
    const auto old = [&](const Guest& guest)
    {
        const JPH::Body* body = inside.Find(guest.body);
        return body == nullptr || inside.Of(*body).changed == inside.steps;
    };
    zone.guests.erase(std::remove_if(zone.guests.begin(), zone.guests.end(), old), zone.guests.end());
    for (const Mover& mover : movers)
        if (zone.box.Overlaps(mover.box))
            zone.guests.push_back({mover.body, Is::Unknown});
}

Touching::Is Touching::Look(const JPH::Body& zone, const JPH::Body& body)
{
    if (zone.GetShape()->MustBeStatic() && body.GetShape()->MustBeStatic())
        return Is::Out; // Triangles do not see triangles.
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
        return Is::Out;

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
    return deep > 0 ? Is::In : Is::AtTheEdge;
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
            // It goes up by one thing a step, which is soon enough: a pile does not wander that fast.
            if (there && pair.seen + 1 == inside.steps && a->IsDynamic() && b->IsDynamic())
            {
                const bool above = b->GetCenterOfMassPosition().GetZ() > a->GetCenterOfMassPosition().GetZ();
                World::Inside::Kept& upper = inside.Of(above ? *b : *a);
                upper.found = std::max(upper.found, inside.Of(above ? *a : *b).under + 1);
            }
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

void Touching::CountUnder()
{
    for (const JPH::BodyID& id : inside.movedLast)
    {
        JPH::Body& body = *inside.Find(id);
        World::Inside::Kept& its = inside.Of(body);
        if (!body.IsDynamic() || !inside.Mine(body))
            continue;
        its.under =
            std::min(its.found, ROUNDS); // Two that lie beside each other may take turns in being the upper one.
        its.found = 0;
        body.GetMotionProperties()->SetNumVelocityStepsOverride(World::Inside::RoundsOf(its));
    }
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
    if ((a.in && inside.Together(a.in, b.name.body)) || (b.in && inside.Together(b.in, a.name.body)))
        return false; // The one sticks in the other.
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
