// Who touches whom, from one step to the next.
#ifndef SEPTIM_BODIES_TOUCHING_H
#define SEPTIM_BODIES_TOUCHING_H

#include "septim/bodies/World.h"

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/GroupFilter.h>

#include <mutex>
#include <unordered_map>

namespace septim
{
namespace bodies
{
class Touching final : public JPH::ContactListener
{
public:
    explicit Touching(World::Inside& its) : inside(its) {}

    void OnContactAdded(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                        JPH::ContactSettings&) override
    {
        Meet(a, b, where);
    }
    void OnContactPersisted(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where,
                            JPH::ContactSettings&) override
    {
        Meet(a, b, where);
    }

    // After a step: who is in each zone, awake or asleep.
    void Watch();
    // After that: what began and what ended in it.
    void Tell(std::vector<Touch>& touches);

private:
    struct Pair
    {
        Touch touch;
        std::uint32_t seen = 0; // The last step in which they were near,
        std::uint32_t puts = 0; // and how often they had been put elsewhere.
        bool told = false;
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
    void Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where);
    // `normal` goes from a to b.
    void Begin(Pair& pair, const JPH::Body& a, const JPH::Body& b, JPH::SubShapeID partA, JPH::SubShapeID partB,
               JPH::Vec3 point, JPH::Vec3 normal) const;
    void Look(const JPH::Body& zone, const JPH::Body& body);

    World::Inside& inside;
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
