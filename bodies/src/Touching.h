// Who touches whom, from one step to the next.
#ifndef SEPTIM_BODIES_TOUCHING_H
#define SEPTIM_BODIES_TOUCHING_H

#include "septim/bodies/World.h"

#include <Jolt/Jolt.h>

#include <Jolt/Geometry/AABox.h>
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/GroupFilter.h>

#include <mutex>
#include <unordered_map>
#include <vector>

namespace septim
{
namespace bodies
{
struct Writes;
struct Reads;

class Touching final : public JPH::ContactListener
{
public:
    explicit Touching(World::Inside& its) : inside(its) {}

    JPH::ValidateResult OnContactValidate(const JPH::Body& a, const JPH::Body& b, JPH::RVec3Arg,
                                          const JPH::CollideShapeResult& hit) override;
    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                        JPH::ContactSettings& how) override
    {
        Hit(a, b, where, how);
    }
    void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                            JPH::ContactSettings& how) override
    {
        Hit(a, b, where, how);
    }
    void OnContactSolved(const JPH::Body& a, const JPH::Body& b, const JPH::SolvedContactManifold& answer) override;

    void AddZone(JPH::BodyID zone) { zones.push_back({zone, {}, {}, true}); }
    void RemoveZone(JPH::BodyID zone);
    // The game added the body, took it out or back, put it elsewhere or gave it another shape. What a step moves need
    // not be told.
    void Changed(JPH::BodyID body) { changed.push_back(body); }

    // After a step: who is in each zone, awake or asleep.
    void Watch();
    // After that: what began and what ended in it.
    void Tell(std::vector<Touch>& touches);
    // And how often the solver goes round for each body in the next step: more for what lies high in a pile.
    void CountUnder();

    // See Saving.cpp.
    void Save(const Writes& put) const;
    void Load(const Reads& take);

private:
    struct Pair
    {
        Touch touch;
        std::uint32_t seen = 0; // The last step in which they were near,
        std::uint32_t puts = 0; // and how often they had been put elsewhere.
        bool told = false;
    };

    // Who is near a zone. Only who changed is looked at again.
    enum class Is
    {
        Unknown,
        Out,
        AtTheEdge, // He stays in if he was in it, and does not come in.
        In,
    };
    struct Guest
    {
        JPH::BodyID body;
        Is is = Is::Unknown;
    };
    struct Zone
    {
        JPH::BodyID body;
        JPH::AABox box;
        std::vector<Guest> guests;
        bool anew = true; // Nothing is known of its guests.
    };
    struct Mover
    {
        JPH::BodyID body;
        JPH::AABox box;
    };

    // Several threads tell of contacts at once, so the pairs are spread over some tables.
    struct Table
    {
        std::mutex lock;
        std::unordered_map<std::uint64_t, Pair> pairs;
    };
    static constexpr size_t TABLES = 16;

    static std::uint64_t Key(const JPH::Body& a, const JPH::Body& b);
    Table& TableOf(std::uint64_t key) { return tables[((key >> 32) * 31 + (key & 0xffffffff)) % TABLES]; }
    void Hit(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where, JPH::ContactSettings& how);
    void Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where);
    // `normal` goes from a to b.
    void Begin(Pair& pair, const JPH::Body& a, const JPH::Body& b, JPH::SubShapeID partA, JPH::SubShapeID partB,
               JPH::Vec3 point, JPH::Vec3 normal) const;
    bool IsGuest(const JPH::Body& body) const;
    void Move(JPH::BodyID body);
    void LookAround(Zone& zone, const JPH::Body& its);
    void LookAtMovers(Zone& zone);
    Is Look(const JPH::Body& zone, const JPH::Body& body);

    World::Inside& inside;
    std::vector<Zone> zones;
    std::vector<JPH::BodyID> changed;
    std::vector<Mover> movers; // Of this step: the guests that zones may have to look at.
    Table tables[TABLES];
};

// Hands the question of Jolt on to the game.
class Asking final : public JPH::GroupFilter
{
public:
    explicit Asking(const World::Inside& its) : inside(its) {}
    bool CanCollide(const JPH::CollisionGroup& one, const JPH::CollisionGroup& other) const override;
    // Whether the game lets the two at these places meet, and no joint holds them apart.
    bool MayMeet(std::uint32_t one, std::uint32_t other) const;

private:
    const World::Inside& inside;
};
} // namespace bodies
} // namespace septim

#endif
