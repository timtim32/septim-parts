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

    // After a step: what began and what ended in it.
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

    void Meet(const JPH::Body& a, const JPH::Body& b, const JPH::ContactManifold& where);

    World::Inside& inside;
    Table tables[TABLES];
};

// Hands the question of Jolt on to the game.
class Asking final : public JPH::GroupFilter
{
public:
    explicit Asking(const World::Inside& its) : inside(its) {}
    bool CanCollide(const JPH::CollisionGroup& one, const JPH::CollisionGroup& other) const override;

private:
    const World::Inside& inside;
};
} // namespace bodies
} // namespace septim

#endif
