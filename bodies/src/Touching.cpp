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

bool Before(const Touch& a, const Touch& b)
{
    if (a.one.who.body != b.one.who.body)
        return a.one.who.body.value < b.one.who.body.value;
    if (a.other.who.body != b.other.who.body)
        return a.other.who.body.value < b.other.who.body.value;
    return !a.begins && b.begins;
}
} // namespace

// Jolt gives the body with the lower number first.
void Touching::Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where)
{
    if (!inside.Mine(a) || !inside.Mine(b))
        return;
    const std::uint32_t low = a.GetID().GetIndexAndSequenceNumber(), high = b.GetID().GetIndexAndSequenceNumber();
    const std::uint64_t key = static_cast<std::uint64_t>(low) << 32 | high;
    Table& table = tables[(low * 31 + high) % TABLES];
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
    const auto speedAt = [&](const JPH::Body& body)
    { return body.IsStatic() ? JPH::Vec3::sZero() : body.GetPointVelocity(point); };
    const JPH::Vec3 speedA = speedAt(a), speedB = speedAt(b);
    const float towards = (speedA - speedB).Dot(where.mWorldSpaceNormal);
    // Jolt also tells of what is near and may pass by.
    if (where.mPenetrationDepth < 0 && where.mPenetrationDepth + towards * STEP / PARTS < 0)
        return;

    Pair& pair = table.pairs[key];
    pair.seen = inside.steps;
    pair.puts = inside.Of(a).puts + inside.Of(b).puts;
    Touch& touch = pair.touch;
    const float unit = inside.settings.unit;
    touch.one.who = inside.Of(a).name;
    touch.other.who = inside.Of(b).name;
    inside.Describe(a, where.mSubShapeID1, touch.one.part, touch.one.material);
    inside.Describe(b, where.mSubShapeID2, touch.other.part, touch.other.material);
    touch.one.speed = From(speedA, unit);
    touch.other.speed = From(speedB, unit);
    touch.zone = a.IsSensor() || b.IsSensor();
    touch.point = From(point, unit);
    touch.away = From(-where.mWorldSpaceNormal);
    touch.speed = std::max(towards, 0.0f) / unit;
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
            // Of what sleeps nothing is heard, and it stays where it is.
            const bool sleeps =
                there && !a->IsActive() && !b->IsActive() && pair.puts == inside.Of(*a).puts + inside.Of(*b).puts;
            if (there && (sleeps || inside.steps - pair.seen <= FORGET))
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
    // Two that nothing moves have nothing to tell each other, and neither have two zones.
    if ((a.motion != Motion::Loose && b.motion == Motion::Still && !b.zone) ||
        (b.motion != Motion::Loose && a.motion == Motion::Still && !a.zone) || (a.zone && b.zone))
        return false;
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
