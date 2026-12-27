// A world as bytes, exactly: what is given back goes on as if nobody had saved, to the last bit.
#include "Saving.h"
#include "Inside.h"

namespace septim
{
namespace bodies
{
namespace
{
constexpr std::uint32_t MARK = 0x54534253; // "SBST"
constexpr std::uint32_t VERSION = 1;       // Goes up with each change of what is written below.

// FNV-1a, public domain. It finds what was damaged, and is no guard against who wants to deceive.
constexpr std::uint64_t HASH = 14695981039346656037ull;
std::uint64_t Hash(const std::uint8_t* bytes, std::size_t size, std::uint64_t hash = HASH)
{
    for (std::size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

// Beside a body. What only the game changes is not here: it has to be the same already, see `What`.
template <class Way, class Kept> void Beside(const Way& way, Kept& its)
{
    way(its.middle);
    way(its.turn);
    way(its.speed);
    way(its.spin);
    way(its.given);
    way(its.givenSpin);
    way(its.pushed);
    way(its.restMiddle);
    way(its.restTurn);
    way(its.restFor);
    way(its.awake);
    way(its.drive);
    way(its.puts);
    way(its.under);
    way(its.found);
    way(its.inAt);
    way(its.inTurn);
    way(its.looked);
    way(its.back);
    way(its.step);
    way(its.changed);
}

template <class Way, class Pull> void Pulling(const Way& way, Pull& pull)
{
    way(pull.held);
    Three(way, pull.grip.point);
    way(pull.grip.stiffness);
    way(pull.grip.braking);
    way(pull.grip.most);
    way(pull.grip.loses);
    way(pull.to);
    way(pull.wet);
    way(pull.medium.gravity);
    way(pull.medium.brakeUp);
    way(pull.medium.brakeSideways);
    way(pull.medium.brakeSpin);
    Three(way, pull.medium.beside);
}

template <class Way, class Owed> void Owing(const Way& way, Owed& owed)
{
    way(owed.body);
    way(owed.floor);
    way(owed.piece);
    way(owed.under);
    way(owed.arm);
    way(owed.away);
    way(owed.brake);
    way(owed.number);
}

template <class Way, class Its> void OneTouch(const Way& way, Its& touch)
{
    way(touch.begins);
    for (auto* side : {&touch.one, &touch.other})
    {
        way(side->who.body.value);
        way(side->who.user);
        way(side->who.layer);
        way(side->part);
        way(side->material);
        Three(way, side->speed);
    }
    way(touch.zone);
    Three(way, touch.point);
    Three(way, touch.away);
    way(touch.speed);
}

template <class Way, class Its> void OneState(const Way& way, Its& state)
{
    way(state.body.value);
    way(state.user);
    Three(way, state.place.at);
    Three(way, state.place.turn);
    way(state.place.turn.w);
    Three(way, state.speed);
    Three(way, state.spin);
    way(state.awake);
}

class Nothing final : public JPH::PhysicsStepListener
{
public:
    void OnStep(const JPH::PhysicsStepListenerContext&) override {}
};

// What a body is, as one number: all that `Save` leaves out and that a step depends on.
std::uint64_t What(const World::Inside& in, const JPH::Body& body)
{
    std::vector<std::uint8_t> bytes;
    Out out(bytes);
    const Writes put{out};
    const JPH::AABox box = body.GetShape()->GetLocalBounds();
    put(box.mMin);
    put(box.mMax);
    put(body.GetShape()->GetCenterOfMass());
    put(static_cast<std::uint8_t>(body.GetMotionType()));
    put(body.IsSensor());
    put(body.IsInBroadPhase());
    put(body.GetUserData());
    put(body.GetFriction());
    put(body.GetRestitution());
    if (const JPH::MotionProperties* moves = body.GetMotionPropertiesUnchecked())
    {
        put(moves->GetInverseMassUnchecked());
        put(moves->GetLocalSpaceInverseInertiaUnchecked());
        put(moves->GetLinearDamping());
        put(moves->GetAngularDamping());
        put(moves->GetMaxLinearVelocity());
        put(moves->GetMaxAngularVelocity());
    }
    if (in.Mine(body))
    {
        const World::Inside::Kept& its = in.Of(body);
        put(its.name.layer);
        put(its.rest.seconds);
        put(its.rest.way);
        put(its.rounds);
        put(its.size);
        put(its.in.value);
        for (const std::uint32_t joint : its.joints)
            put(joint);
    }
    return Hash(bytes.data(), bytes.size());
}

// Which joint each constraint of the world belongs to, in their order, which counts for the solver.
std::vector<std::uint64_t> Ties(const World::Inside& in)
{
    std::map<const JPH::Constraint*, std::uint64_t> whose;
    for (const auto& [number, tied] : in.joints)
    {
        whose[tied.holds.GetPtr()] = number * 4ull + 1 + (tied.locked ? 1 : 0);
        if (tied.lock != nullptr)
            whose[tied.lock.GetPtr()] = number * 4ull + 3;
    }
    std::vector<std::uint64_t> all;
    for (const JPH::Ref<JPH::Constraint>& one : in.system.GetConstraints())
    {
        const auto its = whose.find(one.GetPtr());
        all.push_back(its != whose.end() ? its->second : 0);
    }
    return all;
}
} // namespace

// Where it stands in the bytes: first what must be the same, so that it is known before anything changes.
void World::Save(std::vector<std::uint8_t>& bytes) const
{
    const Inside& in = *inside;
    bytes.clear();
    Out out(bytes);
    const Writes put{out};
    put(MARK);
    put(VERSION);
    put(std::uint64_t{0}); // Room for the hash of what follows.
    const std::size_t begins = bytes.size();

    put(in.settings.unit);
    Three(put, in.settings.gravity);
    JPH::BodyIDVector ids;
    in.system.GetBodies(ids);
    put(static_cast<std::uint32_t>(ids.size()));
    for (const JPH::BodyID& id : ids)
    {
        put(id);
        put(What(in, *in.Find(id)));
    }
    const std::vector<std::uint64_t> ties = Ties(in);
    Each(put, ties);

    JPH::BodyIDVector awake;
    in.system.GetActiveBodies(JPH::EBodyType::RigidBody, awake);
    put(static_cast<std::uint32_t>(awake.size()));
    for (const JPH::BodyID& id : awake)
        put(id);
    in.system.SaveState(out);
    for (const JPH::BodyID& id : ids)
    {
        const JPH::Body& body = *in.Find(id);
        put(body.IsCollisionCacheInvalid());
        if (!body.IsInBroadPhase()) // Those Jolt leaves out.
            body.SaveState(out);
        if (in.Mine(body))
            Beside(put, in.Of(body));
    }

    put(in.steps);
    for (const auto* list : {&in.movedLast, &in.drivenLast, &in.drivenNext})
        Each(put, *list);
    Each(put, in.owes, [&](const Inside::Owed& owed) { Owing(put, owed); });
    put(static_cast<std::uint32_t>(in.pulls.all.size()));
    for (const auto& [number, pull] : in.pulls.all)
    {
        put(number);
        Pulling(put, pull);
    }
    in.touching.Save(put);
    Each(put, moved, [&](const State& state) { OneState(put, state); });
    Each(put, touches, [&](const Touch& touch) { OneTouch(put, touch); });

    const std::uint64_t hash = Hash(bytes.data() + begins, bytes.size() - begins);
    std::memcpy(bytes.data() + begins - sizeof(hash), &hash, sizeof(hash));
}

bool World::Restore(const std::uint8_t* bytes, std::size_t size, std::string* wrong)
{
    const auto fail = [&](const std::string& why)
    {
        if (wrong != nullptr)
            *wrong = why;
        return false;
    };
    Inside& in = *inside;
    In stream(bytes, bytes != nullptr ? size : 0);
    const Reads take{stream};
    std::uint32_t mark = 0, version = 0;
    std::uint64_t hash = 0;
    take(mark);
    take(version);
    take(hash);
    if (mark != MARK)
        return fail("these are not the bodies of a world");
    if (version != VERSION)
        return fail("they were saved by version " + std::to_string(version) + ", and this is " +
                    std::to_string(VERSION));
    if (stream.IsFailed() || Hash(bytes + size - stream.Left(), stream.Left()) != hash)
        return fail("the bytes are damaged or cut off");

    // Everything that has to be the same already.
    float unit = 0;
    Vec gravity;
    take(unit);
    Three(take, gravity);
    if (unit != in.settings.unit || gravity.x != in.settings.gravity.x || gravity.y != in.settings.gravity.y ||
        gravity.z != in.settings.gravity.z)
        return fail("another unit or gravity");
    JPH::BodyIDVector ids;
    in.system.GetBodies(ids);
    std::uint32_t many = 0;
    take(many);
    if (many != ids.size())
        return fail(std::to_string(many) + " bodies were saved, and here are " + std::to_string(ids.size()));
    for (const JPH::BodyID& id : ids)
    {
        JPH::BodyID its;
        std::uint64_t what = 0;
        take(its);
        take(what);
        if (its != id || what != What(in, *in.Find(id)))
            return fail("body " + std::to_string(Id(id).value) + " is not the one that was saved");
    }
    std::vector<std::uint64_t> ties;
    Each(take, ties);
    if (ties != Ties(in))
        return fail("other joints, or tied in another order");

    std::vector<std::uint8_t> before; // Should Jolt still say no.
    Save(before);
    if (Fill(bytes + size - stream.Left(), stream.Left()))
    {
        if (wrong != nullptr)
            wrong->clear();
        return true;
    }
    In back(before.data(), before.size());
    std::vector<std::uint8_t> skipped(size - stream.Left()); // The same bodies, so just as long.
    back.ReadBytes(skipped.data(), skipped.size());
    Fill(before.data() + skipped.size(), before.size() - skipped.size());
    return fail("there is no room for so many touches: see Settings");
}

// From the bodies that are awake on.
bool World::Fill(const std::uint8_t* bytes, std::size_t size)
{
    Inside& in = *inside;
    In stream(bytes, size);
    const Reads take{stream};
    JPH::BodyIDVector ids;
    in.system.GetBodies(ids);

    // Bodies whose touches the game made invalid since the last step, such as by another shape. Only a step makes them
    // valid again. What this one does is all written over below.
    if (std::any_of(ids.begin(), ids.end(),
                    [&](const JPH::BodyID& id) { return in.Find(id)->IsCollisionCacheInvalid(); }))
    {
        Nothing nothing; // With a listener there is a step also when all sleep.
        in.system.AddStepListener(&nothing);
        in.system.Update(STEP, 1, &in.temporary, &in.alone);
        in.system.RemoveStepListener(&nothing);
    }

    // In the order in which they were awake, for the next step takes them so.
    JPH::BodyIDVector awake;
    in.system.GetActiveBodies(JPH::EBodyType::RigidBody, awake);
    in.Bodies().DeactivateBodies(awake.data(), static_cast<int>(awake.size()));
    std::uint32_t many = 0;
    take(many);
    awake.clear();
    for (std::uint32_t i = 0; i < many && !stream.IsFailed(); ++i)
    {
        JPH::BodyID id;
        take(id);
        if (in.Find(id) != nullptr)
            awake.push_back(id);
    }
    in.Bodies().ActivateBodies(awake.data(), static_cast<int>(awake.size()));
    if (!in.system.RestoreState(stream))
        return false;
    for (const JPH::BodyID& id : ids)
    {
        JPH::Body& body = *in.Find(id);
        bool invalid = false;
        take(invalid);
        if (invalid)
            in.Bodies().InvalidateContactCache(id);
        if (!body.IsInBroadPhase())
            body.RestoreState(stream);
        if (!in.Mine(body))
            continue;
        Inside::Kept& its = in.Of(body);
        Beside(take, its);
        if (its.canFall)
        {
            body.GetMotionPropertiesUnchecked()->SetNumVelocityStepsOverride(Inside::RoundsOf(its));
            body.GetMotionPropertiesUnchecked()->SetGravityFactor(1);
        }
    }

    take(in.steps);
    for (auto* list : {&in.movedLast, &in.drivenLast, &in.drivenNext})
        Each(take, *list);
    Each(take, in.owes, [&](Inside::Owed& owed) { Owing(take, owed); });
    in.pulls.all.clear();
    take(many);
    for (std::uint32_t i = 0; i < many && !stream.IsFailed(); ++i)
    {
        std::uint32_t number = 0;
        take(number);
        Pulls::Pull& pull = in.pulls.all[number];
        Pulling(take, pull);
        if (JPH::Body* body = in.Find(BodyId{number}))
            if (pull.wet && !body->IsStatic())
                body->GetMotionProperties()->SetGravityFactor(pull.medium.gravity);
    }
    in.touching.Load(take);
    Each(take, moved, [&](State& state) { OneState(take, state); });
    Each(take, touches, [&](Touch& touch) { OneTouch(take, touch); });
    return !stream.IsFailed();
}

// What begins and ends to touch. Of the zones nothing is needed: who is in them is looked for anew, and the pairs say
// who was told of.
void Touching::Save(const Writes& put) const
{
    std::map<std::uint64_t, const Pair*> sorted; // The same bytes for the same world.
    for (const Table& table : tables)
        for (const auto& [key, pair] : table.pairs)
            sorted[key] = &pair;
    put(static_cast<std::uint32_t>(sorted.size()));
    for (const auto& [key, pair] : sorted)
    {
        put(key);
        OneTouch(put, pair->touch);
        put(pair->seen);
        put(pair->puts);
        put(pair->told);
    }
    Each(put, changed);
}

void Touching::Load(const Reads& take)
{
    for (Table& table : tables)
        table.pairs.clear();
    movers.clear();
    for (Zone& zone : zones)
        zone.anew = true;
    std::uint32_t many = 0;
    take(many);
    for (std::uint32_t i = 0; i < many && !take.stream.IsFailed(); ++i)
    {
        std::uint64_t key = 0;
        take(key);
        Pair& pair = TableOf(key).pairs[key];
        OneTouch(take, pair.touch);
        take(pair.seen);
        take(pair.puts);
        take(pair.told);
    }
    Each(take, changed);
}
} // namespace bodies
} // namespace septim
